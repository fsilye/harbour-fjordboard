// Copyright (c) 2026 Frank Paul Silye
// SPDX-License-Identifier: GPL-3.0-or-later

#include "store.h"

#include <QColor>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLoggingCategory>
#include <QSet>
#include <QSqlDatabase>
#include <QSqlError>
#include <QSqlQuery>
#include <QStandardPaths>
#include <QStringList>
#include <QVariant>
#include <algorithm>

Q_LOGGING_CATEGORY(lcStore, "fjordboard.store", QtInfoMsg)

namespace {
const QString Connection = QStringLiteral("fjordboard");
const int SchemaVersion = 1;
const int MaxPeople = 3;

QSqlDatabase db()
{
    return QSqlDatabase::database(Connection, false);
}

bool exec(QSqlQuery &query)
{
    if (!query.exec()) {
        qCWarning(lcStore) << "query failed:" << query.lastError().text() << query.lastQuery();
        return false;
    }
    return true;
}

bool exec(const QString &sql)
{
    QSqlQuery query(db());
    if (!query.exec(sql)) {
        qCWarning(lcStore) << "query failed:" << query.lastError().text() << sql;
        return false;
    }
    return true;
}

QString toJson(const QVariantList &list)
{
    return QString::fromUtf8(QJsonDocument(QJsonArray::fromVariantList(list)).toJson(QJsonDocument::Compact));
}

QVariantList fromJson(const QString &text)
{
    return QJsonDocument::fromJson(text.toUtf8()).array().toVariantList();
}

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

QDateTime parseDate(const QJsonValue &value)
{
    const QString text = value.toString();
    return text.isEmpty() ? QDateTime() : QDateTime::fromString(text, Qt::ISODate);
}

double order(const QJsonObject &object)
{
    return object.value(QStringLiteral("order")).toDouble();
}

int idOf(const QJsonObject &object)
{
    return object.value(QStringLiteral("id")).toInt();
}

bool deleted(const QJsonObject &object)
{
    return object.value(QStringLiteral("deletedAt")).toDouble() > 0;
}
}

Store &Store::instance()
{
    static Store store;
    return store;
}

QString Store::path() const
{
    // ~/.local/share/io.github.fsilye/harbour-fjordboard: Sailjail allows it
    return QStandardPaths::writableLocation(QStandardPaths::AppDataLocation)
            + QStringLiteral("/fjordboard.sqlite");
}

bool Store::isOpen() const
{
    return db().isOpen();
}

bool Store::open(const QString &server, const QString &user)
{
    const QString account = user + QLatin1Char('@') + server;
    if (isOpen()) {
        if (meta(QStringLiteral("account")) == account)
            return true;
        remove();
    }
    QDir().mkpath(QFileInfo(path()).absolutePath());
    QSqlDatabase database = QSqlDatabase::contains(Connection)
            ? QSqlDatabase::database(Connection, false)
            : QSqlDatabase::addDatabase(QStringLiteral("QSQLITE"), Connection);
    database.setDatabaseName(path());
    if (!database.open()) {
        qCWarning(lcStore) << "cannot open" << path() << database.lastError().text();
        return false;
    }
    exec(QStringLiteral("PRAGMA foreign_keys = ON"));
    exec(QStringLiteral("PRAGMA journal_mode = WAL"));
    if (!migrate()) {
        close();
        return false;
    }
    const QString stored = meta(QStringLiteral("account"));
    if (!stored.isEmpty() && stored != account) {
        qCInfo(lcStore) << "database of another account: starting afresh";
        remove();
        return open(server, user);
    }
    setMeta(QStringLiteral("account"), account);
    return true;
}

void Store::close()
{
    if (QSqlDatabase::contains(Connection)) {
        {
            QSqlDatabase database = QSqlDatabase::database(Connection, false);
            database.close();
        }
        QSqlDatabase::removeDatabase(Connection);
    }
}

