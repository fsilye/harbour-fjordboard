// Copyright (c) 2026 Frank Paul Silye
// SPDX-License-Identifier: GPL-3.0-or-later

#include "boardmodel.h"
#include "account.h"

#include <QColor>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QQmlEngine>
#include <QSaveFile>
#include <QStandardPaths>
#include <algorithm>

namespace {
Account *theAccount = nullptr;
const QString DeckApi = QStringLiteral("/index.php/apps/deck/api/v1.0");
const int MaxPeople = 3;

QString hexColor(const QString &color)
{
    return color.isEmpty() ? QString() : QLatin1Char('#') + color;
}

// Dark text on light labels, light text on dark ones
QString textColorFor(const QString &color)
{
    const QColor c(color);
    if (!c.isValid())
        return QStringLiteral("#ffffff");
    const double luminance = 0.299 * c.redF() + 0.587 * c.greenF() + 0.114 * c.blueF();
    return luminance > 0.6 ? QStringLiteral("#1a1a1a") : QStringLiteral("#ffffff");
}

// Deck sends dates as ISO 8601, or null
QDateTime parseDate(const QJsonValue &value)
{
    const QString text = value.toString();
    if (text.isEmpty())
        return QDateTime();
    return QDateTime::fromString(text, Qt::ISODate);
}

CardsModel::Card parseCard(const QJsonObject &object)
{
    CardsModel::Card card;
    card.id = object.value(QStringLiteral("id")).toInt();
    card.title = object.value(QStringLiteral("title")).toString();
    card.due = parseDate(object.value(QStringLiteral("duedate")));
    card.done = parseDate(object.value(QStringLiteral("done"))).isValid();
    card.attachments = object.value(QStringLiteral("attachmentCount")).toInt();
    card.comments = object.value(QStringLiteral("commentsCount")).toInt();
    for (const QJsonValue &value : object.value(QStringLiteral("labels")).toArray()) {
        const QJsonObject label = value.toObject();
        const QString color = hexColor(label.value(QStringLiteral("color")).toString());
        QVariantMap map;
        map.insert(QStringLiteral("title"), label.value(QStringLiteral("title")).toString());
        map.insert(QStringLiteral("color"), color);
        map.insert(QStringLiteral("textColor"), textColorFor(color));
        card.labels.append(map);
    }
    for (const QJsonValue &value : object.value(QStringLiteral("assignedUsers")).toArray()) {
        if (card.people.size() >= MaxPeople)
            break;
        const QJsonObject participant = value.toObject().value(QStringLiteral("participant")).toObject();
        const QString uid = participant.value(QStringLiteral("uid")).toString();
        if (uid.isEmpty())
            continue;
        QVariantMap person;
        person.insert(QStringLiteral("uid"), uid);
        const QString name = participant.value(QStringLiteral("displayname")).toString();
        person.insert(QStringLiteral("name"), name.isEmpty() ? uid : name);
        card.people.append(person);
    }
    return card;
}

double order(const QJsonObject &object)
{
    return object.value(QStringLiteral("order")).toDouble();
}

int idOf(const QJsonObject &object)
{
    return object.value(QStringLiteral("id")).toInt();
}

// Lists that have never been moved can share the same "order", and the
// server then returns them in no fixed order. Break ties by id: ids grow,
// so equal lists come in the order they were made.
bool stackBefore(const QJsonObject &a, const QJsonObject &b)
{
    if (order(a) != order(b))
        return order(a) < order(b);
    return idOf(a) < idOf(b);
}

// Cards: by "order", then when they were made, then by id
bool cardBefore(const QJsonObject &a, const QJsonObject &b)
{
    if (order(a) != order(b))
        return order(a) < order(b);
    const double createdA = a.value(QStringLiteral("createdAt")).toDouble();
    const double createdB = b.value(QStringLiteral("createdAt")).toDouble();
    if (createdA != createdB)
        return createdA < createdB;
    return idOf(a) < idOf(b);
}
}

// ---- CardsModel ----

int CardsModel::rowCount(const QModelIndex &parent) const
{
    return parent.isValid() ? 0 : m_cards.size();
}

QVariant CardsModel::data(const QModelIndex &index, int role) const
{
    if (!index.isValid() || index.row() >= m_cards.size())
        return QVariant();
    const Card &card = m_cards.at(index.row());
    switch (role) {
    case CardIdRole: return card.id;
    case TitleRole: return card.title;
    case LabelsRole: return card.labels;
    case DueRole: return card.due;
    case HasDueRole: return card.due.isValid();
    case DoneRole: return card.done;
    case AttachmentsRole: return card.attachments;
    case CommentsRole: return card.comments;
    case PeopleRole: return card.people;
    default: return QVariant();
    }
}

QHash<int, QByteArray> CardsModel::roleNames() const
{
    QHash<int, QByteArray> roles;
    roles[CardIdRole] = "cardId";
    roles[TitleRole] = "title";
    roles[LabelsRole] = "labels";
    roles[DueRole] = "due";
    roles[HasDueRole] = "hasDue";
    roles[DoneRole] = "done";
    roles[AttachmentsRole] = "attachments";
    roles[CommentsRole] = "comments";
    roles[PeopleRole] = "people";
    return roles;
}

void CardsModel::setCards(const QVector<Card> &cards)
{
    const int before = m_cards.size();
    beginResetModel();
    m_cards = cards;
    endResetModel();
    if (before != m_cards.size())
        emit countChanged();
}

// ---- BoardModel ----

BoardModel::BoardModel(QObject *parent)
    : QAbstractListModel(parent)
{
}

void BoardModel::setAccount(Account *account)
{
    theAccount = account;
}

int BoardModel::rowCount(const QModelIndex &parent) const
{
    return parent.isValid() ? 0 : m_stacks.size();
}

