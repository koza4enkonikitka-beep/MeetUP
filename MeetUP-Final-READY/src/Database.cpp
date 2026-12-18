#include "Database.h"

#include "Crypto.h"

#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QSaveFile>
#include <QStandardPaths>
#include <QUuid>

#include <sqlite3.h>

namespace {

QString newId()
{
    return QUuid::createUuid().toString(QUuid::WithoutBraces);
}

QString nowUtc()
{
    return QDateTime::currentDateTimeUtc().toString(Qt::ISODateWithMs);
}

QString textColumn(sqlite3_stmt *statement, int column)
{
    const auto *text = sqlite3_column_text(statement, column);
    return text ? QString::fromUtf8(reinterpret_cast<const char *>(text)) : QString();
}

QDateTime dateColumn(sqlite3_stmt *statement, int column)
{
    return QDateTime::fromString(textColumn(statement, column), Qt::ISODateWithMs);
}

Event readEvent(sqlite3_stmt *statement)
{
    Event event;
    event.id = textColumn(statement, 0);
    event.code = textColumn(statement, 1);
    event.name = textColumn(statement, 2);
    event.venue = textColumn(statement, 3);
    event.startAt = dateColumn(statement, 4);
    event.ticketTemplate = sqlite3_column_int(statement, 5);
    event.guestCount = sqlite3_column_int(statement, 6);
    event.insideCount = sqlite3_column_int(statement, 7);
    return event;
}

Guest readGuest(sqlite3_stmt *statement)
{
    Guest guest;
    guest.id = textColumn(statement, 0);
    guest.eventId = textColumn(statement, 1);
    guest.fullName = textColumn(statement, 2);
    guest.comment = textColumn(statement, 3);
    guest.status = sqlite3_column_int(statement, 4);
    guest.entries = sqlite3_column_int(statement, 5);
    guest.exits = sqlite3_column_int(statement, 6);
    return guest;
}

} // namespace

Database::Database(QObject *parent)
    : QObject(parent), m_filePath(defaultFilePath())
{
}

Database::~Database()
{
    close();
}

QString Database::defaultFilePath()
{
    return QStandardPaths::writableLocation(QStandardPaths::AppDataLocation)
        + QStringLiteral("/meetup.sqlite");
}

bool Database::localDatabaseExists()
{
    return QFileInfo::exists(defaultFilePath()) && QFileInfo(defaultFilePath()).size() >= 16;
}

void Database::setError(const QString &message) const
{
    m_lastError = message;
}

bool Database::openWithRawKey(const QString &path, const QByteArray &key,
                              bool create, sqlite3 **handle, const QByteArray *newSalt)
{
    sqlite3 *database = nullptr;
    const int flags = SQLITE_OPEN_READWRITE | (create ? SQLITE_OPEN_CREATE : 0);
    if (sqlite3_open_v2(path.toUtf8().constData(), &database, flags, nullptr) != SQLITE_OK) {
        setError(database ? QString::fromUtf8(sqlite3_errmsg(database))
                          : QStringLiteral("Не удалось открыть SQLite."));
        if (database)
            sqlite3_close(database);
        return false;
    }

    sqlite3_busy_timeout(database, 5000);
    const QString keySql = QStringLiteral("PRAGMA key = \"x'%1'\";")
        .arg(QString::fromLatin1(key.toHex()));
    char *sqlError = nullptr;
    const bool keyed = sqlite3_exec(database, keySql.toUtf8().constData(), nullptr, nullptr, &sqlError) == SQLITE_OK;
    if (!keyed) {
        setError(sqlError ? QString::fromUtf8(sqlError) : QStringLiteral("SQLCipher rejected the key"));
        sqlite3_free(sqlError);
        sqlite3_close(database);
        return false;
    }
    if (newSalt) {
        const QString saltSql = QStringLiteral("PRAGMA cipher_salt = \"x'%1'\";")
            .arg(QString::fromLatin1(newSalt->toHex()));
        if (sqlite3_exec(database, saltSql.toUtf8().constData(), nullptr, nullptr, &sqlError) != SQLITE_OK) {
            setError(sqlError ? QString::fromUtf8(sqlError) : QStringLiteral("SQLCipher rejected the salt"));
            sqlite3_free(sqlError);
            sqlite3_close(database);
            return false;
        }
    }

    sqlite3_stmt *test = nullptr;
    const bool valid = sqlite3_prepare_v2(database, "SELECT count(*) FROM sqlite_master;", -1, &test, nullptr) == SQLITE_OK
        && sqlite3_step(test) == SQLITE_ROW;
    if (test)
        sqlite3_finalize(test);
    if (!valid) {
        setError(QStringLiteral("Неверная парольная фраза или повреждённая база."));
        sqlite3_close(database);
        return false;
    }

    *handle = database;
    return true;
}

