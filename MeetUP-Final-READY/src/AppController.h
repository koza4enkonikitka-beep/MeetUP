#pragma once

#include "Database.h"
#include "SheetsSync.h"
#include "Models.h"
#include "QrScanner.h"

#include <QElapsedTimer>
#include <QImage>
#include <QObject>
#include <QVariantMap>

class AppController : public QObject
{
    Q_OBJECT
    Q_PROPERTY(bool unlocked READ unlocked NOTIFY unlockedChanged)
    Q_PROPERTY(bool hasLocalDatabase READ hasLocalDatabase NOTIFY hasLocalDatabaseChanged)
    Q_PROPERTY(QString currentEventId READ currentEventId NOTIFY currentEventIdChanged)
    Q_PROPERTY(int enteredCount READ enteredCount NOTIFY countsChanged)
    Q_PROPERTY(int exitedCount READ exitedCount NOTIFY countsChanged)
    Q_PROPERTY(int insideCount READ insideCount NOTIFY countsChanged)
    Q_PROPERTY(bool cameraPermissionGranted READ cameraPermissionGranted NOTIFY cameraPermissionChanged)
    Q_PROPERTY(EventModel *eventModel READ eventModel CONSTANT)
    Q_PROPERTY(QVariantList eventOptions READ eventOptions NOTIFY eventOptionsChanged)
    Q_PROPERTY(GuestModel *guestModel READ guestModel CONSTANT)
    Q_PROPERTY(SheetsSync *sheets READ sheets CONSTANT)
    Q_PROPERTY(bool validatorMode READ validatorMode NOTIFY validatorModeChanged)
    Q_PROPERTY(QVariantMap publicEvent READ publicEvent NOTIFY publicEventChanged)
    Q_PROPERTY(QrScanner *scanner READ scanner CONSTANT)
    Q_PROPERTY(QStringList customTemplates READ customTemplates NOTIFY customTemplatesChanged)
    Q_PROPERTY(QVariant stackView READ stackView WRITE setStackView NOTIFY stackViewChanged)
public:
    explicit AppController(QObject *parent = nullptr);

    bool unlocked() const { return m_database.isOpen(); }
    bool hasLocalDatabase() const { return Database::localDatabaseExists(); }
    QString currentEventId() const { return m_currentEventId; }
    int enteredCount() const { return m_counts.entered; }
    int exitedCount() const { return m_counts.exited; }
    int insideCount() const { return m_counts.inside; }
    bool cameraPermissionGranted() const;
    EventModel *eventModel() { return &m_eventModel; }
    QVariantList eventOptions() const;
    GuestModel *guestModel() { return &m_guestModel; }
    SheetsSync *sheets() { return &m_sheets; }
    bool validatorMode() const { return m_validatorMode; }
    QVariantMap publicEvent() const { return m_publicEvent; }
    QrScanner *scanner() { return &m_scanner; }
    QVariant stackView() const { return QVariant::fromValue(m_stackView); }
    void setStackView(const QVariant &stackView) {
        m_stackView = stackView.value<QObject *>();
        emit stackViewChanged();
    }

    Q_INVOKABLE bool unlock(const QString &passphrase, bool remember = false);
    Q_INVOKABLE bool tryAutoUnlock();
    Q_INVOKABLE void lock();
    Q_INVOKABLE bool resetDatabase();
    Q_INVOKABLE QString generatePassphrase();
    Q_INVOKABLE QString importTicketTemplate(const QString &sourcePath, int layout = 0);
    Q_INVOKABLE bool exportTicketImage(const QString &fileUrl, const QImage &image);
    Q_INVOKABLE void enterValidatorMode(const QVariantMap &publicEventData);
    Q_INVOKABLE void exitValidatorMode();
    Q_INVOKABLE QString customTemplatePath(const QString &name) const;
    Q_INVOKABLE int customTemplateLayout(const QString &name) const;
    QStringList customTemplates() const;
    Q_INVOKABLE QString lastError() const;
    Q_INVOKABLE void selectEvent(const QString &eventId);
    Q_INVOKABLE QVariantMap eventById(const QString &eventId) const;
    Q_INVOKABLE QVariantMap guestById(const QString &guestId) const;
    Q_INVOKABLE bool saveEvent(const QString &id, const QString &name, const QString &venue,
                               const QString &startIso, int ticketTemplate);
    Q_INVOKABLE bool deleteEvent(const QString &eventId);
    Q_INVOKABLE bool saveGuest(const QString &id, const QString &eventId,
                               const QString &fullName, const QString &comment);
    Q_INVOKABLE bool deleteGuest(const QString &guestId);
    Q_INVOKABLE QString guestQr(const QString &guestId);
    Q_INVOKABLE QString toIsoDateTime(const QString &date, const QString &time);
    Q_INVOKABLE QVariantMap validatePayload(const QString &payload, bool exitMode);
    Q_INVOKABLE QString ticketPath(const QString &guestId);
    Q_INVOKABLE bool shareTicket(const QString &path);
    Q_INVOKABLE void requestCameraPermission();
    Q_INVOKABLE void playValidationSound(bool approved);
    Q_INVOKABLE void refresh();

signals:
    void unlockedChanged();
    void hasLocalDatabaseChanged();
    void currentEventIdChanged();
    void countsChanged();
    void cameraPermissionChanged();
    void notification(const QString &message);
    void customTemplatesChanged();
    void stackViewChanged();
    void eventOptionsChanged();
    void validatorModeChanged();
    void publicEventChanged();

private:
    void refreshCounts();
    void refreshModels();
    QVariantMap eventMap(const Event &event) const;
    QVariantMap guestMap(const Guest &guest) const;

    Database m_database;
    EventModel m_eventModel;
    GuestModel m_guestModel;
    SheetsSync m_sheets;
    bool m_validatorMode = false;
    QVariantMap m_publicEvent;
    QrScanner m_scanner;
    QString m_currentEventId;
    EventCounts m_counts;
    QString m_lastPayload;
    QElapsedTimer m_scanDebounce;
    QObject *m_stackView = nullptr;
};

