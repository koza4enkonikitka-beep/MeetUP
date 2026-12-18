#pragma once

#include "Database.h"

#include <QAbstractListModel>

class EventModel : public QAbstractListModel
{
    Q_OBJECT
public:
    enum Role {
        IdRole = Qt::UserRole + 1, CodeRole, NameRole, VenueRole, StartAtRole,
        DateRole, TimeRole, TicketTemplateRole, GuestCountRole, InsideCountRole
    };
    explicit EventModel(Database *database, QObject *parent = nullptr);
    int rowCount(const QModelIndex &parent = {}) const override;
    QVariant data(const QModelIndex &index, int role) const override;
    QHash<int, QByteArray> roleNames() const override;
    void reload();

private:
    Database *m_database;
    QList<Event> m_events;
};

class GuestModel : public QAbstractListModel
{
    Q_OBJECT
public:
    enum Role {
        IdRole = Qt::UserRole + 1, EventIdRole, FullNameRole, CommentRole,
        StatusRole, StatusTextRole, EntriesRole, ExitsRole, QrRole
    };
    explicit GuestModel(Database *database, QObject *parent = nullptr);
    int rowCount(const QModelIndex &parent = {}) const override;
    QVariant data(const QModelIndex &index, int role) const override;
    QHash<int, QByteArray> roleNames() const override;
    void setEventId(const QString &eventId);
    void reload();

private:
    Database *m_database;
    QString m_eventId;
    QList<Guest> m_guests;
};

