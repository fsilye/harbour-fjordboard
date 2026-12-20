// Copyright (c) 2026 Frank Paul Silye
// SPDX-License-Identifier: GPL-3.0-or-later

#include "carddetails.h"
#include "account.h"

#include <QColor>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QRegularExpression>
#include <QStandardPaths>
#include <QUrl>
#include <algorithm>

namespace {
const QString DeckApi = QStringLiteral("/index.php/apps/deck/api/v%1");
const qint64 MaxInlinePreview = 3 * 1024 * 1024;   // bytes; larger images get no thumbnail

QDateTime parseDate(const QJsonValue &value)
{
    const QString text = value.toString();
    return text.isEmpty() ? QDateTime() : QDateTime::fromString(text, Qt::ISODate);
}

QString textColorFor(const QString &color)
{
    const QColor c(color);
    if (!c.isValid())
        return QStringLiteral("#ffffff");
    const double luminance = 0.299 * c.redF() + 0.587 * c.greenF() + 0.114 * c.blueF();
    return luminance > 0.6 ? QStringLiteral("#1a1a1a") : QStringLiteral("#ffffff");
}

QJsonValue ocsData(const QByteArray &json)
{
    return QJsonDocument::fromJson(json).object().value(QStringLiteral("ocs"))
            .toObject().value(QStringLiteral("data"));
}

// A comment as rich text: escaped, line breaks, links, and @mentions as
// the person's name in bold
QString commentHtml(const QString &message, const QJsonArray &mentions)
{
    QString html = message.toHtmlEscaped();
    for (const QJsonValue &value : mentions) {
        const QJsonObject mention = value.toObject();
        const QString id = mention.value(QStringLiteral("mentionId")).toString().toHtmlEscaped();
        QString name = mention.value(QStringLiteral("mentionDisplayName")).toString().toHtmlEscaped();
        if (id.isEmpty())
            continue;
        if (name.isEmpty())
            name = id;
        const QString bold = QStringLiteral("<b>@%1</b>").arg(name);
        html.replace(QStringLiteral("@&quot;%1&quot;").arg(id), bold);
        html.replace(QRegularExpression(QStringLiteral("@%1(?![\\w.@-])").arg(QRegularExpression::escape(id))), bold);
    }
    static const QRegularExpression url(QStringLiteral("(https?://[^\\s<]+[^\\s<.,;:!?)'\"])"));
    html.replace(url, QStringLiteral("<a href=\"\\1\">\\1</a>"));
    html.replace(QLatin1Char('\n'), QStringLiteral("<br>"));
    return html;
}

QVariantMap person(const QJsonObject &participant)
{
    const QString uid = participant.value(QStringLiteral("uid")).toString();
    const QString name = participant.value(QStringLiteral("displayname")).toString();
    QVariantMap map;
    map.insert(QStringLiteral("uid"), uid);
    map.insert(QStringLiteral("name"), name.isEmpty() ? uid : name);
    return map;
}

// Downloads/name.ext, or Downloads/name (2).ext when that exists
QString freeDownloadPath(const QString &name)
{
    QString dir = QStandardPaths::writableLocation(QStandardPaths::DownloadLocation);
    QDir().mkpath(dir);
    QString safe = QFileInfo(name).fileName();
    if (safe.isEmpty())
        safe = QStringLiteral("attachment");
    const QFileInfo info(safe);
    const QString base = info.completeBaseName();
    const QString suffix = info.suffix().isEmpty() ? QString() : QLatin1Char('.') + info.suffix();
    QString path = dir + QLatin1Char('/') + safe;
    for (int n = 2; QFile::exists(path); ++n)
        path = dir + QLatin1Char('/') + base + QStringLiteral(" (%1)").arg(n) + suffix;
    return path;
}
}

CardDetails::CardDetails(QObject *parent)
    : QObject(parent)
{
}

CardDetails::~CardDetails()
{
    cancelDownload();
}

void CardDetails::setBoardId(int id)
{
    if (m_boardId != id) {
        m_boardId = id;
        emit idsChanged();
        maybeLoad();
    }
}

