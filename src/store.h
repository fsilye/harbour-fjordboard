// Copyright (c) 2026 Frank Paul Silye
// SPDX-License-Identifier: GPL-3.0-or-later

#ifndef FJORDBOARD_STORE_H
#define FJORDBOARD_STORE_H

#include <QDateTime>
#include <QJsonArray>
#include <QString>
#include <QVariantList>
#include <QVector>

// The local database (SQLite): boards, their lists and cards, as the
// server last sent them, with the ETags that let the app ask only for
// what has changed. One database per account; it is deleted on logout.
class Store
{
public:
    struct Board {
        int id = 0;
        QString title;
        QString color;          // "#rrggbb"
        bool archived = false;
        int cardCount = -1;     // -1 until the lists have been fetched
        int shareCount = 0;
        QString shareName;
        QVariantList people;    // [{uid, name}]
        QString etag;           // the board's own ETag from the board list
        QString stacksEtag;     // the ETag header of its lists, for If-None-Match
    };

    struct Card {
        int id = 0;
        int stackId = 0;
        QString title;
        QString description;
        QVariantList labels;    // [{title, color, textColor}]
        QDateTime due;
        bool done = false;
        int attachments = 0;
        int comments = 0;
        QVariantList people;
    };

    struct Stack {
        int id = 0;
        QString title;
        QVector<Card> cards;
    };

    static Store &instance();

    // Opens the database for this account; a database of another account
    // is wiped first
    bool open(const QString &server, const QString &user);
    void close();
    // Closes and deletes the database (logout)
    void remove();
    bool isOpen() const;

    QString meta(const QString &key) const;
    void setMeta(const QString &key, const QString &value);

    // Board list
    QVector<Board> boards() const;
    Board board(int id) const;
    // Replaces the board list with what the server sent (GET /boards).
    // Returns the ids of boards whose ETag changed or are new.
    QVector<int> saveBoards(const QJsonArray &boards, const QString &me);

    // One board's lists and cards (GET /boards/{id}/stacks)
    QVector<Stack> stacks(int boardId) const;
    void saveStacks(int boardId, const QJsonArray &stacks, const QString &etag);
    // Forget a board's ETag, so its lists are fetched again next time
    void invalidateBoard(int boardId);

private:
    Store() = default;
    bool migrate();
    QString path() const;
};

#endif
