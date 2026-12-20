// Copyright (c) 2026 Frank Paul Silye
// SPDX-License-Identifier: GPL-3.0-or-later

// Compiles every QML file with the app's own C++ types and Silica, without
// a screen, and prints syntax errors, unknown types and unknown properties.
// Run through tools/check-qml.sh. Keep the types in step with src/main.cpp.

#include <QGuiApplication>
#include <QQmlEngine>
#include <QQmlComponent>
#include <QtQml>
#include <QDirIterator>
#include <cstdio>
#include "account.h"
#include "boardsmodel.h"
#include "boardmodel.h"
#include "carddetails.h"
#include "syncengine.h"
int main(int argc, char **argv) {
    QGuiApplication app(argc, argv);
    qmlRegisterUncreatableType<Account>("FjordBoard", 1, 0, "Account", QStringLiteral("x"));
    qmlRegisterUncreatableType<BoardsModel>("FjordBoard", 1, 0, "BoardsModel", QStringLiteral("x"));
    qmlRegisterType<BoardModel>("FjordBoard", 1, 0, "BoardModel");
    qmlRegisterUncreatableType<CardsModel>("FjordBoard", 1, 0, "CardsModel", QStringLiteral("x"));
    qmlRegisterType<CardDetails>("FjordBoard", 1, 0, "CardDetails");
    qmlRegisterUncreatableType<SyncEngine>("FjordBoard", 1, 0, "SyncEngine", QStringLiteral("x"));
    QQmlEngine engine;
    int bad = 0;
    QDirIterator it(QString::fromLatin1(argv[1]), QStringList() << QStringLiteral("*.qml"), QDir::Files, QDirIterator::Subdirectories);
    while (it.hasNext()) {
        const QString f = it.next();
        QQmlComponent c(&engine, QUrl::fromLocalFile(f));
        while (c.isLoading()) app.processEvents();
        if (c.isError()) { ++bad; for (auto &e : c.errors()) printf("%s\n", qPrintable(e.toString())); }
        else printf("ok %s\n", qPrintable(f));
    }
    return bad;
}