void CardDetails::setStackId(int id)
{
    if (m_stackId != id) {
        m_stackId = id;
        emit idsChanged();
        maybeLoad();
    }
}

void CardDetails::setCardId(int id)
{
    if (m_cardId != id) {
        m_cardId = id;
        emit idsChanged();
        maybeLoad();
    }
}

void CardDetails::maybeLoad()
{
    if (m_boardId > 0 && m_stackId > 0 && m_cardId > 0)
        refresh();
}

QString CardDetails::webUrl() const
{
    Account *account = Account::current();
    if (!account || m_boardId <= 0 || m_cardId <= 0)
        return QString();
    return account->server() + QStringLiteral("/index.php/apps/deck/board/%1/card/%2")
            .arg(m_boardId).arg(m_cardId);
}

QString CardDetails::cardPath(const QString &apiVersion) const
{
    return DeckApi.arg(apiVersion) + QStringLiteral("/boards/%1/stacks/%2/cards/%3")
            .arg(m_boardId).arg(m_stackId).arg(m_cardId);
}

void CardDetails::started()
{
    if (m_pending++ == 0)
        emit loadingChanged();
}

void CardDetails::finished()
{
    if (m_pending > 0 && --m_pending == 0)
        emit loadingChanged();
}

void CardDetails::refresh()
{
    Account *account = Account::current();
    if (!account || !account->loggedIn() || m_cardId <= 0)
        return;
    ++m_generation;
    if (m_pending > 0) {
        m_pending = 0;
        emit loadingChanged();
    }
    if (m_error != NoError) {
        m_error = NoError;
        m_errorDetail.clear();
        emit errorChanged();
    }
    loadCard();
    loadAttachments(QStringLiteral("1.1"));
    loadComments();
}

void CardDetails::loadCard()
{
    Account *account = Account::current();
    const int generation = m_generation;
    started();
    QNetworkReply *reply = account->network()->get(account->apiRequest(cardPath(QStringLiteral("1.0"))));
    connect(reply, &QNetworkReply::finished, this, [this, reply, generation]() {
        reply->deleteLater();
        if (generation != m_generation)
            return;
        const int status = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
        if (status == 200) {
            parseCard(QJsonDocument::fromJson(reply->readAll()).object());
        } else {
            m_error = status == 0 ? NetworkError : ServerError;
            m_errorDetail = status == 0 ? reply->errorString() : QString::number(status);
            emit errorChanged();
        }
        finished();
    });
}

void CardDetails::parseCard(const QJsonObject &object)
{
    m_title = object.value(QStringLiteral("title")).toString();
    m_description = object.value(QStringLiteral("description")).toString();
    m_due = parseDate(object.value(QStringLiteral("duedate")));
    m_doneAt = parseDate(object.value(QStringLiteral("done")));

    m_labels.clear();
    for (const QJsonValue &value : object.value(QStringLiteral("labels")).toArray()) {
        const QJsonObject label = value.toObject();
        const QString color = label.value(QStringLiteral("color")).toString();
        const QString hex = color.isEmpty() ? QString() : QLatin1Char('#') + color;
        QVariantMap map;
        map.insert(QStringLiteral("title"), label.value(QStringLiteral("title")).toString());
        map.insert(QStringLiteral("color"), hex);
        map.insert(QStringLiteral("textColor"), textColorFor(hex));
        m_labels.append(map);
    }

    m_people.clear();
    for (const QJsonValue &value : object.value(QStringLiteral("assignedUsers")).toArray()) {
        const QJsonObject participant = value.toObject().value(QStringLiteral("participant")).toObject();
        if (!participant.value(QStringLiteral("uid")).toString().isEmpty())
            m_people.append(person(participant));
    }
    m_loaded = true;
    emit cardChanged();
}

