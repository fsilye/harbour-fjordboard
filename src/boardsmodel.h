// Copyright (c) 2026 Frank Paul Silye
// SPDX-License-Identifier: GPL-3.0-or-later

#ifndef FJORDBOARD_BOARDSMODEL_H
#define FJORDBOARD_BOARDSMODEL_H

#include <QAbstractListModel>
#include <QVector>

#include "store.h"

class SyncEngine;

// The user's boards (mockup A), read from the local database: colour,
// title, number of cards, who the board is shared with, archived boards
// last. SyncEngine updates the database; this model follows it.
class BoardsModel : public QAbstractListModel
{
    Q_OBJECT
    Q_PROPERTY(bool loading READ loading NOTIFY loadingChanged)
    Q_PROPERTY(bool loaded READ loaded NOTIFY loadingChanged)
    Q_PROPERTY(Error error READ error NOTIFY errorChanged)
    Q_PROPERTY(QString errorDetail READ errorDetail NOTIFY errorChanged)
    Q_PROPERTY(int count READ rowCount NOTIFY countChanged)

public:
    enum Error { NoError, NetworkError, ServerError };
    Q_ENUM(Error)

    enum Roles {
        BoardIdRole = Qt::UserRole + 1,
        TitleRole,
        ColorRole,       // "#rrggbb"
        ArchivedRole,
        CardCountRole,   // -1 while unknown
        ShareCountRole,  // users, groups and teams the board is shared with
        ShareNameRole,   // the name when it is shared with just one
        PeopleRole       // [{uid, name}] for the avatars, at most three
    };

    explicit BoardsModel(SyncEngine *sync, QObject *parent = nullptr);

    int rowCount(const QModelIndex &parent = QModelIndex()) const override;
    QVariant data(const QModelIndex &index, int role) const override;
    QHash<int, QByteArray> roleNames() const override;

    bool loading() const;
    bool loaded() const;
    Error error() const;
    QString errorDetail() const;

    Q_INVOKABLE void refresh();

signals:
    void loadingChanged();
    void errorChanged();
    void countChanged();

private:
    void reload();

    SyncEngine *m_sync;
    QVector<Store::Board> m_boards;
};

#endif
