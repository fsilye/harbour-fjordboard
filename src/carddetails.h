// Copyright (c) 2026 Frank Paul Silye
// SPDX-License-Identifier: GPL-3.0-or-later

#ifndef FJORDBOARD_CARDDETAILS_H
#define FJORDBOARD_CARDDETAILS_H

#include <QDateTime>
#include <QJsonObject>
#include <QObject>
#include <QPointer>
#include <QVariantList>

class QNetworkReply;
class QFile;

// Everything about one card (mockup E): description, labels, due date,
// the people on it, attachments and comments. The page sets boardId,
// stackId and cardId; the card is then fetched from the server.
class CardDetails : public QObject
{
    Q_OBJECT
    Q_PROPERTY(int boardId READ boardId WRITE setBoardId NOTIFY idsChanged)
    Q_PROPERTY(int stackId READ stackId WRITE setStackId NOTIFY idsChanged)
    Q_PROPERTY(int cardId READ cardId WRITE setCardId NOTIFY idsChanged)

    Q_PROPERTY(bool loading READ loading NOTIFY loadingChanged)
    Q_PROPERTY(bool loaded READ loaded NOTIFY cardChanged)
    Q_PROPERTY(Error error READ error NOTIFY errorChanged)
    Q_PROPERTY(QString errorDetail READ errorDetail NOTIFY errorChanged)

    Q_PROPERTY(QString title READ title NOTIFY cardChanged)
    Q_PROPERTY(QString description READ description NOTIFY cardChanged)
    Q_PROPERTY(QVariantList labels READ labels NOTIFY cardChanged)
    Q_PROPERTY(QDateTime due READ due NOTIFY cardChanged)
    Q_PROPERTY(bool hasDue READ hasDue NOTIFY cardChanged)
    Q_PROPERTY(bool done READ done NOTIFY cardChanged)
    Q_PROPERTY(QDateTime doneAt READ doneAt NOTIFY cardChanged)
    Q_PROPERTY(QVariantList people READ people NOTIFY cardChanged)
    Q_PROPERTY(QString webUrl READ webUrl NOTIFY idsChanged)

    Q_PROPERTY(QVariantList attachments READ attachments NOTIFY attachmentsChanged)
    Q_PROPERTY(bool attachmentsLoaded READ attachmentsLoaded NOTIFY attachmentsChanged)
    Q_PROPERTY(QVariantList comments READ comments NOTIFY commentsChanged)
    Q_PROPERTY(bool commentsLoaded READ commentsLoaded NOTIFY commentsChanged)

    Q_PROPERTY(int downloadingId READ downloadingId NOTIFY downloadChanged)
    Q_PROPERTY(qreal downloadProgress READ downloadProgress NOTIFY downloadChanged)

public:
    enum Error { NoError, NetworkError, ServerError };
    Q_ENUM(Error)

    explicit CardDetails(QObject *parent = nullptr);
    ~CardDetails();

    int boardId() const { return m_boardId; }
    int stackId() const { return m_stackId; }
    int cardId() const { return m_cardId; }
    void setBoardId(int id);
    void setStackId(int id);
    void setCardId(int id);

    bool loading() const { return m_pending > 0; }
    bool loaded() const { return m_loaded; }
    Error error() const { return m_error; }
    QString errorDetail() const { return m_errorDetail; }

    QString title() const { return m_title; }
    QString description() const { return m_description; }
    QVariantList labels() const { return m_labels; }
    QDateTime due() const { return m_due; }
    bool hasDue() const { return m_due.isValid(); }
    bool done() const { return m_doneAt.isValid(); }
    QDateTime doneAt() const { return m_doneAt; }
    QVariantList people() const { return m_people; }
    QString webUrl() const;

    QVariantList attachments() const { return m_attachments; }
    bool attachmentsLoaded() const { return m_attachmentsLoaded; }
    QVariantList comments() const { return m_comments; }
    bool commentsLoaded() const { return m_commentsLoaded; }

    int downloadingId() const { return m_downloadingId; }
    qreal downloadProgress() const { return m_downloadProgress; }

    Q_INVOKABLE void refresh();
    // Saves the attachment in Downloads and emits downloaded(fileUrl)
    Q_INVOKABLE void openAttachment(int attachmentId);
    Q_INVOKABLE void cancelDownload();

signals:
    void idsChanged();
    void loadingChanged();
    void errorChanged();
    void cardChanged();
    void attachmentsChanged();
    void commentsChanged();
    void downloadChanged();
    void downloaded(const QString &fileUrl);
    void downloadFailed(const QString &error);

private:
    void maybeLoad();
    void loadCard();
    void loadAttachments(const QString &apiVersion);
    void loadComments();
    void parseCard(const QJsonObject &object);
    void started();
    void finished();
    QString cardPath(const QString &apiVersion) const;
    QString attachmentUrl(const QVariantMap &attachment) const;
    void endDownload();

    int m_boardId = 0;
    int m_stackId = 0;
    int m_cardId = 0;
    int m_generation = 0;
    int m_pending = 0;
    bool m_loaded = false;
    Error m_error = NoError;
    QString m_errorDetail;

    QString m_title;
    QString m_description;
    QVariantList m_labels;
    QDateTime m_due;
    QDateTime m_doneAt;
    QVariantList m_people;

    QVariantList m_attachments;
    bool m_attachmentsLoaded = false;
    QVariantList m_comments;
    bool m_commentsLoaded = false;

    QPointer<QNetworkReply> m_download;
    QFile *m_downloadFile = nullptr;
    int m_downloadingId = -1;
    qreal m_downloadProgress = 0;
};

#endif