void Store::remove()
{
    close();
    QFile::remove(path());
    QFile::remove(path() + QStringLiteral("-wal"));
    QFile::remove(path() + QStringLiteral("-shm"));
}

bool Store::migrate()
{
    QSqlQuery query(db());
    query.exec(QStringLiteral("PRAGMA user_version"));
    const int version = query.next() ? query.value(0).toInt() : 0;
    if (version == SchemaVersion)
        return true;
    if (version > SchemaVersion) {
        // Made by a newer FjordBoard: start afresh rather than guess
        exec(QStringLiteral("DROP TABLE IF EXISTS cards"));
        exec(QStringLiteral("DROP TABLE IF EXISTS stacks"));
        exec(QStringLiteral("DROP TABLE IF EXISTS boards"));
        exec(QStringLiteral("DROP TABLE IF EXISTS meta"));
    }
    QSqlDatabase database = db();
    database.transaction();
    const bool ok =
        exec(QStringLiteral("CREATE TABLE IF NOT EXISTS meta (key TEXT PRIMARY KEY, value TEXT)"))
        && exec(QStringLiteral(
            "CREATE TABLE IF NOT EXISTS boards ("
            " id INTEGER PRIMARY KEY, title TEXT, color TEXT, archived INTEGER,"
            " card_count INTEGER DEFAULT -1, share_count INTEGER, share_name TEXT,"
            " people TEXT, etag TEXT, stacks_etag TEXT)"))
        && exec(QStringLiteral(
            "CREATE TABLE IF NOT EXISTS stacks ("
            " id INTEGER PRIMARY KEY, board_id INTEGER REFERENCES boards(id) ON DELETE CASCADE,"
            " title TEXT, position INTEGER)"))
        && exec(QStringLiteral(
            "CREATE TABLE IF NOT EXISTS cards ("
            " id INTEGER PRIMARY KEY, stack_id INTEGER REFERENCES stacks(id) ON DELETE CASCADE,"
            " board_id INTEGER, title TEXT, description TEXT, position INTEGER,"
            " due TEXT, done INTEGER, attachments INTEGER, comments INTEGER,"
            " labels TEXT, people TEXT)"))
        && exec(QStringLiteral("CREATE INDEX IF NOT EXISTS stacks_board ON stacks(board_id, position)"))
        && exec(QStringLiteral("CREATE INDEX IF NOT EXISTS cards_stack ON cards(stack_id, position)"))
        && exec(QStringLiteral("PRAGMA user_version = %1").arg(SchemaVersion));
    if (ok)
        database.commit();
    else
        database.rollback();
    return ok;
}

QString Store::meta(const QString &key) const
{
    QSqlQuery query(db());
    query.prepare(QStringLiteral("SELECT value FROM meta WHERE key = ?"));
    query.addBindValue(key);
    return exec(query) && query.next() ? query.value(0).toString() : QString();
}

void Store::setMeta(const QString &key, const QString &value)
{
    QSqlQuery query(db());
    query.prepare(QStringLiteral("INSERT OR REPLACE INTO meta (key, value) VALUES (?, ?)"));
    query.addBindValue(key);
    query.addBindValue(value);
    exec(query);
}

namespace {
Store::Board boardFrom(const QSqlQuery &query)
{
    Store::Board board;
    board.id = query.value(0).toInt();
    board.title = query.value(1).toString();
    board.color = query.value(2).toString();
    board.archived = query.value(3).toBool();
    board.cardCount = query.value(4).isNull() ? -1 : query.value(4).toInt();
    board.shareCount = query.value(5).toInt();
    board.shareName = query.value(6).toString();
    board.people = fromJson(query.value(7).toString());
    board.etag = query.value(8).toString();
    board.stacksEtag = query.value(9).toString();
    return board;
}

const QString BoardColumns = QStringLiteral(
        "id, title, color, archived, card_count, share_count, share_name, people, etag, stacks_etag");
}

