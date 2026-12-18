#include "Models.h"

EventModel::EventModel(Database *database, QObject *parent)
    : QAbstractListModel(parent), m_database(database)
{
}

int EventModel::rowCount(const QModelIndex &parent) const
{
    return parent.isValid() ? 0 : m_events.size();
}

QVariant EventModel::data(const QModelIndex &index, int role) const
{
    if (!index.isValid() || index.row() >= m_events.size())
        return {};
    const Event &event = m_events.at(index.row());
    const QDateTime local = event.startAt.toLocalTime();
    switch (role) {
    case IdRole: return event.id;
    case CodeRole: return event.code;
    case NameRole: return event.name;
    case VenueRole: return event.venue;
    case StartAtRole: return local.toString(QStringLiteral("dd.MM.yyyy  HH:mm"));
    case DateRole: return local.toString(QStringLiteral("dd.MM.yyyy"));
    case TimeRole: return local.toString(QStringLiteral("HH:mm"));
    case TicketTemplateRole: return event.ticketTemplate;
    case GuestCountRole: return event.guestCount;
    case InsideCountRole: return event.insideCount;
    default: return {};
    }
}

QHash<int, QByteArray> EventModel::roleNames() const
{
    return {{IdRole,"eventId"},{CodeRole,"code"},{NameRole,"name"},{VenueRole,"venue"},
            {StartAtRole,"startAt"},{DateRole,"date"},{TimeRole,"time"},
            {TicketTemplateRole,"ticketTemplate"},{GuestCountRole,"guestCount"},
            {InsideCountRole,"insideCount"}};
}

void EventModel::reload()
{
    beginResetModel();
    m_events = m_database->events();
    endResetModel();
}

GuestModel::GuestModel(Database *database, QObject *parent)
    : QAbstractListModel(parent), m_database(database)
{
}

int GuestModel::rowCount(const QModelIndex &parent) const
{
    return parent.isValid() ? 0 : m_guests.size();
}

QVariant GuestModel::data(const QModelIndex &index, int role) const
{
    if (!index.isValid() || index.row() >= m_guests.size())
        return {};
    const Guest &guest = m_guests.at(index.row());
    switch (role) {
    case IdRole: return guest.id;
    case EventIdRole: return guest.eventId;
    case FullNameRole: return guest.fullName;
    case CommentRole: return guest.comment;
    case StatusRole: return guest.status;
    case StatusTextRole: return guest.status == 1 ? QStringLiteral("Внутри") : QStringLiteral("Снаружи");
    case EntriesRole: return guest.entries;
    case ExitsRole: return guest.exits;
    case QrRole: return m_database->guestQr(guest.id);
    default: return {};
    }
}

QHash<int, QByteArray> GuestModel::roleNames() const
{
    return {{IdRole,"guestId"},{EventIdRole,"eventId"},{FullNameRole,"fullName"},
            {CommentRole,"comment"},{StatusRole,"status"},{StatusTextRole,"statusText"},
            {EntriesRole,"entries"},{ExitsRole,"exits"},{QrRole,"qr"}};
}

void GuestModel::setEventId(const QString &eventId)
{
    m_eventId = eventId;
    reload();
}

void GuestModel::reload()
{
    beginResetModel();
    m_guests = m_eventId.isEmpty() ? QList<Guest>() : m_database->guests(m_eventId);
    endResetModel();
}

