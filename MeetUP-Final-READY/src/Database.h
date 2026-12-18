#pragma once

#include "Entities.h"
#include "ValidationLogic.h"

#include <QObject>
#include <QVariant>

#include <functional>
#include <optional>

struct sqlite3;
struct sqlite3_stmt;

class Database : public QObject
{
    Q_OBJECT
public:
    explicit Database(QObject *parent = nullptr);
    ~Database() override;

    static QString defaultFilePath();
    static bool localDatabaseExists();

    bool open(const QString &passphrase);
    void close();
    bool isOpen() const { return m_db != nullptr; }
    QString filePath() const { return m_filePath; }
    QString lastError() const { return m_lastError; }

    QList<Event> events() const;
    std::optional<Event> event(const QString &eventId) const;
    bool saveEvent(Event *event);
    bool deleteEvent(const QString &eventId);

    QList<Guest> guests(const QString &eventId);
    std::optional<Guest> guest(const QString &guestId) const;
    bool saveGuest(Guest *guest);
    bool setEventCode(const QString &eventId, const QString &code);
    bool deleteGuest(const QString &guestId);
    bool updateGuestStats(const QString &guestId, int status, int entries, int exits);
    EventCounts counts(const QString &eventId);

    QString guestQr(const QString &guestId) const;
    ScanDecision validateQr(const QString &payload, const QString &eventId,
                            ValidationLogic::Direction direction, Guest *guest = nullptr);

    QByteArray encryptedBytes();
    QString localHash();
    bool replaceWithDownloaded(const QString &downloadedPath);

signals:
    void replaced();
    void eventCodeChanged();

private:
    using Bindings = QList<QVariant>;
    using RowReader = std::function<void(sqlite3_stmt *)>;

    bool execute(const QString &sql, const Bindings &bindings = {}) const;
    bool query(const QString &sql, const Bindings &bindings, const RowReader &reader) const;
    bool createSchema();
    bool migrateTemplates();
    QByteArray signingSecret() const;
    bool validateDownload(const QString &path);
    bool openWithRawKey(const QString &path, const QByteArray &key, bool create, sqlite3 **handle,
                        const QByteArray *newSalt = nullptr);
    void setError(const QString &message) const;

    sqlite3 *m_db = nullptr;
    QString m_filePath;
    QString m_passphrase;
    QByteArray m_key;
    mutable QString m_lastError;
};