bool Database::open(const QString &passphrase)
{
    close();
    m_lastError.clear();
    const QFileInfo databaseInfo(m_filePath);
    const bool newDatabase = !databaseInfo.exists() || databaseInfo.size() == 0;
    const bool saltOnlyDatabase = databaseInfo.exists() && databaseInfo.size() == 16;
    QByteArray salt;
    QString error;
    if (!Crypto::saltForDatabase(m_filePath, &salt, &error)) {
        setError(error);
        return false;
    }
    if (saltOnlyDatabase && !QFile::resize(m_filePath, 0)) {
        setError(QStringLiteral("Не удалось заменить незавершённый файл базы."));
        return false;
    }
    QByteArray key;
    if (!Crypto::deriveDatabaseKey(passphrase, salt, &key, &error)) {
        setError(error);
        return false;
    }
    if (!openWithRawKey(m_filePath, key, true, &m_db,
                        (newDatabase || saltOnlyDatabase) ? &salt : nullptr)) {
        key.fill('\0');
        return false;
    }

    m_passphrase = passphrase;
    m_key = key;
    key.fill('\0');
    if (!execute(QStringLiteral("PRAGMA foreign_keys = ON;"))
        || !execute(QStringLiteral("PRAGMA journal_mode = DELETE;"))
        || !execute(QStringLiteral("PRAGMA synchronous = NORMAL;"))
        || !createSchema()
        || !migrateTemplates()) {
        close();
        return false;
    }
    if (signingSecret().isEmpty()) {
        close();
        return false;
    }
    return m_lastError.isEmpty();
}

void Database::close()
{
    if (m_db) {
        sqlite3_close_v2(m_db);
        m_db = nullptr;
    }
    m_key.fill('\0');
    m_passphrase.clear();
}

bool Database::execute(const QString &sql, const Bindings &bindings) const
{
    if (!m_db) {
        setError(QStringLiteral("База не открыта."));
        return false;
    }
    sqlite3_stmt *statement = nullptr;
    if (sqlite3_prepare_v2(m_db, sql.toUtf8().constData(), -1, &statement, nullptr) != SQLITE_OK) {
        setError(QString::fromUtf8(sqlite3_errmsg(m_db)));
        return false;
    }
    for (int i = 0; i < bindings.size(); ++i) {
        const QVariant &value = bindings.at(i);
        int status = SQLITE_OK;
        if (value.isNull()) {
            status = sqlite3_bind_null(statement, i + 1);
        } else if (value.typeId() == QMetaType::Int || value.typeId() == QMetaType::LongLong) {
            status = sqlite3_bind_int64(statement, i + 1, value.toLongLong());
        } else {
            const QByteArray text = value.toString().toUtf8();
            status = sqlite3_bind_text(statement, i + 1, text.constData(), text.size(), SQLITE_TRANSIENT);
        }
        if (status != SQLITE_OK) {
            setError(QString::fromUtf8(sqlite3_errmsg(m_db)));
            sqlite3_finalize(statement);
            return false;
        }
    }
    const int result = sqlite3_step(statement);
    if (result != SQLITE_DONE && result != SQLITE_ROW) {
        setError(QString::fromUtf8(sqlite3_errmsg(m_db)));
        sqlite3_finalize(statement);
        return false;
    }
    sqlite3_finalize(statement);
    return true;
}