QVector<Store::Board> Store::boards() const
{
    QVector<Board> result;
    if (!isOpen())
        return result;
    QSqlQuery query(db());
    query.prepare(QStringLiteral("SELECT %1 FROM boards").arg(BoardColumns));
    if (!exec(query))
        return result;
    while (query.next())
        result.append(boardFrom(query));
    std::sort(result.begin(), result.end(), [](const Board &a, const Board &b) {
        if (a.archived != b.archived)
            return !a.archived;
        return QString::localeAwareCompare(a.title, b.title) < 0;
    });
    return result;
}

Store::Board Store::board(int id) const
{
    if (!isOpen())
        return Board();
    QSqlQuery query(db());
    query.prepare(QStringLiteral("SELECT %1 FROM boards WHERE id = ?").arg(BoardColumns));
    query.addBindValue(id);
    return exec(query) && query.next() ? boardFrom(query) : Board();
}

QVector<int> Store::saveBoards(const QJsonArray &boards, const QString &me)
{
    QVector<int> changed;
    if (!isOpen())
        return changed;

    // What we had: the ETags tell which boards have changed
    QHash<int, QString> oldEtags;
    QHash<int, bool> hasLists;
    {
        QSqlQuery query(db());
        query.prepare(QStringLiteral("SELECT id, etag, stacks_etag FROM boards"));
        exec(query);
        while (query.next()) {
            oldEtags.insert(query.value(0).toInt(), query.value(1).toString());
            hasLists.insert(query.value(0).toInt(), !query.value(2).toString().isEmpty());
        }
    }

    QSqlDatabase database = db();
    database.transaction();
    QSet<int> seen;
    for (const QJsonValue &value : boards) {
        const QJsonObject object = value.toObject();
        if (deleted(object))
            continue;   // in the trash, waiting to be deleted for good
        const int id = idOf(object);
        seen.insert(id);

        QStringList uids;
        QVariantList people;
        auto addPerson = [&](const QString &uid, const QString &name) {
            if (uid.isEmpty() || uid == me || uids.contains(uid) || uids.size() >= MaxPeople)
                return;
            uids.append(uid);
            QVariantMap person;
            person.insert(QStringLiteral("uid"), uid);
            person.insert(QStringLiteral("name"), name.isEmpty() ? uid : name);
            people.append(person);
        };
        // Someone else's board shared with me: their face first
        const QJsonObject owner = object.value(QStringLiteral("owner")).toObject();
        addPerson(owner.value(QStringLiteral("uid")).toString(),
                  owner.value(QStringLiteral("displayname")).toString());
        const QJsonArray acl = object.value(QStringLiteral("acl")).toArray();
        QString shareName;
        for (const QJsonValue &entry : acl) {
            const QJsonObject rule = entry.toObject();
            const QJsonObject participant = rule.value(QStringLiteral("participant")).toObject();
            const QString uid = participant.value(QStringLiteral("uid")).toString();
            const QString name = participant.value(QStringLiteral("displayname")).toString();
            if (acl.size() == 1)
                shareName = name.isEmpty() ? uid : name;
            if (rule.value(QStringLiteral("type")).toInt() == 0)   // a user, not a group or team
                addPerson(uid, name);
        }

        const QString etag = object.value(QStringLiteral("ETag")).toString();
        if (!oldEtags.contains(id) || oldEtags.value(id) != etag || etag.isEmpty() || !hasLists.value(id))
            changed.append(id);

        // Update, or insert when new. (Not INSERT OR REPLACE: that would
        // delete the board's lists through the foreign key.)
        const QVariantList values = QVariantList()
                << object.value(QStringLiteral("title")).toString()
                << hexColor(object.value(QStringLiteral("color")).toString())
                << (object.value(QStringLiteral("archived")).toBool() ? 1 : 0)
                << acl.size() << shareName << toJson(people) << etag << id;
        QSqlQuery query(db());
        query.prepare(QStringLiteral(
            "UPDATE boards SET title = ?, color = ?, archived = ?, share_count = ?,"
            " share_name = ?, people = ?, etag = ? WHERE id = ?"));
        for (const QVariant &v : values)
            query.addBindValue(v);
        if (exec(query) && query.numRowsAffected() == 0) {
            QSqlQuery insert(db());
            insert.prepare(QStringLiteral(
                "INSERT INTO boards (title, color, archived, share_count, share_name, people, etag, id)"
                " VALUES (?, ?, ?, ?, ?, ?, ?, ?)"));
            for (const QVariant &v : values)
                insert.addBindValue(v);
            exec(insert);
        }
    }
    // Boards that are gone: deleted, or no longer shared with me
    for (auto it = oldEtags.constBegin(); it != oldEtags.constEnd(); ++it) {
        if (!seen.contains(it.key())) {
            QSqlQuery query(db());
            query.prepare(QStringLiteral("DELETE FROM boards WHERE id = ?"));
            query.addBindValue(it.key());
            exec(query);
        }
    }
    database.commit();
    return changed;
}