void CardDetails::loadAttachments(const QString &apiVersion)
{
    Account *account = Account::current();
    const int generation = m_generation;
    started();
    QNetworkReply *reply = account->network()->get(account->apiRequest(
            cardPath(apiVersion) + QStringLiteral("/attachments")));
    connect(reply, &QNetworkReply::finished, this, [this, reply, generation, apiVersion]() {
        reply->deleteLater();
        if (generation != m_generation)
            return;
        const int status = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
        if (status != 200 && status != 0 && apiVersion == QStringLiteral("1.1")) {
            // Older Deck: only its own attachments, through API 1.0
            loadAttachments(QStringLiteral("1.0"));
            finished();
            return;
        }
        if (status == 200) {
            Account *account = Account::current();
            const QString server = account ? account->server() : QString();
            QVariantList list;
            for (const QJsonValue &value : QJsonDocument::fromJson(reply->readAll()).array()) {
                const QJsonObject object = value.toObject();
                if (object.value(QStringLiteral("deletedAt")).toDouble() > 0)
                    continue;
                const QJsonObject extended = object.value(QStringLiteral("extendedData")).toObject();
                const QJsonObject info = extended.value(QStringLiteral("info")).toObject();
                const QString type = object.value(QStringLiteral("type")).toString();
                const QString mimetype = extended.value(QStringLiteral("mimetype")).toString();
                const qint64 size = qint64(extended.value(QStringLiteral("filesize")).toDouble());
                QString name = info.value(QStringLiteral("basename")).toString();
                if (name.isEmpty())
                    name = object.value(QStringLiteral("data")).toString();

                QVariantMap map;
                const int id = object.value(QStringLiteral("id")).toInt();
                map.insert(QStringLiteral("id"), id);
                map.insert(QStringLiteral("type"), type);
                map.insert(QStringLiteral("name"), name);
                map.insert(QStringLiteral("size"), size);
                map.insert(QStringLiteral("mimetype"), mimetype);
                const bool image = mimetype.startsWith(QStringLiteral("image/"));
                QString preview;
                if (type == QStringLiteral("file")) {
                    const qint64 fileId = qint64(extended.value(QStringLiteral("fileid")).toDouble());
                    map.insert(QStringLiteral("path"), extended.value(QStringLiteral("path")).toString());
                    if (fileId > 0 && (image || extended.value(QStringLiteral("hasPreview")).toBool()))
                        preview = server + QStringLiteral("/index.php/core/preview?fileId=%1&x=256&y=256&a=1").arg(fileId);
                } else if (image && size > 0 && size <= MaxInlinePreview) {
                    preview = server + cardPath(QStringLiteral("1.0")) + QStringLiteral("/attachments/%1").arg(id);
                }
                map.insert(QStringLiteral("preview"), preview);
                list.append(map);
            }
            m_attachments = list;
        }
        m_attachmentsLoaded = true;
        emit attachmentsChanged();
        finished();
    });
}

void CardDetails::loadComments()
{
    Account *account = Account::current();
    const int generation = m_generation;
    started();
    QNetworkReply *reply = account->network()->get(account->apiRequest(
            QStringLiteral("/ocs/v2.php/apps/deck/api/v1.0/cards/%1/comments?limit=200&offset=0&format=json")
            .arg(m_cardId)));
    connect(reply, &QNetworkReply::finished, this, [this, reply, generation]() {
        reply->deleteLater();
        if (generation != m_generation)
            return;
        const int status = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
        if (status == 200) {
            QVariantList list;
            for (const QJsonValue &value : ocsData(reply->readAll()).toArray()) {
                const QJsonObject object = value.toObject();
                QVariantMap map;
                const QString uid = object.value(QStringLiteral("actorId")).toString();
                const QString name = object.value(QStringLiteral("actorDisplayName")).toString();
                map.insert(QStringLiteral("id"), object.value(QStringLiteral("id")).toInt());
                map.insert(QStringLiteral("uid"), uid);
                map.insert(QStringLiteral("name"), name.isEmpty() ? uid : name);
                map.insert(QStringLiteral("html"), commentHtml(object.value(QStringLiteral("message")).toString(),
                                                               object.value(QStringLiteral("mentions")).toArray()));
                map.insert(QStringLiteral("date"), parseDate(object.value(QStringLiteral("creationDateTime"))));
                list.append(map);
            }
            // Oldest first, like a conversation
            std::stable_sort(list.begin(), list.end(), [](const QVariant &a, const QVariant &b) {
                return a.toMap().value(QStringLiteral("date")).toDateTime()
                        < b.toMap().value(QStringLiteral("date")).toDateTime();
            });
            m_comments = list;
        }
        m_commentsLoaded = true;
        emit commentsChanged();
        finished();
    });
}