bool Database::query(const QString &sql, const Bindings &bindings, const RowReader &reader) const
{
    if (!m_db) {
        setError(QStringLiteral("База не открыта."));
        return false;
    }
    sqlite3_stmt *statement = nullptr;
    if (sqlite3_prepare_v2(m_db, sql.toUtf8().constData(), -1, &statement, nullptr) != SQLITE_OK) {
        setError(QString::fromUtf8(sqlite3_errmsg(m_db)));
        return false;
    }
    for (int i = 0; i < bindings.size(); ++i) {
        const QVariant &value = bindings.at(i);
        if (value.typeId() == QMetaType::Int || value.typeId() == QMetaType::LongLong)
            sqlite3_bind_int64(statement, i + 1, value.toLongLong());
        else {
            const QByteArray text = value.toString().toUtf8();
            sqlite3_bind_text(statement, i + 1, text.constData(), text.size(), SQLITE_TRANSIENT);
        }
    }
    int result = SQLITE_OK;
    while ((result = sqlite3_step(statement)) == SQLITE_ROW)
        reader(statement);
    if (result != SQLITE_DONE)
        setError(QString::fromUtf8(sqlite3_errmsg(m_db)));
    sqlite3_finalize(statement);
    return result == SQLITE_DONE;
}

bool Database::createSchema()
{
    static const char schema[] = R"SQL(
        BEGIN IMMEDIATE;
        CREATE TABLE IF NOT EXISTS events (
            id TEXT PRIMARY KEY,
            code TEXT UNIQUE NOT NULL,
            name TEXT NOT NULL,
            venue TEXT NOT NULL,
            start_at TEXT NOT NULL,
            ticket_template INTEGER NOT NULL DEFAULT 0,
            created_at TEXT NOT NULL,
            updated_at TEXT NOT NULL
        );
        CREATE TABLE IF NOT EXISTS guests (
            id TEXT PRIMARY KEY,
            event_id TEXT NOT NULL REFERENCES events(id) ON DELETE CASCADE,
            full_name TEXT NOT NULL,
            comment TEXT NOT NULL DEFAULT '',
            status INTEGER NOT NULL DEFAULT 0 CHECK(status IN (0, 1)),
            entries INTEGER NOT NULL DEFAULT 0,
            exits INTEGER NOT NULL DEFAULT 0,
            created_at TEXT NOT NULL,
            updated_at TEXT NOT NULL
        );
        CREATE INDEX IF NOT EXISTS guests_event_idx ON guests(event_id);
        CREATE TABLE IF NOT EXISTS meta (
            key TEXT PRIMARY KEY,
            value TEXT NOT NULL
        );
        COMMIT;
    )SQL";
    char *message = nullptr;
    if (sqlite3_exec(m_db, schema, nullptr, nullptr, &message) != SQLITE_OK) {
        setError(message ? QString::fromUtf8(message) : QString::fromUtf8(sqlite3_errmsg(m_db)));
        sqlite3_free(message);
        return false;
    }
    return true;
}

bool Database::migrateTemplates()
{
    int version = 0;
    if (!query(QStringLiteral("SELECT value FROM meta WHERE key='ticket_template_version';"), {},
               [&version](sqlite3_stmt *statement) { version = sqlite3_column_int(statement, 0); }))
        return false;
    if (version >= 2)
        return true;

    static const char migration[] = R"SQL(
        BEGIN IMMEDIATE;
        UPDATE events
        SET ticket_template = CASE
            WHEN ticket_template <= 1 THEN 0
            WHEN ticket_template = 2 THEN 1
            ELSE ticket_template - 1
        END
        WHERE ticket_template >= 0;
        INSERT OR REPLACE INTO meta(key, value) VALUES('ticket_template_version', '2');
        COMMIT;
    )SQL";
    char *message = nullptr;
    if (sqlite3_exec(m_db, migration, nullptr, nullptr, &message) != SQLITE_OK) {
        setError(message ? QString::fromUtf8(message) : QString::fromUtf8(sqlite3_errmsg(m_db)));
        sqlite3_free(message);
        return false;
    }
    return true;
}

