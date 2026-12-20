// Copyright (c) 2026 Frank Paul Silye
// SPDX-License-Identifier: GPL-3.0-or-later

#ifndef FJORDBOARD_BOARDSMODEL_H
#define FJORDBOARD_BOARDSMODEL_H

#include <QAbstractListModel>
#include <QJsonObject>
#include <QVariantList>
#include <QVector>

class Account;

// The user's boards (mockup A): colour, title, number of cards, who the
// board is shared with, archived boards last. The list is kept in a cache
// file, so it shows at once when the app starts and is then updated from
// the server.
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

    explicit BoardsModel(Account *account, QObject *parent = nullptr);

    int rowCount(const QModelIndex &parent = QModelIndex()) const override;
    QVariant data(const QModelIndex &index, int role) const override;
    QHash<int, QByteArray> roleNames() const override;

    bool loading() const { return m_pending > 0; }
    bool loaded() const { return m_loaded; }
    Error error() const { return m_error; }
    QString errorDetail() const { return m_errorDetail; }

    Q_INVOKABLE void refresh();

signals:
    void loadingChanged();
    void errorChanged();
    void countChanged();

private:
    struct Board {
        int id = 0;
        QString title;
        QString color;
        bool archived = false;
        int cardCount = -1;
        int shareCount = 0;
        QString shareName;
        QVariantList people;
    };

    void accountStateChanged();
    void setBoards(const QVector<Board> &boards);
    void parseBoards(const QByteArray &json);
    void countCards(int boardId);
    void setError(Error error, const QString &detail);
    void done();
    void clear();
    QString cachePath() const;
    void loadCache();
    void saveCache() const;

    Account *m_account;
    QVector<Board> m_boards;
    int m_pending = 0;
    int m_generation = 0;
    bool m_loaded = false;
    bool m_wasLoggedIn = false;
    Error m_error = NoError;
    QString m_errorDetail;
};

#endif