QVector<Store::Stack> Store::stacks(int boardId) const
{
    QVector<Stack> result;
    if (!isOpen())
        return result;
    QHash<int, int> index;
    {
        QSqlQuery query(db());
        query.prepare(QStringLiteral("SELECT id, title FROM stacks WHERE board_id = ? ORDER BY position"));
        query.addBindValue(boardId);
        exec(query);
        while (query.next()) {
            Stack stack;
            stack.id = query.value(0).toInt();
            stack.title = query.value(1).toString();
            index.insert(stack.id, result.size());
            result.append(stack);
        }
    }
    QSqlQuery query(db());
    query.prepare(QStringLiteral(
        "SELECT id, stack_id, title, description, due, done, attachments, comments, labels, people"
        " FROM cards WHERE board_id = ? ORDER BY position"));
    query.addBindValue(boardId);
    exec(query);
    while (query.next()) {
        Card card;
        card.id = query.value(0).toInt();
        card.stackId = query.value(1).toInt();
        card.title = query.value(2).toString();
        card.description = query.value(3).toString();
        card.due = parseDate(QJsonValue(query.value(4).toString()));
        card.done = query.value(5).toBool();
        card.attachments = query.value(6).toInt();
        card.comments = query.value(7).toInt();
        card.labels = fromJson(query.value(8).toString());
        card.people = fromJson(query.value(9).toString());
        const int at = index.value(card.stackId, -1);
        if (at >= 0)
            result[at].cards.append(card);
    }
    return result;
}