QString CardDetails::attachmentUrl(const QVariantMap &attachment) const
{
    Account *account = Account::current();
    if (attachment.value(QStringLiteral("type")).toString() == QStringLiteral("file")) {
        // A file in the user's Files: fetch it through WebDAV
        QStringList parts;
        const QStringList segments = attachment.value(QStringLiteral("path")).toString()
                .split(QLatin1Char('/'), QString::SkipEmptyParts);
        for (const QString &segment : segments)
            parts.append(QString::fromUtf8(QUrl::toPercentEncoding(segment)));
        return account->server() + QStringLiteral("/remote.php/dav/files/")
                + QString::fromUtf8(QUrl::toPercentEncoding(account->userId()))
                + QLatin1Char('/') + parts.join(QLatin1Char('/'));
    }
    return account->server() + cardPath(QStringLiteral("1.0"))
            + QStringLiteral("/attachments/%1").arg(attachment.value(QStringLiteral("id")).toInt());
}

void CardDetails::openAttachment(int attachmentId)
{
    Account *account = Account::current();
    if (!account || !account->loggedIn() || m_download)
        return;
    QVariantMap attachment;
    for (const QVariant &value : m_attachments) {
        if (value.toMap().value(QStringLiteral("id")).toInt() == attachmentId)
            attachment = value.toMap();
    }
    if (attachment.isEmpty())
        return;

    const QString path = freeDownloadPath(attachment.value(QStringLiteral("name")).toString());
    m_downloadFile = new QFile(path, this);
    if (!m_downloadFile->open(QIODevice::WriteOnly)) {
        const QString error = m_downloadFile->errorString();
        delete m_downloadFile;
        m_downloadFile = nullptr;
        emit downloadFailed(error);
        return;
    }
    // apiRequest wants a path on the server: strip the server again
    const QString url = attachmentUrl(attachment);
    m_download = account->network()->get(account->apiRequest(url.mid(account->server().size())));
    m_downloadingId = attachmentId;
    m_downloadProgress = 0;
    emit downloadChanged();

    connect(m_download.data(), &QNetworkReply::readyRead, this, [this]() {
        if (m_download && m_downloadFile)
            m_downloadFile->write(m_download->readAll());
    });
    connect(m_download.data(), &QNetworkReply::downloadProgress, this, [this](qint64 received, qint64 total) {
        m_downloadProgress = total > 0 ? qreal(received) / total : 0;
        emit downloadChanged();
    });
    connect(m_download.data(), &QNetworkReply::finished, this, [this]() {
        QNetworkReply *reply = m_download.data();
        if (!reply || !m_downloadFile)
            return;
        const int status = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
        m_downloadFile->write(reply->readAll());
        const QString path = m_downloadFile->fileName();
        m_downloadFile->close();
        if (status == 200) {
            endDownload();
            emit downloaded(QUrl::fromLocalFile(path).toString());
        } else {
            const QString error = status == 0 ? reply->errorString() : QStringLiteral("HTTP %1").arg(status);
            QFile::remove(path);
            endDownload();
            if (reply->error() != QNetworkReply::OperationCanceledError)
                emit downloadFailed(error);
        }
    });
}

void CardDetails::endDownload()
{
    if (m_download) {
        m_download->deleteLater();
        m_download = nullptr;
    }
    delete m_downloadFile;
    m_downloadFile = nullptr;
    m_downloadingId = -1;
    m_downloadProgress = 0;
    emit downloadChanged();
}

void CardDetails::cancelDownload()
{
    if (!m_download)
        return;
    QNetworkReply *reply = m_download.data();
    const QString path = m_downloadFile ? m_downloadFile->fileName() : QString();
    reply->disconnect(this);
    reply->abort();
    if (m_downloadFile)
        m_downloadFile->close();
    if (!path.isEmpty())
        QFile::remove(path);
    endDownload();
}
