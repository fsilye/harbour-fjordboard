// Copyright (c) 2026 Frank Paul Silye
// SPDX-License-Identifier: GPL-3.0-or-later

#include "syncengine.h"
#include "account.h"
#include "store.h"

#include <QDir>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QLoggingCategory>
#include <QNetworkAccessManager>
#include <QNetworkConfigurationManager>
#include <QNetworkReply>
#include <QStandardPaths>

Q_LOGGING_CATEGORY(lcSync, "fjordboard.sync", QtInfoMsg)

namespace {
const QString DeckApi = QStringLiteral("/index.php/apps/deck/api/v1.0");
const QString MetaBoardsEtag = QStringLiteral("boardsEtag");
const QString MetaLastSync = QStringLiteral("lastSync");
const qint64 StaleAfter = 60;   // seconds

int statusOf(QNetworkReply *reply)
{
    return reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
}

// Versions before 0.6 kept the boards in JSON files
void removeOldCache()
{
    QDir cache(QStandardPaths::writableLocation(QStandardPaths::CacheLocation));
    for (const QString &name : cache.entryList(QStringList() << QStringLiteral("boards.json")
                                               << QStringLiteral("board-*.json"), QDir::Files))
        cache.remove(name);
}
}

SyncEngine *SyncEngine::s_instance = nullptr;

SyncEngine::SyncEngine(Account *account, QObject *parent)
    : QObject(parent)
    , m_account(account)
    , m_network(new QNetworkConfigurationManager(this))
{
    s_instance = this;
    removeOldCache();
    m_wasOffline = offline();
    connect(account, &Account::stateChanged, this, &SyncEngine::accountStateChanged);
    connect(m_network, &QNetworkConfigurationManager::onlineStateChanged, this, [this](bool isOnline) {
        qCInfo(lcSync) << "network" << (isOnline ? "online" : "offline");
        emit onlineChanged();
        if (offline() != m_wasOffline) {
            m_wasOffline = offline();
            emit offlineChanged();
        }
        if (isOnline)
            syncAll();   // back online: catch up
    });
    // The stored account is known before its password has been read: open
    // its database at once, so the boards show straight away
    if (!account->server().isEmpty())
        openStore();
}

bool SyncEngine::online() const
{
    return m_network->isOnline();
}

void SyncEngine::openStore()
{
    if (Store::instance().open(m_account->server(), m_account->loginName())) {
        m_lastSync = QDateTime::fromString(Store::instance().meta(MetaLastSync), Qt::ISODate);
        emit lastSyncChanged();
        emit storeReset();
    }
}

void SyncEngine::accountStateChanged()
{
    switch (m_account->state()) {
    case Account::LoggedIn:
        openStore();
        syncAll();
        break;
    case Account::LoggedOut:
        ++m_generation;
        m_pending = 0;
        m_allRunning = false;
        m_boardsSyncing.clear();
        Store::instance().remove();
        m_lastSync = QDateTime();
        setError(NoError, QString());
        emit syncingChanged();
        emit lastSyncChanged();
        emit storeReset();
        break;
    default:
        break;
    }
}

void SyncEngine::setError(Error error, const QString &detail)
{
    if (m_error != error || m_errorDetail != detail) {
        m_error = error;
        m_errorDetail = detail;
        emit errorChanged();
    }
    if (offline() != m_wasOffline) {
        m_wasOffline = offline();
        emit offlineChanged();
    }
}

void SyncEngine::started()
{
    if (m_pending++ == 0) {
        m_requestFailed = false;
        emit syncingChanged();
    }
}

void SyncEngine::finished()
{
    if (m_pending > 0 && --m_pending == 0) {
        if (!m_requestFailed) {
            setError(NoError, QString());
            m_lastSync = QDateTime::currentDateTimeUtc();
            Store::instance().setMeta(MetaLastSync, m_lastSync.toString(Qt::ISODate));
            emit lastSyncChanged();
        }
        emit syncingChanged();
    }
}

