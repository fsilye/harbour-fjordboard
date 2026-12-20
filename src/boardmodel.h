// Copyright (c) 2026 Frank Paul Silye
// SPDX-License-Identifier: GPL-3.0-or-later

#ifndef FJORDBOARD_BOARDMODEL_H
#define FJORDBOARD_BOARDMODEL_H

#include <QAbstractListModel>
#include <QDateTime>
#include <QVariantList>
#include <QVector>

class Account;

// The cards of one list ("stack"), in the server's order
class CardsModel : public QAbstractListModel
{
    Q_OBJECT
    Q_PROPERTY(int count READ rowCount NOTIFY countChanged)

public:
    enum Roles {
        CardIdRole = Qt::UserRole + 1,
        TitleRole,
        LabelsRole,       // [{title, color, textColor}]
        DueRole,          // QDateTime
        HasDueRole,
        DoneRole,         // marked as done (Deck 1.12+)
        AttachmentsRole,
        CommentsRole,
        PeopleRole        // [{uid, name}]
    };

    struct Card {
        int id = 0;
        QString title;
        QVariantList labels;
        QDateTime due;
        bool done = false;
        int attachments = 0;
        int comments = 0;
        QVariantList people;
    };

    explicit CardsModel(QObject *parent = nullptr) : QAbstractListModel(parent) {}

    int rowCount(const QModelIndex &parent = QModelIndex()) const override;
    QVariant data(const QModelIndex &index, int role) const override;
    QHash<int, QByteArray> roleNames() const override;

    void setCards(const QVector<Card> &cards);

signals:
    void countChanged();

private:
    QVector<Card> m_cards;
};

// One board: its lists, each with its cards. Shown at once from the last
// copy on the phone, then fetched from the server.
class BoardModel : public QAbstractListModel
{
    Q_OBJECT
    Q_PROPERTY(int boardId READ boardId WRITE setBoardId NOTIFY boardIdChanged)
    Q_PROPERTY(bool loading READ loading NOTIFY loadingChanged)
    Q_PROPERTY(bool loaded READ loaded NOTIFY loadingChanged)
    Q_PROPERTY(Error error READ error NOTIFY errorChanged)
    Q_PROPERTY(QString errorDetail READ errorDetail NOTIFY errorChanged)
    Q_PROPERTY(int count READ rowCount NOTIFY countChanged)
    Q_PROPERTY(int cardCount READ cardCount NOTIFY cardCountChanged)

public:
    enum Error { NoError, NetworkError, ServerError };
    Q_ENUM(Error)

    enum Roles {
        StackIdRole = Qt::UserRole + 1,
        TitleRole,
        CardsRole,        // CardsModel*
        CardCountRole
    };

    explicit BoardModel(QObject *parent = nullptr);

    // Set once in main(): the account the boards belong to
    static void setAccount(Account *account);

    int rowCount(const QModelIndex &parent = QModelIndex()) const override;
    QVariant data(const QModelIndex &index, int role) const override;
    QHash<int, QByteArray> roleNames() const override;

    int boardId() const { return m_boardId; }
    void setBoardId(int id);
    bool loading() const { return m_loading; }
    bool loaded() const { return m_loaded; }
    Error error() const { return m_error; }
    QString errorDetail() const { return m_errorDetail; }
    int cardCount() const;

    Q_INVOKABLE void refresh();

signals:
    void boardIdChanged();
    void loadingChanged();
    void errorChanged();
    void countChanged();
    void cardCountChanged();

private:
    struct Stack {
        int id = 0;
        QString title;
        CardsModel *cards = nullptr;
    };

    bool parse(const QByteArray &json);
    void setError(Error error, const QString &detail);
    QString cachePath() const;

    QVector<Stack> m_stacks;
    int m_boardId = 0;
    int m_generation = 0;
    bool m_loading = false;
    bool m_loaded = false;
    Error m_error = NoError;
    QString m_errorDetail;
};

#endif
