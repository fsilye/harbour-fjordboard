// Copyright (c) 2026 Frank Paul Silye
// SPDX-License-Identifier: GPL-3.0-or-later

#ifndef FJORDBOARD_ACCOUNT_H
#define FJORDBOARD_ACCOUNT_H

#include <QObject>
#include <QString>
#include <QTimer>
#include <QElapsedTimer>
#include <QPointer>
#include <QJsonObject>
#include <QNetworkRequest>
#include <functional>

class QNetworkAccessManager;
class QNetworkReply;

class SecretStore;

// The one account FjordBoard talks to. Logging in uses the server's
// Login Flow v2: the browser opens the server's own login page, the app
// asks the server every two seconds until the user has granted access and
// then gets an app password. The password lives in Sailfish Secrets, the
// rest in the app's settings. Only the server's public REST and OCS
// interfaces are used.
class Account : public QObject
{
    Q_OBJECT
    Q_PROPERTY(State state READ state NOTIFY stateChanged)
    Q_PROPERTY(bool loggedIn READ loggedIn NOTIFY stateChanged)
    Q_PROPERTY(bool busy READ busy NOTIFY stateChanged)
    Q_PROPERTY(Error error READ error NOTIFY errorChanged)
    Q_PROPERTY(QString errorDetail READ errorDetail NOTIFY errorChanged)
    Q_PROPERTY(QString loginUrl READ loginUrl NOTIFY loginUrlChanged)
    Q_PROPERTY(QString server READ server NOTIFY accountChanged)
    Q_PROPERTY(QString lastServer READ lastServer NOTIFY accountChanged)
    Q_PROPERTY(QString loginName READ loginName NOTIFY accountChanged)
    Q_PROPERTY(QString userId READ userId NOTIFY accountChanged)
    Q_PROPERTY(QString displayName READ displayName NOTIFY accountChanged)
    Q_PROPERTY(QString serverVersion READ serverVersion NOTIFY accountChanged)
    Q_PROPERTY(QString deckVersion READ deckVersion NOTIFY accountChanged)
    Q_PROPERTY(bool canCreateBoards READ canCreateBoards NOTIFY accountChanged)

public:
    enum State {
        Restoring,   // reading the stored account at start
        LoggedOut,
        Starting,    // asking the server for a login page
        Waiting,     // the browser is open, waiting for the user
        Checking,    // checking that the server has Deck
        LoggedIn,
        LoggingOut
    };
    Q_ENUM(State)

    enum Error {
        NoError,
        BadAddress,      // the address cannot be a server
        NotAServer,      // no Login Flow v2 at the address
        NetworkError,    // detail: Qt's text
        TimedOut,        // the user did not log in within 20 minutes
        NoDeck,          // logged in, but the server has no Deck app
        AccessRevoked,   // the app password was removed on the server
        SecretsError,    // detail: the Secrets daemon's text
        ServerError      // detail: HTTP status
    };
    Q_ENUM(Error)

    explicit Account(QObject *parent = nullptr);
    ~Account();

    // The app's one account, for the models QML creates
    static Account *current() { return s_current; }

    State state() const { return m_state; }
    bool loggedIn() const { return m_state == LoggedIn; }
    bool busy() const;
    Error error() const { return m_error; }
    QString errorDetail() const { return m_errorDetail; }
    QString loginUrl() const { return m_loginUrl; }
    QString server() const { return m_server; }
    QString lastServer() const { return m_lastServer; }
    QString loginName() const { return m_loginName; }
    QString userId() const { return m_userId; }
    QString displayName() const { return m_displayName; }
    QString serverVersion() const { return m_serverVersion; }
    QString deckVersion() const { return m_deckVersion; }
    bool canCreateBoards() const { return m_canCreateBoards; }

    // A request with the account's login, for path on the account's server
    QNetworkRequest apiRequest(const QString &path) const;
    QNetworkAccessManager *network() const { return m_net; }

    Q_INVOKABLE void login(const QString &address);
    Q_INVOKABLE void cancel();
    Q_INVOKABLE void logout();
    Q_INVOKABLE void clearError();

signals:
    void stateChanged();
    void errorChanged();
    void loginUrlChanged();
    void accountChanged();
    // The browser should open the server's login page
    void openBrowser(const QString &url);

private:
    static Account *s_current;
    void restore();
    void setState(State state);
    void fail(Error error, const QString &detail = QString());
    void poll();
    void check(const QString &server, const QString &loginName, const QString &password, bool fresh);
    void save();
    void forget();
    void revokeAndForget(const QString &server, const QString &loginName, const QString &password);

    QNetworkRequest request(const QString &url) const;
    QNetworkRequest authRequest(const QString &server, const QString &path,
                                const QString &loginName, const QString &password) const;
    void finished(QNetworkReply *reply, std::function<void(int status, const QJsonObject &json)> handler);

    QNetworkAccessManager *m_net;
    SecretStore *m_secrets;
    QTimer m_pollTimer;
    QElapsedTimer m_waited;
    QPointer<QNetworkReply> m_reply;
    int m_generation = 0;   // bumped by cancel/logout so late replies are ignored

    State m_state = Restoring;
    Error m_error = NoError;
    QString m_errorDetail;
    QString m_loginUrl;
    QString m_pollEndpoint;
    QString m_pollToken;

    QString m_server;
    QString m_lastServer;
    QString m_loginName;
    QString m_password;
    QString m_userId;
    QString m_displayName;
    QString m_serverVersion;
    QString m_deckVersion;
    bool m_canCreateBoards = false;
};

#endif
