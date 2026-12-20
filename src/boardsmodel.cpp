// Copyright (c) 2026 Frank Paul Silye
// SPDX-License-Identifier: GPL-3.0-or-later

#include "boardsmodel.h"
#include "account.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QSaveFile>
#include <QStandardPaths>
#include <QStringList>
#include <algorithm>

namespace {
const QString DeckApi = QStringLiteral("/index.php/apps/deck/api/v1.0");
const int MaxPeople = 3;
const int CacheVersion = 1;

enum AclType { AclUser = 0, AclGroup = 1, AclCircle = 7 };
}

BoardsModel::BoardsModel(Account *account, QObject *parent)
    : QAbstractListModel(parent)
    , m_account(account)
{
    connect(account, &Account::stateChanged, this, &BoardsModel::accountStateChanged);
    // The stored account is known before the password is read: show the
    // boards from the cache straight away
    if (!account->server().isEmpty())
        loadCache();
}

int BoardsModel::rowCount(const QModelIndex &parent) const
{
    return parent.isValid() ? 0 : m_boards.size();
}

QVariant BoardsModel::data(const QModelIndex &index, int role) const
{
    if (!index.isValid() || index.row() >= m_boards.size())
        return QVariant();
    const Board &board = m_boards.at(index.row());
    switch (role) {
    case BoardIdRole: return board.id;
    case TitleRole: return board.title;
    case ColorRole: return board.color;
    case ArchivedRole: return board.archived;
    case CardCountRole: return board.cardCount;
    case ShareCountRole: return board.shareCount;
    case ShareNameRole: return board.shareName;
    case PeopleRole: return board.people;
    default: return QVariant();
    }
}

QHash<int, QByteArray> BoardsModel::roleNames() const
{
    QHash<int, QByteArray> roles;
    roles[BoardIdRole] = "boardId";
    roles[TitleRole] = "title";
    roles[ColorRole] = "boardColor";
    roles[ArchivedRole] = "archived";
    roles[CardCountRole] = "cardCount";
    roles[ShareCountRole] = "shareCount";
    roles[ShareNameRole] = "shareName";
    roles[PeopleRole] = "people";
    return roles;
}

void BoardsModel::accountStateChanged()
{
    const bool loggedIn = m_account->loggedIn();
    if (loggedIn && !m_wasLoggedIn) {
        if (m_boards.isEmpty())
            loadCache();
        refresh();
    } else if (m_account->state() == Account::LoggedOut) {
        clear();
        // The boards and every board's lists and cards
        QDir(QFileInfo(cachePath()).absolutePath()).removeRecursively();
    }
    m_wasLoggedIn = loggedIn;
}

void BoardsModel::clear()
{
    ++m_generation;
    const bool wasLoading = loading();
    m_pending = 0;
    m_loaded = false;
    setBoards(QVector<Board>());
    setError(NoError, QString());
    if (wasLoading)
        emit loadingChanged();
}

void BoardsModel::setError(Error error, const QString &detail)
{
    if (m_error != error || m_errorDetail != detail) {
        m_error = error;
        m_errorDetail = detail;
        emit errorChanged();
    }
}

void BoardsModel::setBoards(const QVector<Board> &boards)
{
    const int before = m_boards.size();
    beginResetModel();
    m_boards = boards;
    endResetModel();
    if (before != m_boards.size())
        emit countChanged();
}

void BoardsModel::refresh()
{
    if (!m_account->loggedIn() || loading())
        return;
    const int generation = ++m_generation;
    m_pending = 1;
    emit loadingChanged();

    QNetworkReply *reply = m_account->network()->get(
                m_account->apiRequest(DeckApi + QStringLiteral("/boards?details=true")));
    connect(reply, &QNetworkReply::finished, this, [this, reply, generation]() {
        reply->deleteLater();
        if (generation != m_generation)
            return;
        const int status = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
        if (status == 0)
            setError(NetworkError, reply->errorString());
        else if (status != 200)
            setError(ServerError, QString::number(status));
        else {
            setError(NoError, QString());
            parseBoards(reply->readAll());
        }
        done();
    });
}

void BoardsModel::done()
{
    if (m_pending > 0 && --m_pending == 0) {
        if (m_error == NoError) {
            m_loaded = true;
            saveCache();
        }
        emit loadingChanged();
    }
}