QVariant BoardModel::data(const QModelIndex &index, int role) const
{
    if (!index.isValid() || index.row() >= m_stacks.size())
        return QVariant();
    const Stack &stack = m_stacks.at(index.row());
    switch (role) {
    case StackIdRole: return stack.id;
    case TitleRole: return stack.title;
    case CardsRole: return QVariant::fromValue<QObject *>(stack.cards);
    case CardCountRole: return stack.cards->rowCount();
    default: return QVariant();
    }
}

QHash<int, QByteArray> BoardModel::roleNames() const
{
    QHash<int, QByteArray> roles;
    roles[StackIdRole] = "stackId";
    roles[TitleRole] = "title";
    roles[CardsRole] = "cards";
    roles[CardCountRole] = "cardCount";
    return roles;
}

int BoardModel::cardCount() const
{
    int count = 0;
    for (const Stack &stack : m_stacks)
        count += stack.cards->rowCount();
    return count;
}

void BoardModel::setBoardId(int id)
{
    if (m_boardId == id)
        return;
    m_boardId = id;
    emit boardIdChanged();

    QFile file(cachePath());
    if (file.open(QIODevice::ReadOnly) && parse(file.readAll())) {
        m_loaded = true;
        emit loadingChanged();
    }
    refresh();
}

void BoardModel::setError(Error error, const QString &detail)
{
    if (m_error != error || m_errorDetail != detail) {
        m_error = error;
        m_errorDetail = detail;
        emit errorChanged();
    }
}

QString BoardModel::cachePath() const
{
    return QStandardPaths::writableLocation(QStandardPaths::CacheLocation)
            + QStringLiteral("/board-%1.json").arg(m_boardId);
}

void BoardModel::refresh()
{
    if (!theAccount || !theAccount->loggedIn() || m_boardId <= 0 || m_loading)
        return;
    const int generation = ++m_generation;
    m_loading = true;
    emit loadingChanged();

    QNetworkReply *reply = theAccount->network()->get(theAccount->apiRequest(
            DeckApi + QStringLiteral("/boards/%1/stacks").arg(m_boardId)));
    connect(reply, &QNetworkReply::finished, this, [this, reply, generation]() {
        reply->deleteLater();
        if (generation != m_generation)
            return;
        const int status = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
        if (status == 0) {
            setError(NetworkError, reply->errorString());
        } else if (status != 200) {
            setError(ServerError, QString::number(status));
        } else {
            const QByteArray json = reply->readAll();
            if (parse(json)) {
                setError(NoError, QString());
                m_loaded = true;
                const QString path = cachePath();
                QDir().mkpath(QFileInfo(path).absolutePath());
                QSaveFile file(path);
                if (file.open(QIODevice::WriteOnly)) {
                    file.write(json);
                    file.commit();
                }
            } else {
                setError(ServerError, QString::number(status));
            }
        }
        m_loading = false;
        emit loadingChanged();
    });
}

// The stacks and their cards. Lists that are already shown keep their
// models, so the views keep their places when the board is updated.
bool BoardModel::parse(const QByteArray &json)
{
    QJsonParseError parseError;
    const QJsonDocument document = QJsonDocument::fromJson(json, &parseError);
    if (parseError.error != QJsonParseError::NoError || !document.isArray())
        return false;

    QVector<QJsonObject> stacks;
    for (const QJsonValue &value : document.array()) {
        const QJsonObject object = value.toObject();
        if (object.value(QStringLiteral("deletedAt")).toDouble() <= 0)
            stacks.append(object);
    }
    std::sort(stacks.begin(), stacks.end(), stackBefore);

    QVector<int> ids;
    for (const QJsonObject &stack : stacks)
        ids.append(stack.value(QStringLiteral("id")).toInt());
    QVector<int> oldIds;
    for (const Stack &stack : m_stacks)
        oldIds.append(stack.id);
    const bool sameLists = ids == oldIds;

    QVector<Stack> result;
    for (const QJsonObject &object : stacks) {
        QVector<QJsonObject> cardObjects;
        for (const QJsonValue &value : object.value(QStringLiteral("cards")).toArray()) {
            const QJsonObject card = value.toObject();
            if (!card.value(QStringLiteral("archived")).toBool()
                    && card.value(QStringLiteral("deletedAt")).toDouble() <= 0)
                cardObjects.append(card);
        }
        std::sort(cardObjects.begin(), cardObjects.end(), cardBefore);
        QVector<CardsModel::Card> cards;
        cards.reserve(cardObjects.size());
        for (const QJsonObject &card : cardObjects)
            cards.append(parseCard(card));

        Stack stack;
        stack.id = object.value(QStringLiteral("id")).toInt();
        stack.title = object.value(QStringLiteral("title")).toString();
        if (sameLists) {
            stack.cards = m_stacks.at(result.size()).cards;
        } else {
            stack.cards = new CardsModel(this);
            // Handed to QML through the model: it must not delete it
            QQmlEngine::setObjectOwnership(stack.cards, QQmlEngine::CppOwnership);
        }
        stack.cards->setCards(cards);
        result.append(stack);
    }

    if (sameLists) {
        m_stacks = result;
        if (!m_stacks.isEmpty())
            emit dataChanged(index(0), index(m_stacks.size() - 1),
                             QVector<int>() << TitleRole << CardCountRole);
    } else {
        const int before = m_stacks.size();
        QVector<Stack> old = m_stacks;
        beginResetModel();
        m_stacks = result;
        endResetModel();
        for (const Stack &stack : old)
            stack.cards->deleteLater();
        if (before != m_stacks.size())
            emit countChanged();
    }
    emit cardCountChanged();
    return true;
}