// Lists that have never been moved can share the same "order"; ties are
// broken by id (the order they were made). Cards: order, made, id.
void Store::saveStacks(int boardId, const QJsonArray &stacksJson, const QString &etag)
{
    if (!isOpen())
        return;
    QVector<QJsonObject> stacks;
    for (const QJsonValue &value : stacksJson) {
        if (!deleted(value.toObject()))
            stacks.append(value.toObject());
    }
    std::sort(stacks.begin(), stacks.end(), [](const QJsonObject &a, const QJsonObject &b) {
        return order(a) != order(b) ? order(a) < order(b) : idOf(a) < idOf(b);
    });

    QSqlDatabase database = db();
    database.transaction();
    {
        QSqlQuery query(db());
        query.prepare(QStringLiteral("DELETE FROM cards WHERE board_id = ?"));
        query.addBindValue(boardId);
        exec(query);
        query.prepare(QStringLiteral("DELETE FROM stacks WHERE board_id = ?"));
        query.addBindValue(boardId);
        exec(query);
    }
    QSqlQuery insertStack(db());
    insertStack.prepare(QStringLiteral("INSERT OR REPLACE INTO stacks (id, board_id, title, position) VALUES (?, ?, ?, ?)"));
    QSqlQuery insertCard(db());
    insertCard.prepare(QStringLiteral(
        "INSERT OR REPLACE INTO cards (id, stack_id, board_id, title, description, position, due, done,"
        " attachments, comments, labels, people) VALUES (?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?)"));
    int cardCount = 0;
    for (int s = 0; s < stacks.size(); ++s) {
        const QJsonObject stack = stacks.at(s);
        const int stackId = idOf(stack);
        insertStack.addBindValue(stackId);
        insertStack.addBindValue(boardId);
        insertStack.addBindValue(stack.value(QStringLiteral("title")).toString());
        insertStack.addBindValue(s);
        exec(insertStack);

        QVector<QJsonObject> cards;
        for (const QJsonValue &value : stack.value(QStringLiteral("cards")).toArray()) {
            const QJsonObject card = value.toObject();
            if (!card.value(QStringLiteral("archived")).toBool() && !deleted(card))
                cards.append(card);
        }
        std::sort(cards.begin(), cards.end(), [](const QJsonObject &a, const QJsonObject &b) {
            if (order(a) != order(b))
                return order(a) < order(b);
            const double ca = a.value(QStringLiteral("createdAt")).toDouble();
            const double cb = b.value(QStringLiteral("createdAt")).toDouble();
            return ca != cb ? ca < cb : idOf(a) < idOf(b);
        });
        cardCount += cards.size();

        for (int c = 0; c < cards.size(); ++c) {
            const QJsonObject card = cards.at(c);
            QVariantList labels;
            for (const QJsonValue &value : card.value(QStringLiteral("labels")).toArray()) {
                const QJsonObject label = value.toObject();
                const QString color = hexColor(label.value(QStringLiteral("color")).toString());
                QVariantMap map;
                map.insert(QStringLiteral("title"), label.value(QStringLiteral("title")).toString());
                map.insert(QStringLiteral("color"), color);
                map.insert(QStringLiteral("textColor"), textColorFor(color));
                labels.append(map);
            }
            QVariantList people;
            for (const QJsonValue &value : card.value(QStringLiteral("assignedUsers")).toArray()) {
                if (people.size() >= MaxPeople)
                    break;
                const QJsonObject participant = value.toObject().value(QStringLiteral("participant")).toObject();
                const QString uid = participant.value(QStringLiteral("uid")).toString();
                if (uid.isEmpty())
                    continue;
                const QString name = participant.value(QStringLiteral("displayname")).toString();
                QVariantMap person;
                person.insert(QStringLiteral("uid"), uid);
                person.insert(QStringLiteral("name"), name.isEmpty() ? uid : name);
                people.append(person);
            }
            insertCard.addBindValue(idOf(card));
            insertCard.addBindValue(stackId);
            insertCard.addBindValue(boardId);
            insertCard.addBindValue(card.value(QStringLiteral("title")).toString());
            insertCard.addBindValue(card.value(QStringLiteral("description")).toString());
            insertCard.addBindValue(c);
            insertCard.addBindValue(card.value(QStringLiteral("duedate")).toString());
            insertCard.addBindValue(parseDate(card.value(QStringLiteral("done"))).isValid() ? 1 : 0);
            insertCard.addBindValue(card.value(QStringLiteral("attachmentCount")).toInt());
            insertCard.addBindValue(card.value(QStringLiteral("commentsCount")).toInt());
            insertCard.addBindValue(toJson(labels));
            insertCard.addBindValue(toJson(people));
            exec(insertCard);
        }
    }
    QSqlQuery update(db());
    update.prepare(QStringLiteral("UPDATE boards SET stacks_etag = ?, card_count = ? WHERE id = ?"));
    update.addBindValue(etag);
    update.addBindValue(cardCount);
    update.addBindValue(boardId);
    exec(update);
    database.commit();
}

void Store::invalidateBoard(int boardId)
{
    if (!isOpen())
        return;
    QSqlQuery query(db());
    query.prepare(QStringLiteral("UPDATE boards SET etag = '' WHERE id = ?"));
    query.addBindValue(boardId);
    exec(query);
}