void BoardsModel::parseBoards(const QByteArray &json)
{
    const QString me = m_account->userId();
    QVector<Board> boards;
    for (const QJsonValue &value : QJsonDocument::fromJson(json).array()) {
        const QJsonObject object = value.toObject();
        if (object.value(QStringLiteral("deletedAt")).toDouble() > 0)
            continue;   // in the trash, waiting to be deleted for good
        Board board;
        board.id = object.value(QStringLiteral("id")).toInt();
        board.title = object.value(QStringLiteral("title")).toString();
        const QString color = object.value(QStringLiteral("color")).toString();
        board.color = color.isEmpty() ? QString() : QLatin1Char('#') + color;
        board.archived = object.value(QStringLiteral("archived")).toBool();

        QStringList uids;
        const QJsonObject owner = object.value(QStringLiteral("owner")).toObject();
        const QString ownerUid = owner.value(QStringLiteral("uid")).toString();
        auto addPerson = [&](const QString &uid, const QString &name) {
            if (uid.isEmpty() || uid == me || uids.contains(uid) || uids.size() >= MaxPeople)
                return;
            uids.append(uid);
            QVariantMap person;
            person.insert(QStringLiteral("uid"), uid);
            person.insert(QStringLiteral("name"), name.isEmpty() ? uid : name);
            board.people.append(person);
        };
        // Someone else's board shared with me: their face first
        addPerson(ownerUid, owner.value(QStringLiteral("displayname")).toString());

        const QJsonArray acl = object.value(QStringLiteral("acl")).toArray();
        board.shareCount = acl.size();
        for (const QJsonValue &entry : acl) {
            const QJsonObject rule = entry.toObject();
            const QJsonObject participant = rule.value(QStringLiteral("participant")).toObject();
            const QString uid = participant.value(QStringLiteral("uid")).toString();
            const QString name = participant.value(QStringLiteral("displayname")).toString();
            if (acl.size() == 1)
                board.shareName = name.isEmpty() ? uid : name;
            if (rule.value(QStringLiteral("type")).toInt() == AclUser)
                addPerson(uid, name);
        }

        // Keep the last known count until the new one arrives
        for (const Board &old : m_boards) {
            if (old.id == board.id) {
                board.cardCount = old.cardCount;
                break;
            }
        }
        boards.append(board);
    }
    std::sort(boards.begin(), boards.end(), [](const Board &a, const Board &b) {
        if (a.archived != b.archived)
            return !a.archived;
        return QString::localeAwareCompare(a.title, b.title) < 0;
    });
    setBoards(boards);

    for (const Board &board : boards) {
        if (!board.archived)
            countCards(board.id);
    }
}

// The cards of a board are in its lists ("stacks"); archived cards are not counted
void BoardsModel::countCards(int boardId)
{
    const int generation = m_generation;
    ++m_pending;
    QNetworkReply *reply = m_account->network()->get(m_account->apiRequest(
            DeckApi + QStringLiteral("/boards/%1/stacks").arg(boardId)));
    connect(reply, &QNetworkReply::finished, this, [this, reply, generation, boardId]() {
        reply->deleteLater();
        if (generation != m_generation)
            return;
        const int status = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
        if (status == 200) {
            int count = 0;
            for (const QJsonValue &stack : QJsonDocument::fromJson(reply->readAll()).array())
                count += stack.toObject().value(QStringLiteral("cards")).toArray().size();
            for (int row = 0; row < m_boards.size(); ++row) {
                if (m_boards.at(row).id == boardId) {
                    m_boards[row].cardCount = count;
                    const QModelIndex changed = index(row);
                    emit dataChanged(changed, changed, QVector<int>() << CardCountRole);
                    break;
                }
            }
        }
        done();
    });
}

QString BoardsModel::cachePath() const
{
    // ~/.cache/io.github.fsilye/harbour-fjordboard: Sailjail allows it
    return QStandardPaths::writableLocation(QStandardPaths::CacheLocation)
            + QStringLiteral("/boards.json");
}

void BoardsModel::loadCache()
{
    QFile file(cachePath());
    if (!file.open(QIODevice::ReadOnly))
        return;
    const QJsonObject root = QJsonDocument::fromJson(file.readAll()).object();
    if (root.value(QStringLiteral("version")).toInt() != CacheVersion
            || root.value(QStringLiteral("server")).toString() != m_account->server()
            || root.value(QStringLiteral("user")).toString() != m_account->loginName())
        return;
    QVector<Board> boards;
    for (const QJsonValue &value : root.value(QStringLiteral("boards")).toArray()) {
        const QJsonObject object = value.toObject();
        Board board;
        board.id = object.value(QStringLiteral("id")).toInt();
        board.title = object.value(QStringLiteral("title")).toString();
        board.color = object.value(QStringLiteral("color")).toString();
        board.archived = object.value(QStringLiteral("archived")).toBool();
        board.cardCount = object.value(QStringLiteral("cardCount")).toInt(-1);
        board.shareCount = object.value(QStringLiteral("shareCount")).toInt();
        board.shareName = object.value(QStringLiteral("shareName")).toString();
        board.people = object.value(QStringLiteral("people")).toArray().toVariantList();
        boards.append(board);
    }
    setBoards(boards);
    m_loaded = true;
    emit loadingChanged();
}

void BoardsModel::saveCache() const
{
    QJsonArray boards;
    for (const Board &board : m_boards) {
        QJsonObject object;
        object.insert(QStringLiteral("id"), board.id);
        object.insert(QStringLiteral("title"), board.title);
        object.insert(QStringLiteral("color"), board.color);
        object.insert(QStringLiteral("archived"), board.archived);
        object.insert(QStringLiteral("cardCount"), board.cardCount);
        object.insert(QStringLiteral("shareCount"), board.shareCount);
        object.insert(QStringLiteral("shareName"), board.shareName);
        object.insert(QStringLiteral("people"), QJsonArray::fromVariantList(board.people));
        boards.append(object);
    }
    QJsonObject root;
    root.insert(QStringLiteral("version"), CacheVersion);
    root.insert(QStringLiteral("server"), m_account->server());
    root.insert(QStringLiteral("user"), m_account->loginName());
    root.insert(QStringLiteral("boards"), boards);

    const QString path = cachePath();
    QDir().mkpath(QFileInfo(path).absolutePath());
    QSaveFile file(path);
    if (file.open(QIODevice::WriteOnly)) {
        file.write(QJsonDocument(root).toJson(QJsonDocument::Compact));
        file.commit();
    }
}