QList<Event> Database::events() const
{
    QList<Event> result;
    query(QStringLiteral(R"SQL(
        SELECT e.id, e.code, e.name, e.venue, e.start_at, e.ticket_template,
               (SELECT count(*) FROM guests g WHERE g.event_id = e.id),
               (SELECT count(*) FROM guests g WHERE g.event_id = e.id AND g.status = 1)
        FROM events e ORDER BY e.start_at DESC, e.created_at DESC;
    )SQL"), {}, [&result](sqlite3_stmt *statement) { result.append(readEvent(statement)); });
    return result;
}

std::optional<Event> Database::event(const QString &eventId) const
{
    std::optional<Event> result;
    query(QStringLiteral(R"SQL(
        SELECT e.id, e.code, e.name, e.venue, e.start_at, e.ticket_template,
               (SELECT count(*) FROM guests g WHERE g.event_id = e.id),
               (SELECT count(*) FROM guests g WHERE g.event_id = e.id AND g.status = 1)
        FROM events e WHERE e.id = ?;
    )SQL"), {eventId}, [&result](sqlite3_stmt *statement) { result = readEvent(statement); });
    return result;
}

bool Database::saveEvent(Event *event)
{
    if (!event)
        return false;
    event->name = event->name.trimmed();
    event->venue = event->venue.trimmed();
    if (event->name.isEmpty() || event->venue.isEmpty() || !event->startAt.isValid()) {
        setError(QStringLiteral("Заполните название, место, дату и время."));
        return false;
    }
    const bool creating = event->id.isEmpty();
    if (creating) {
        event->id = newId();
        for (int attempt = 0; attempt < 100; ++attempt) {
            event->code = Crypto::randomCode(8);
            bool exists = false;
            query(QStringLiteral("SELECT 1 FROM events WHERE code=? LIMIT 1;"), {event->code},
                  [&exists](sqlite3_stmt *) { exists = true; });
            if (!exists)
                break;
            if (attempt == 99) {
                setError(QStringLiteral("Не удалось создать уникальный код мероприятия."));
                return false;
            }
        }
    }
    event->ticketTemplate = qBound(-1, event->ticketTemplate, 999);
    const QString timestamp = nowUtc();
    const bool ok = creating
        ? execute(QStringLiteral("INSERT INTO events(id, code, name, venue, start_at, ticket_template, created_at, updated_at) VALUES(?,?,?,?,?,?,?,?);"),
                  {event->id, event->code, event->name, event->venue,
                   event->startAt.toUTC().toString(Qt::ISODateWithMs), event->ticketTemplate, timestamp, timestamp})
        : execute(QStringLiteral("UPDATE events SET name=?, venue=?, start_at=?, ticket_template=?, updated_at=? WHERE id=?;"),
                  {event->name, event->venue, event->startAt.toUTC().toString(Qt::ISODateWithMs),
                   event->ticketTemplate, timestamp, event->id});
    return ok;
}

bool Database::deleteEvent(const QString &eventId)
{
    return execute(QStringLiteral("DELETE FROM events WHERE id=?;"), {eventId});
}

QList<Guest> Database::guests(const QString &eventId)
{
    QList<Guest> result;
    query(QStringLiteral("SELECT id,event_id,full_name,comment,status,entries,exits FROM guests WHERE event_id=? ORDER BY full_name COLLATE NOCASE;"),
          {eventId}, [&result](sqlite3_stmt *statement) { result.append(readGuest(statement)); });
    return result;
}

std::optional<Guest> Database::guest(const QString &guestId) const
{
    std::optional<Guest> result;
    query(QStringLiteral("SELECT id,event_id,full_name,comment,status,entries,exits FROM guests WHERE id=?;"),
          {guestId}, [&result](sqlite3_stmt *statement) { result = readGuest(statement); });
    return result;
}

bool Database::saveGuest(Guest *guest)
{
    if (!guest)
        return false;
    guest->fullName = guest->fullName.simplified();
    guest->comment = guest->comment.trimmed();
    if (guest->fullName.isEmpty() || guest->eventId.isEmpty()) {
        setError(QStringLiteral("Введите ФИО гостя."));
        return false;
    }

    // Проверка дублей в C++ (SQLite NOCASE не учитывает регистр кириллицы).
    const QString targetName = guest->fullName.toCaseFolded();
    const QString targetComment = guest->comment.simplified().toCaseFolded();
    const QList<Guest> existingGuests = guests(guest->eventId);
    for (const Guest &existing : existingGuests) {
        if (!guest->id.isEmpty() && existing.id == guest->id)
            continue;
        if (existing.fullName.simplified().toCaseFolded() != targetName)
            continue;
        const QString existingComment = existing.comment.simplified().toCaseFolded();
        if (targetComment.isEmpty()) {
            setError(QStringLiteral("Гость с таким ФИО уже есть. Если это тёзка, укажите комментарий (например, телефон или компанию), чтобы их различать."));
            return false;
        }
        if (existingComment == targetComment) {
            setError(QStringLiteral("Гость с таким ФИО и комментарием уже есть в этом мероприятии."));
            return false;
        }
    }

    const bool creating = guest->id.isEmpty();
    if (creating)
        guest->id = newId();
    const QString timestamp = nowUtc();
    return creating
        ? execute(QStringLiteral("INSERT INTO guests(id,event_id,full_name,comment,status,entries,exits,created_at,updated_at) VALUES(?,?,?,?,0,0,0,?,?);"),
                  {guest->id, guest->eventId, guest->fullName, guest->comment, timestamp, timestamp})
        : execute(QStringLiteral("UPDATE guests SET full_name=?, comment=?, updated_at=? WHERE id=?;"),
                  {guest->fullName, guest->comment, timestamp, guest->id});
}

bool Database::setEventCode(const QString &eventId, const QString &code)
{
    if (eventId.isEmpty() || code.isEmpty())
        return false;
    if (!execute(QStringLiteral("UPDATE events SET code=?, updated_at=? WHERE id=?;"), {code, nowUtc(), eventId}))
        return false;
    emit eventCodeChanged();
    return true;
}

bool Database::updateGuestStats(const QString &guestId, int status, int entries, int exits)
{
    if (guestId.isEmpty())
        return false;
    return execute(QStringLiteral("UPDATE guests SET status=?, entries=?, exits=?, updated_at=? WHERE id=?;"),
                   {status == 1 ? 1 : 0, qMax(0, entries), qMax(0, exits), nowUtc(), guestId});
}

bool Database::deleteGuest(const QString &guestId)
{
    return execute(QStringLiteral("DELETE FROM guests WHERE id=?;"), {guestId});
}

EventCounts Database::counts(const QString &eventId)
{
    EventCounts result;
    query(QStringLiteral("SELECT COALESCE(SUM(entries),0),COALESCE(SUM(exits),0),COALESCE(SUM(status),0) FROM guests WHERE event_id=?;"),
          {eventId}, [&result](sqlite3_stmt *statement) {
              result.entered = sqlite3_column_int(statement, 0);
              result.exited = sqlite3_column_int(statement, 1);
              result.inside = sqlite3_column_int(statement, 2);
          });
    return result;
}

QByteArray Database::signingSecret() const
{
    QByteArray secret;
    query(QStringLiteral("SELECT value FROM meta WHERE key='qr_secret';"), {},
          [&secret](sqlite3_stmt *statement) { secret = textColumn(statement, 0).toLatin1(); });
    if (secret.isEmpty()) {
        secret = Crypto::randomBytes(32).toHex();
        execute(QStringLiteral("INSERT INTO meta(key,value) VALUES('qr_secret',?);"),
                {QString::fromLatin1(secret)});
    }
    return QByteArray::fromHex(secret);
}

QString Database::guestQr(const QString &guestId) const
{
    if (!guest(guestId))
        return {};
    return Crypto::signedGuestPayload(guestId, signingSecret());
}

ScanDecision Database::validateQr(const QString &payload, const QString &eventId,
                                  ValidationLogic::Direction direction, Guest *resultGuest)
{
    QString guestId;
    ScanDecision invalid;
    invalid.title = QStringLiteral("Недействительный QR");
    invalid.message = QStringLiteral("Код не найден или подпись не совпадает");

    if (!Crypto::verifyGuestPayload(payload, signingSecret(), &guestId))
        return invalid;
    auto found = guest(guestId);
    if (!found || found->eventId != eventId) {
        invalid.message = QStringLiteral("Гость не относится к выбранному мероприятию");
        return invalid;
    }

    ScanDecision decision = ValidationLogic::evaluate(found->status, direction);
    if (decision.kind == ScanKind::Allowed) {
        if (!execute(QStringLiteral("UPDATE guests SET status=?, entries=entries+?, exits=exits+?, updated_at=? WHERE id=?;"),
                     {decision.newStatus, decision.entryDelta, decision.exitDelta, nowUtc(), found->id})) {
            invalid.message = m_lastError;
            return invalid;
        }
        found->status = decision.newStatus;
        found->entries += decision.entryDelta;
        found->exits += decision.exitDelta;
    }
    if (resultGuest)
        *resultGuest = *found;
    return decision;
}

QByteArray Database::encryptedBytes()
{
    if (!m_db)
        return {};
    execute(QStringLiteral("PRAGMA wal_checkpoint(FULL);"));
    QFile file(m_filePath);
    if (!file.open(QIODevice::ReadOnly)) {
        setError(file.errorString());
        return {};
    }
    return file.readAll();
}

QString Database::localHash()
{
    return Crypto::sha256File(m_filePath);
}

bool Database::validateDownload(const QString &path)
{
    QByteArray salt;
    QString error;
    if (!Crypto::saltForDatabase(path, &salt, &error)) {
        setError(error);
        return false;
    }
    QByteArray key;
    if (!Crypto::deriveDatabaseKey(m_passphrase, salt, &key, &error)) {
        setError(error);
        return false;
    }
    sqlite3 *candidate = nullptr;
    const bool opened = openWithRawKey(path, key, false, &candidate);
    key.fill('\0');
    if (!opened)
        return false;
    sqlite3_stmt *statement = nullptr;
    const bool valid = sqlite3_prepare_v2(candidate,
        "SELECT count(*) FROM sqlite_master WHERE type='table' AND name IN ('events','guests','meta');",
        -1, &statement, nullptr) == SQLITE_OK
        && sqlite3_step(statement) == SQLITE_ROW
        && sqlite3_column_int(statement, 0) == 3;
    if (statement)
        sqlite3_finalize(statement);
    sqlite3_close(candidate);
    if (!valid)
        setError(QStringLiteral("Скачанный файл не содержит схему MeetUP."));
    return valid;
}

bool Database::replaceWithDownloaded(const QString &downloadedPath)
{
    if (m_passphrase.isEmpty() || !validateDownload(downloadedPath))
        return false;

    const QString backupPath = m_filePath + QStringLiteral(".backup");
    const QString passphrase = m_passphrase;
    close();
    QFile::remove(backupPath);
    if (QFile::exists(m_filePath) && !QFile::rename(m_filePath, backupPath)) {
        const QString message = QStringLiteral("Не удалось сохранить резервную копию локальной базы.");
        open(passphrase);
        setError(message);
        return false;
    }
    if (!QFile::copy(downloadedPath, m_filePath)) {
        const QString message = QStringLiteral("Не удалось установить скачанную базу.");
        QFile::remove(m_filePath);
        if (QFile::exists(backupPath))
            QFile::rename(backupPath, m_filePath);
        open(passphrase);
        setError(message);
        return false;
    }
    if (!open(passphrase)) {
        const QString message = m_lastError;
        QFile::remove(m_filePath);
        if (QFile::exists(backupPath))
            QFile::rename(backupPath, m_filePath);
        open(passphrase);
        setError(message);
        return false;
    }
    QFile::remove(backupPath);
    QFile::remove(downloadedPath);
    emit replaced();
    return true;
}

