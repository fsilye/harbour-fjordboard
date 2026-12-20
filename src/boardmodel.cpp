// Copyright (c) 2026 Frank Paul Silye
// SPDX-License-Identifier: GPL-3.0-or-later

#include "boardmodel.h"
#include "syncengine.h"

#include <QQmlEngine>

// ---- CardsModel ----

int CardsModel::rowCount(const QModelIndex &parent) const
{
    return parent.isValid() ? 0 : m_cards.size();
}

QVariant CardsModel::data(const QModelIndex &index, int role) const
{
    if (!index.isValid() || index.row() >= m_cards.size())
        return QVariant();
    const Card &card = m_cards.at(index.row());
    switch (role) {
    case CardIdRole: return card.id;
    case TitleRole: return card.title;
    case LabelsRole: return card.labels;
    case DueRole: return card.due;
    case HasDueRole: return card.due.isValid();
    case DoneRole: return card.done;
    case AttachmentsRole: return card.attachments;
    case CommentsRole: return card.comments;
    case PeopleRole: return card.people;
    case DescriptionRole: return card.description;
    default: return QVariant();
    }
}

QHash<int, QByteArray> CardsModel::roleNames() const
{
    QHash<int, QByteArray> roles;
    roles[CardIdRole] = "cardId";
    roles[TitleRole] = "title";
    roles[LabelsRole] = "labels";
    roles[DueRole] = "due";
    roles[HasDueRole] = "hasDue";
    roles[DoneRole] = "done";
    roles[AttachmentsRole] = "attachments";
    roles[CommentsRole] = "comments";
    roles[PeopleRole] = "people";
    roles[DescriptionRole] = "description";
    return roles;
}

void CardsModel::setCards(const QVector<Card> &cards)
{
    const int before = m_cards.size();
    beginResetModel();
    m_cards = cards;
    endResetModel();
    if (before != m_cards.size())
        emit countChanged();
}

// ---- BoardModel ----

BoardModel::BoardModel(QObject *parent)
    : QAbstractListModel(parent)
{
    SyncEngine *sync = SyncEngine::instance();
    if (!sync)
        return;
    connect(sync, &SyncEngine::boardChanged, this, [this](int id) {
        if (id == m_boardId)
            reload();
    });
    connect(sync, &SyncEngine::storeReset, this, &BoardModel::reload);
    connect(sync, &SyncEngine::boardSyncChanged, this, [this](int id) {
        if (id == m_boardId)
            emit loadingChanged();
    });
    connect(sync, &SyncEngine::errorChanged, this, &BoardModel::errorChanged);
}

int BoardModel::rowCount(const QModelIndex &parent) const
{
    return parent.isValid() ? 0 : m_stacks.size();
}

QVariant BoardModel::data(const QModelIndex &index, int role) const
{
    if (!index.isValid() || index.row() >= m_stacks.size())
        return QVariant();
    const Stack &stack = m_stacks.at(index.row());
    switch (role) {
    case StackIdRole: return stack.id;
    case TitleRole: return stack.title;
    case CardsRole: return QVariant::fromValue<QObject *>(stack.cards);
    case CardCountRole: return stack.cards->rowCount();
    default: return QVariant();
    }
}

QHash<int, QByteArray> BoardModel::roleNames() const
{
    QHash<int, QByteArray> roles;
    roles[StackIdRole] = "stackId";
    roles[TitleRole] = "title";
    roles[CardsRole] = "cards";
    roles[CardCountRole] = "cardCount";
    return roles;
}

int BoardModel::cardCount() const
{
    int count = 0;
    for (const Stack &stack : m_stacks)
        count += stack.cards->rowCount();
    return count;
}

bool BoardModel::loading() const
{
    SyncEngine *sync = SyncEngine::instance();
    return sync && sync->isSyncingBoard(m_boardId);
}

bool BoardModel::loaded() const
{
    return !m_stacks.isEmpty() || !Store::instance().board(m_boardId).stacksEtag.isEmpty();
}

BoardModel::Error BoardModel::error() const
{
    SyncEngine *sync = SyncEngine::instance();
    return sync ? Error(int(sync->error())) : NoError;
}

QString BoardModel::errorDetail() const
{
    SyncEngine *sync = SyncEngine::instance();
    return sync ? sync->errorDetail() : QString();
}

void BoardModel::setBoardId(int id)
{
    if (m_boardId == id)
        return;
    m_boardId = id;
    emit boardIdChanged();
    reload();   // at once from the database
    refresh();  // then ask the server what has changed
}

void BoardModel::refresh()
{
    if (SyncEngine::instance() && m_boardId > 0)
        SyncEngine::instance()->syncBoard(m_boardId);
}

// Lists that are already shown keep their models, so the views keep their
// places when the board is updated.
void BoardModel::reload()
{
    const QVector<Store::Stack> stacks = m_boardId > 0 ? Store::instance().stacks(m_boardId)
                                                       : QVector<Store::Stack>();
    bool sameLists = stacks.size() == m_stacks.size();
    for (int i = 0; sameLists && i < stacks.size(); ++i)
        sameLists = stacks.at(i).id == m_stacks.at(i).id;

    if (sameLists) {
        for (int i = 0; i < stacks.size(); ++i) {
            m_stacks[i].title = stacks.at(i).title;
            m_stacks[i].cards->setCards(stacks.at(i).cards);
        }
        if (!m_stacks.isEmpty())
            emit dataChanged(index(0), index(m_stacks.size() - 1),
                             QVector<int>() << TitleRole << CardCountRole);
    } else {
        QVector<Stack> result;
        for (const Store::Stack &stored : stacks) {
            Stack stack;
            stack.id = stored.id;
            stack.title = stored.title;
            stack.cards = new CardsModel(this);
            // Handed to QML through the model: it must not delete it
            QQmlEngine::setObjectOwnership(stack.cards, QQmlEngine::CppOwnership);
            stack.cards->setCards(stored.cards);
            result.append(stack);
        }
        const int before = m_stacks.size();
        const QVector<Stack> old = m_stacks;
        beginResetModel();
        m_stacks = result;
        endResetModel();
        for (const Stack &stack : old)
            stack.cards->deleteLater();
        if (before != m_stacks.size())
            emit countChanged();
    }
    emit cardCountChanged();
    emit loadingChanged();
}
