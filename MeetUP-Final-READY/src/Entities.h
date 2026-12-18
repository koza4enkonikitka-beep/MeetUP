#pragma once

#include <QDateTime>
#include <QString>

struct Event {
    QString id;
    QString code;
    QString name;
    QString venue;
    QDateTime startAt;
    int ticketTemplate = 0;
    int guestCount = 0;
    int insideCount = 0;
};

struct Guest {
    QString id;
    QString eventId;
    QString fullName;
    QString comment;
    int status = 0; // 0 = outside, 1 = inside
    int entries = 0;
    int exits = 0;
};

struct EventCounts {
    int entered = 0;
    int exited = 0;
    int inside = 0;
};

enum class ScanKind {
    Allowed,
    WrongDirection,
    Invalid
};

struct ScanDecision {
    ScanKind kind = ScanKind::Invalid;
    int newStatus = 0;
    int entryDelta = 0;
    int exitDelta = 0;
    QString title;
    QString message;
};

