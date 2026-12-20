// Copyright (c) 2026 Frank Paul Silye
// SPDX-License-Identifier: GPL-3.0-or-later

// Tests for the local database (src/store.cpp). Run with tools/run-tests.sh.

#include <QCoreApplication>
#include <QJsonDocument>
#include <QJsonArray>
#include <QSqlDatabase>
#include <QSqlQuery>
#include <cstdio>
#include "store.h"
static int fails = 0;
#define CHECK(c) do { if (!(c)) { printf("FAIL line %d: %s\n", __LINE__, #c); ++fails; } else printf("ok   %s\n", #c); } while (0)
static QJsonArray arr(const char *j) { return QJsonDocument::fromJson(QByteArray(j)).array(); }
int main(int argc, char **argv) {
    QCoreApplication app(argc, argv);
    app.setOrganizationName(QStringLiteral("t")); app.setApplicationName(QStringLiteral("t"));
    Store &s = Store::instance();
    s.remove();
    CHECK(s.open(QStringLiteral("https://x"), QStringLiteral("me")));
    { QSqlQuery q(QSqlDatabase::database(QStringLiteral("fjordboard"))); q.exec(QStringLiteral("select sqlite_version()")); q.next(); printf("sqlite %s\n", qPrintable(q.value(0).toString())); }
    QVector<int> ch = s.saveBoards(arr(R"([
      {"id":1,"title":"Hytta","color":"31cc7c","archived":false,"ETag":"a1","owner":{"uid":"me"},"acl":[]},
      {"id":2,"title":"Bryllup","color":"ff0000","archived":false,"ETag":"b1","owner":{"uid":"ola","displayname":"Ola"},"acl":[{"type":0,"participant":{"uid":"me"}}]},
      {"id":3,"title":"Gammel","archived":true,"ETag":"c1","owner":{"uid":"me"},"acl":[{"type":1,"participant":{"uid":"team","displayname":"Team"}}]},
      {"id":4,"title":"Slettet","ETag":"d1","deletedAt":12345,"owner":{"uid":"me"}}
    ])"), QStringLiteral("me"));
    CHECK(ch.size() == 3);
    QVector<Store::Board> b = s.boards();
    CHECK(b.size() == 3);
    CHECK(b[0].title == QStringLiteral("Bryllup") && b[1].title == QStringLiteral("Hytta") && b[2].archived);
    CHECK(b[0].people.size() == 1 && b[0].people[0].toMap()[QStringLiteral("name")] == QStringLiteral("Ola"));
    CHECK(b[2].shareName == QStringLiteral("Team") && b[2].shareCount == 1);
    CHECK(b[0].color == QStringLiteral("#ff0000"));
    CHECK(b[1].cardCount == -1);

    s.saveStacks(1, arr(R"([
      {"id":12,"title":"Fullført","order":999,"cards":[]},
      {"id":10,"title":"Planlagt","order":999,"cards":[
         {"id":101,"title":"B","order":1,"createdAt":5,"duedate":"2026-12-21T12:00:00+00:00","labels":[{"title":"Feil","color":"ff0000"},{"title":"Lys","color":"ffff00"}],"assignedUsers":[{"participant":{"uid":"kari","displayname":"Kari"}}],"attachmentCount":2,"commentsCount":3,"description":"- [ ] x"},
         {"id":100,"title":"A","order":1,"createdAt":4},
         {"id":102,"title":"Arkivert","order":0,"archived":true},
         {"id":103,"title":"Ferdig","order":2,"done":"2026-12-01T10:00:00+00:00"}]},
      {"id":11,"title":"Pågående","order":999,"cards":[{"id":110,"title":"C","order":0}]},
      {"id":13,"title":"Borte","order":1,"deletedAt":9,"cards":[{"id":130,"title":"X"}]}
    ])"), QStringLiteral("\"stacks-e1\""));
    QVector<Store::Stack> st = s.stacks(1);
    CHECK(st.size() == 3);
    CHECK(st.size() == 3 && st[0].title == QStringLiteral("Planlagt") && st[1].title == QStringLiteral("Pågående") && st[2].title == QStringLiteral("Fullført"));
    CHECK(st[0].cards.size() == 3);
    CHECK(st[0].cards[0].title == QStringLiteral("A") && st[0].cards[1].title == QStringLiteral("B") && st[0].cards[2].done);
    const Store::Card &c = st[0].cards[1];
    CHECK(c.due.isValid() && c.attachments == 2 && c.comments == 3 && c.description == QStringLiteral("- [ ] x"));
    CHECK(c.labels.size() == 2 && c.labels[0].toMap()[QStringLiteral("textColor")] == QStringLiteral("#ffffff") && c.labels[1].toMap()[QStringLiteral("textColor")] == QStringLiteral("#1a1a1a"));
    CHECK(c.people.size() == 1);
    CHECK(s.board(1).cardCount == 4 && s.board(1).stacksEtag == QStringLiteral("\"stacks-e1\""));

    // Same ETags: only boards without lists count as changed
    s.saveStacks(2, arr("[]"), QStringLiteral("e2"));
    s.saveStacks(3, arr("[]"), QStringLiteral("e3"));
    ch = s.saveBoards(arr(R"([
      {"id":1,"title":"Hytta","ETag":"a1","owner":{"uid":"me"}},
      {"id":2,"title":"Bryllup","ETag":"b2","owner":{"uid":"ola"}},
      {"id":3,"title":"Gammel","archived":true,"ETag":"c1","owner":{"uid":"me"}}
    ])"), QStringLiteral("me"));
    CHECK(ch.size() == 1 && ch[0] == 2);
    CHECK(s.stacks(1).size() == 3);   // update did not cascade-delete the lists

    // Board 1 gone (unshared): its lists and cards go too
    s.saveBoards(arr(R"([{"id":2,"title":"Bryllup","ETag":"b2","owner":{"uid":"ola"}}])"), QStringLiteral("me"));
    CHECK(s.boards().size() == 1);
    { QSqlQuery q(QSqlDatabase::database(QStringLiteral("fjordboard"))); q.exec(QStringLiteral("select count(*) from cards where board_id = 1")); q.next(); CHECK(q.value(0).toInt() == 0); }

    s.invalidateBoard(2);
    CHECK(s.board(2).etag.isEmpty());

    // Another account: starts afresh
    s.setMeta(QStringLiteral("boardsEtag"), QStringLiteral("x"));
    CHECK(s.open(QStringLiteral("https://other"), QStringLiteral("me")));
    CHECK(s.boards().isEmpty() && s.meta(QStringLiteral("boardsEtag")).isEmpty());
    s.remove();
    CHECK(!s.isOpen());
    printf(fails ? "%d FAILED\n" : "all passed\n", fails);
    return fails;
}
