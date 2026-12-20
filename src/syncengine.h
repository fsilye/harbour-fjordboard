// Copyright (c) 2026 Frank Paul Silye
// SPDX-License-Identifier: GPL-3.0-or-later

#ifndef FJORDBOARD_SYNCENGINE_H
#define FJORDBOARD_SYNCENGINE_H

#include <QDateTime>
#include <QObject>
#include <QSet>
#include <QTimer>

class Account;
class QNetworkConfigurationManager;
class QNetworkReply;

// Brings the local database up to date with the server, asking only for
// what has changed:
//  - the board list with If-None-Match: 304 when no board has changed
//  - each board's ETag in that list tells which boards have new cards
//  - only those boards' lists are fetched, again with If-None-Match
// Every request is logged (category fjordboard.sync) with its answer.
class SyncEngine : public QObject
{
    Q_OBJECT
    Q_PROPERTY(bool online READ online NOTIFY onlineChanged)
    Q_PROPERTY(bool syncing READ syncing NOTIFY syncingChanged)
    Q_PROPERTY(QDateTime lastSync READ lastSync NOTIFY lastSyncChanged)
    Q_PROPERTY(Error error READ error NOTIFY errorChanged)
    Q_PROPERTY(QString errorDetail READ errorDetail NOTIFY errorChanged)
    // The server could not be reached the last time: showing stored data
    Q_PROPERTY(bool offline READ offline NOTIFY offlineChanged)

public:
    enum Error { NoError, NetworkError, ServerError };
    Q_ENUM(Error)

    explicit SyncEngine(Account *account, QObject *parent = nullptr);
    static SyncEngine *instance() { return s_instance; }

    bool online() const;
    bool syncing() const { return m_pending > 0; }
    QDateTime lastSync() const { return m_lastSync; }
    Error error() const { return m_error; }
    QString errorDetail() const { return m_errorDetail; }
    bool offline() const { return !online() || m_error == NetworkError; }

    // The board list and every changed board
    Q_INVOKABLE void syncAll();
    // One board's lists and cards (when it is opened)
    Q_INVOKABLE void syncBoard(int boardId);
    // Syncs when the last sync is older than a minute (the app was opened)
    Q_INVOKABLE void syncIfStale();
    Q_INVOKABLE bool isSyncingBoard(int boardId) const { return m_boardsSyncing.contains(boardId); }

signals:
    void onlineChanged();
    void syncingChanged();
    void lastSyncChanged();
    void errorChanged();
    void offlineChanged();
    void boardsChanged();               // the board list in the database changed
    void boardChanged(int boardId);     // a board's lists or cards changed
    void boardSyncChanged(int boardId); // started or finished syncing a board
    void storeReset();                  // the database was opened or removed

private:
    void accountStateChanged();
    void openStore();
    void started();
    void finished();
    void setError(Error error, const QString &detail);
    void requestFinished(QNetworkReply *reply);

    static SyncEngine *s_instance;
    Account *m_account;
    QNetworkConfigurationManager *m_network;
    int m_pending = 0;
    int m_generation = 0;
    bool m_requestFailed = false;
    bool m_allRunning = false;
    QSet<int> m_boardsSyncing;
    QDateTime m_lastSync;
    Error m_error = NoError;
    QString m_errorDetail;
    bool m_wasOffline = false;
};

#endif