void SyncEngine::requestFinished(QNetworkReply *reply)
{
    const int status = statusOf(reply);
    if (status == 0) {
        m_requestFailed = true;
        setError(NetworkError, reply->errorString());
    } else if (status != 200 && status != 304) {
        m_requestFailed = true;
        setError(ServerError, QString::number(status));
    }
}

void SyncEngine::syncIfStale()
{
    if (!m_lastSync.isValid() || m_lastSync.secsTo(QDateTime::currentDateTimeUtc()) > StaleAfter)
        syncAll();
}

void SyncEngine::syncAll()
{
    if (!m_account->loggedIn() || !Store::instance().isOpen() || m_allRunning)
        return;
    const int generation = m_generation;
    m_allRunning = true;
    started();

    QNetworkRequest request = m_account->apiRequest(DeckApi + QStringLiteral("/boards?details=true"));
    const QString etag = Store::instance().meta(MetaBoardsEtag);
    if (!etag.isEmpty())
        request.setRawHeader("If-None-Match", etag.toUtf8());
    QNetworkReply *reply = m_account->network()->get(request);
    connect(reply, &QNetworkReply::finished, this, [this, reply, generation]() {
        reply->deleteLater();
        if (generation != m_generation)
            return;
        const int status = statusOf(reply);
        requestFinished(reply);
        if (status == 304) {
            qCInfo(lcSync) << "boards: 304 not modified";
        } else if (status == 200) {
            const QByteArray body = reply->readAll();
            const QJsonArray boards = QJsonDocument::fromJson(body).array();
            const QVector<int> changed = Store::instance().saveBoards(boards, m_account->userId());
            Store::instance().setMeta(MetaBoardsEtag, QString::fromUtf8(reply->rawHeader("ETag")));
            qCInfo(lcSync) << "boards: 200," << boards.size() << "boards," << body.size()
                           << "bytes; changed:" << changed;
            emit boardsChanged();
            for (int id : changed) {
                if (!Store::instance().board(id).archived)
                    syncBoard(id);
            }
        } else {
            qCInfo(lcSync) << "boards: failed" << status << reply->errorString();
        }
        m_allRunning = false;
        finished();
    });
}

void SyncEngine::syncBoard(int boardId)
{
    if (!m_account->loggedIn() || !Store::instance().isOpen() || m_boardsSyncing.contains(boardId))
        return;
    const int generation = m_generation;
    started();
    m_boardsSyncing.insert(boardId);
    emit boardSyncChanged(boardId);

    QNetworkRequest request = m_account->apiRequest(
                DeckApi + QStringLiteral("/boards/%1/stacks").arg(boardId));
    const QString etag = Store::instance().board(boardId).stacksEtag;
    if (!etag.isEmpty())
        request.setRawHeader("If-None-Match", etag.toUtf8());
    QNetworkReply *reply = m_account->network()->get(request);
    connect(reply, &QNetworkReply::finished, this, [this, reply, generation, boardId]() {
        reply->deleteLater();
        if (generation != m_generation)
            return;
        const int status = statusOf(reply);
        requestFinished(reply);
        if (status == 304) {
            qCInfo(lcSync) << "board" << boardId << "lists: 304 not modified";
        } else if (status == 200) {
            const QByteArray body = reply->readAll();
            const QJsonArray stacks = QJsonDocument::fromJson(body).array();
            Store::instance().saveStacks(boardId, stacks, QString::fromUtf8(reply->rawHeader("ETag")));
            qCInfo(lcSync) << "board" << boardId << "lists: 200," << stacks.size() << "lists,"
                           << body.size() << "bytes";
            emit boardChanged(boardId);
            emit boardsChanged();   // the number of cards
        } else {
            // Try this board again next time, even if its ETag is unchanged
            Store::instance().invalidateBoard(boardId);
            qCInfo(lcSync) << "board" << boardId << "lists: failed" << status << reply->errorString();
        }
        m_boardsSyncing.remove(boardId);
        emit boardSyncChanged(boardId);
        finished();
    });
}
