// Copyright (c) 2026 Frank Paul Silye
// SPDX-License-Identifier: GPL-3.0-or-later

#include <QGuiApplication>
#include <QQmlContext>
#include <QQmlEngine>
#include <QtQml>
#include <QQuickView>
#include <QScopedPointer>

#include <sailfishapp.h>

#include "account.h"
#include "authnetwork.h"
#include "boardsmodel.h"
#include "boardmodel.h"
#include "carddetails.h"
#include "store.h"
#include "syncengine.h"

int main(int argc, char *argv[])
{
    QScopedPointer<QGuiApplication> app(SailfishApp::application(argc, argv));
    // The same names as in the .desktop file: Sailjail lets the app write only to their folders
    app->setOrganizationName(QStringLiteral("io.github.fsilye"));
    app->setApplicationName(QStringLiteral("harbour-fjordboard"));
    app->setApplicationVersion(QStringLiteral(APP_VERSION));

    // Account.LoggedIn etc. in QML; the one account is the context property "account"
    qmlRegisterUncreatableType<Account>("FjordBoard", 1, 0, "Account",
                                        QStringLiteral("Use the context property account"));
    qmlRegisterUncreatableType<BoardsModel>("FjordBoard", 1, 0, "BoardsModel",
                                            QStringLiteral("Use the context property boards"));
    qmlRegisterType<BoardModel>("FjordBoard", 1, 0, "BoardModel");
    qmlRegisterUncreatableType<CardsModel>("FjordBoard", 1, 0, "CardsModel",
                                           QStringLiteral("Comes from BoardModel"));
    qmlRegisterType<CardDetails>("FjordBoard", 1, 0, "CardDetails");
    qmlRegisterUncreatableType<SyncEngine>("FjordBoard", 1, 0, "SyncEngine",
                                           QStringLiteral("Use the context property sync"));
    Account account;
    // The local database and keeping it up to date
    SyncEngine sync(&account);
    BoardsModel boards(&sync);
    // Avatars are loaded by QML: with the account's login, only for its server
    AuthNetworkFactory networkFactory;

    QScopedPointer<QQuickView> view(SailfishApp::createView());
    view->engine()->setNetworkAccessManagerFactory(&networkFactory);
    view->rootContext()->setContextProperty(QStringLiteral("account"), &account);
    view->rootContext()->setContextProperty(QStringLiteral("boards"), &boards);
    view->rootContext()->setContextProperty(QStringLiteral("sync"), &sync);
    view->rootContext()->setContextProperty(QStringLiteral("appVersion"), QStringLiteral(APP_VERSION));
    view->setSource(SailfishApp::pathToMainQml());
    view->show();
    const int result = app->exec();
    Store::instance().close();
    return result;
}
