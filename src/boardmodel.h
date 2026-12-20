// Copyright (c) 2026 Frank Paul Silye
// SPDX-License-Identifier: GPL-3.0-or-later

#ifndef FJORDBOARD_BOARDMODEL_H
#define FJORDBOARD_BOARDMODEL_H

#include <QAbstractListModel>
#include <QDateTime>
#include <QVariantList>
#include <QVector>

#include "store.h"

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
        PeopleRole,       // [{uid, name}]
        DescriptionRole
    };

    typedef Store::Card Card;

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

// One board: its lists, each with its cards, read from the local
// database. Opening the board asks SyncEngine to bring it up to date.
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

    int rowCount(const QModelIndex &parent = QModelIndex()) const override;
    QVariant data(const QModelIndex &index, int role) const override;
    QHash<int, QByteArray> roleNames() const override;

    int boardId() const { return m_boardId; }
    void setBoardId(int id);
    bool loading() const;
    bool loaded() const;
    Error error() const;
    QString errorDetail() const;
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

    void reload();

    QVector<Stack> m_stacks;
    int m_boardId = 0;
};

#endif
