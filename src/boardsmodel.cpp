// Copyright (c) 2026 Frank Paul Silye
// SPDX-License-Identifier: GPL-3.0-or-later

#include "boardsmodel.h"
#include "syncengine.h"

BoardsModel::BoardsModel(SyncEngine *sync, QObject *parent)
    : QAbstractListModel(parent)
    , m_sync(sync)
{
    connect(sync, &SyncEngine::boardsChanged, this, &BoardsModel::reload);
    connect(sync, &SyncEngine::storeReset, this, &BoardsModel::reload);
    connect(sync, &SyncEngine::syncingChanged, this, &BoardsModel::loadingChanged);
    connect(sync, &SyncEngine::lastSyncChanged, this, &BoardsModel::loadingChanged);
    connect(sync, &SyncEngine::errorChanged, this, &BoardsModel::errorChanged);
    reload();
}

int BoardsModel::rowCount(const QModelIndex &parent) const
{
    return parent.isValid() ? 0 : m_boards.size();
}

QVariant BoardsModel::data(const QModelIndex &index, int role) const
{
    if (!index.isValid() || index.row() >= m_boards.size())
        return QVariant();
    const Store::Board &board = m_boards.at(index.row());
    switch (role) {
    case BoardIdRole: return board.id;
    case TitleRole: return board.title;
    case ColorRole: return board.color;
    case ArchivedRole: return board.archived;
    case CardCountRole: return board.cardCount;
    case ShareCountRole: return board.shareCount;
    case ShareNameRole: return board.shareName;
    case PeopleRole: return board.people;
    default: return QVariant();
    }
}

QHash<int, QByteArray> BoardsModel::roleNames() const
{
    QHash<int, QByteArray> roles;
    roles[BoardIdRole] = "boardId";
    roles[TitleRole] = "title";
    roles[ColorRole] = "boardColor";
    roles[ArchivedRole] = "archived";
    roles[CardCountRole] = "cardCount";
    roles[ShareCountRole] = "shareCount";
    roles[ShareNameRole] = "shareName";
    roles[PeopleRole] = "people";
    return roles;
}

bool BoardsModel::loading() const
{
    return m_sync->syncing();
}

bool BoardsModel::loaded() const
{
    return !m_boards.isEmpty() || m_sync->lastSync().isValid();
}

BoardsModel::Error BoardsModel::error() const
{
    return Error(int(m_sync->error()));
}

QString BoardsModel::errorDetail() const
{
    return m_sync->errorDetail();
}

void BoardsModel::refresh()
{
    m_sync->syncAll();
}

// Same boards in the same order: only the rows change, so the list keeps
// its place. Otherwise the whole list is reset.
void BoardsModel::reload()
{
    const QVector<Store::Board> boards = Store::instance().boards();
    bool sameIds = boards.size() == m_boards.size();
    for (int i = 0; sameIds && i < boards.size(); ++i)
        sameIds = boards.at(i).id == m_boards.at(i).id;
    if (sameIds) {
        m_boards = boards;
        if (!m_boards.isEmpty())
            emit dataChanged(index(0), index(m_boards.size() - 1));
    } else {
        const int before = m_boards.size();
        beginResetModel();
        m_boards = boards;
        endResetModel();
        if (before != m_boards.size())
            emit countChanged();
    }
    emit loadingChanged();
}
