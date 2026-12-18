#include "AppController.h"

#include "AndroidShare.h"

#include <QBuffer>
#include <QCoreApplication>
#include <QDir>
#include <QDebug>
#include <QFile>
#include <QFileInfo>
#include <QImage>
#include <QPermissions>
#include <QImageReader>
#include <QRandomGenerator>
#include <QRegularExpression>
#include <QSaveFile>
#include <QSettings>
#include <QStandardPaths>
#include <QUrl>

#ifdef Q_OS_ANDROID
#include <QJniObject>
#include <jni.h>
#endif

#ifdef Q_OS_ANDROID
static SheetsSync *g_sheetsSync = nullptr;

extern "C" JNIEXPORT void JNICALL
Java_com_meetup_app_MeetUpActivity_nativeOAuthCallback(JNIEnv *, jclass, jstring value)
{
    const QJniObject jniUrl(value);
    const QString url = jniUrl.toString();
    if (g_sheetsSync) {
        QMetaObject::invokeMethod(g_sheetsSync, [url]() {
            g_sheetsSync->handleOAuthCallback(QUrl(url));
        }, Qt::QueuedConnection);
    }
}
#endif

AppController::AppController(QObject *parent)
    : QObject(parent), m_database(this), m_eventModel(&m_database, this),
      m_guestModel(&m_database, this), m_sheets(&m_database, this), m_scanner(this)
{
#ifdef Q_OS_ANDROID
    g_sheetsSync = &m_sheets;
#endif
    m_scanDebounce.start();
    connect(&m_database, &Database::replaced, this, &AppController::refresh);
    connect(&m_database, &Database::eventCodeChanged, this, &AppController::refresh);
    connect(&m_sheets, &SheetsSync::publicEventLoaded, this, &AppController::enterValidatorMode);
    connect(&m_sheets, &SheetsSync::statsUpdated, this, &AppController::refresh);
    connect(&m_sheets, &SheetsSync::statusChanged, this, [this]() {
        if (!m_sheets.status().isEmpty())
            emit notification(m_sheets.status());
    });
}

bool AppController::unlock(const QString &passphrase, bool remember)
{
    if (!m_database.open(passphrase))
        return false;
    if (remember) {
        QSettings settings;
        settings.setValue(QStringLiteral("security/savedPassphrase"), passphrase);
    }
    refreshModels();
    emit unlockedChanged();
    emit hasLocalDatabaseChanged();
    return true;
}

bool AppController::tryAutoUnlock()
{
    if (m_database.isOpen())
        return true;
    const QString passphrase = QSettings().value(QStringLiteral("security/savedPassphrase")).toString();
    if (passphrase.isEmpty() || !Database::localDatabaseExists())
        return false;
    return unlock(passphrase, false);
}

void AppController::lock()
{
    m_database.close();
    emit unlockedChanged();
}

bool AppController::resetDatabase()
{
    m_database.close();
    QSettings settings;
    settings.remove(QStringLiteral("security/savedPassphrase"));
    m_sheets.resetBaseline();
    const bool removed = QFile::remove(m_database.filePath());
    emit unlockedChanged();
    emit hasLocalDatabaseChanged();
    return removed || !Database::localDatabaseExists();
}

QString AppController::generatePassphrase()
{
    // Читаемый код: 4 группы по 4 символа (16 символов, без похожих 0/O, 1/I/L).
    static const QString alphabet = QStringLiteral("ABCDEFGHJKMNPQRSTUVWXYZ23456789");
    QString out;
    for (int i = 0; i < 16; ++i) {
        if (i > 0 && i % 4 == 0)
            out += QLatin1Char('-');
        out += alphabet[QRandomGenerator::global()->bounded(alphabet.size())];
    }
    return out;
}

static QString templatesDir()
{
    const QString dir = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation)
        + QStringLiteral("/templates");
    QDir().mkpath(dir);
    return dir;
}

QString AppController::customTemplatePath(const QString &name) const
{
    if (name.isEmpty())
        return {};
    const QStringList exts = {QStringLiteral("png"), QStringLiteral("jpg"),
                              QStringLiteral("jpeg"), QStringLiteral("webp")};
    for (const QString &ext : exts) {
        const QString path = templatesDir() + QLatin1Char('/') + name + QLatin1Char('.') + ext;
        if (QFileInfo::exists(path))
            return QUrl::fromLocalFile(path).toString();
    }
    return {};
}

QStringList AppController::customTemplates() const
{
    const auto files = QDir(templatesDir()).entryList(
        {QStringLiteral("*.png"), QStringLiteral("*.jpg"), QStringLiteral("*.jpeg"), QStringLiteral("*.webp")},
        QDir::Files, QDir::Name);
    QStringList names;
    names.reserve(files.size());
    for (const QString &file : files)
        names << QFileInfo(file).completeBaseName();
    return names;
}

int AppController::customTemplateLayout(const QString &name) const
{
    return QSettings().value(QStringLiteral("ticketTemplates/layout/") + name, 0).toInt() == 1 ? 1 : 0;
}

QString AppController::importTicketTemplate(const QString &sourcePath, int layout)
{
    if (sourcePath.isEmpty())
        return {};
    const QUrl sourceUrl(sourcePath);
    const QString decodedNameSource = sourceUrl.isLocalFile() ? sourceUrl.toLocalFile() : sourcePath;
    const QFileInfo src(decodedNameSource);
    QString readError;
    const QByteArray data = AndroidShare::readBytes(sourcePath, &readError);

    if (data.isEmpty()) {
        emit notification(readError.isEmpty() ? QStringLiteral("Не удалось прочитать изображение.") : readError);
        return {};
    }
    QBuffer buffer;
    buffer.setData(data);
    buffer.open(QIODevice::ReadOnly);
    QImageReader reader(&buffer);
    const QString extension = reader.format().toLower();
    const QStringList allowed = {QStringLiteral("png"), QStringLiteral("jpg"),
                                 QStringLiteral("jpeg"), QStringLiteral("webp")};
    if (!allowed.contains(extension)) {
        emit notification(QStringLiteral("Поддерживаются только PNG, JPG, JPEG и WEBP."));
        return {};
    }
    QString destName = src.completeBaseName().simplified();
    destName.replace(QRegularExpression(QStringLiteral("[<>:\"/\\\\|?*]")), QStringLiteral("_"));
    if (destName.isEmpty() || destName.startsWith(QLatin1Char(':')) || destName.contains(QLatin1Char('%')))
        destName = QStringLiteral("template");
    const QString baseName = destName;
    QString destPath = templatesDir() + QLatin1Char('/') + destName + QLatin1Char('.') + extension;
    for (int i = 2; QFileInfo::exists(destPath); ++i) {
        destName = baseName + QStringLiteral("_%1").arg(i);
        destPath = templatesDir() + QLatin1Char('/') + destName + QLatin1Char('.') + extension;
    }
    QSaveFile output(destPath);
    if (!output.open(QIODevice::WriteOnly) || output.write(data) != data.size() || !output.commit()) {
        emit notification(QStringLiteral("Не удалось сохранить файл шаблона."));
        return {};
    }

    QSettings().setValue(QStringLiteral("ticketTemplates/layout/") + destName, layout == 1 ? 1 : 0);
    emit customTemplatesChanged();
    emit notification(QStringLiteral("Шаблон «%1» добавлен (%2).")
                          .arg(destName, layout == 1 ? QStringLiteral("QR справа") : QStringLiteral("QR по центру")));
    return destName;
}

QString AppController::lastError() const
{
    return m_database.lastError();
}

void AppController::selectEvent(const QString &eventId)
{
    if (m_currentEventId == eventId)
        return;
    m_currentEventId = eventId;
    m_guestModel.setEventId(eventId);
    refreshCounts();
    emit currentEventIdChanged();
}

QVariantMap AppController::eventMap(const Event &event) const
{
    const QDateTime local = event.startAt.toLocalTime();
    return {{QStringLiteral("id"), event.id}, {QStringLiteral("code"), event.code},
        {QStringLiteral("name"), event.name}, {QStringLiteral("venue"), event.venue},
        {QStringLiteral("date"), local.toString(QStringLiteral("dd.MM.yyyy"))},
        {QStringLiteral("time"), local.toString(QStringLiteral("HH:mm"))},
        {QStringLiteral("startAt"), local.toString(QStringLiteral("dd.MM.yyyy  HH:mm"))},
        {QStringLiteral("ticketTemplate"), event.ticketTemplate},
        {QStringLiteral("guestCount"), event.guestCount},
        {QStringLiteral("insideCount"), event.insideCount}};
}

QVariantMap AppController::guestMap(const Guest &guest) const
{
    return {{QStringLiteral("id"), guest.id}, {QStringLiteral("eventId"), guest.eventId},
        {QStringLiteral("fullName"), guest.fullName}, {QStringLiteral("comment"), guest.comment},
        {QStringLiteral("status"), guest.status},
        {QStringLiteral("statusText"), guest.status == 1 ? QStringLiteral("Внутри") : QStringLiteral("Снаружи")},
        {QStringLiteral("entries"), guest.entries}, {QStringLiteral("exits"), guest.exits},
        {QStringLiteral("qr"), m_database.guestQr(guest.id)}};
}

QVariantMap AppController::eventById(const QString &eventId) const
{
    const auto event = m_database.event(eventId);
    return event ? eventMap(*event) : QVariantMap();
}

QVariantMap AppController::guestById(const QString &guestId) const
{
    const auto guest = m_database.guest(guestId);
    return guest ? guestMap(*guest) : QVariantMap();
}

bool AppController::saveEvent(const QString &id, const QString &name, const QString &venue,
                              const QString &startIso, int ticketTemplate)
{
    Event event;
    if (!id.isEmpty()) {
        const auto existing = m_database.event(id);
        if (!existing)
            return false;
        event = *existing;
    }
    event.name = name;
    event.venue = venue;
    event.startAt = QDateTime::fromString(startIso, Qt::ISODateWithMs);
    event.ticketTemplate = ticketTemplate;
    if (!m_database.saveEvent(&event))
        return false;

    const QString normalizedName = event.name.simplified().toCaseFolded();
    bool duplicateNameFound = false;
    for (const Event &other : m_database.events()) {
        if (other.id != event.id && other.name.simplified().toCaseFolded() == normalizedName) {
            duplicateNameFound = true;
            break;
        }
    }
    refreshModels();
    if (duplicateNameFound) {
        emit notification(QStringLiteral("Есть другое мероприятие с таким названием. Различайте их по коду: %1").arg(event.code));
    }
    return true;
}

bool AppController::deleteEvent(const QString &eventId)
{
    if (!m_database.deleteEvent(eventId))
        return false;
    if (m_currentEventId == eventId)
        selectEvent({});
    refreshModels();
    emit notification(QStringLiteral("Мероприятие удалено."));
    return true;
}

bool AppController::saveGuest(const QString &id, const QString &eventId,
                              const QString &fullName, const QString &comment)
{
    Guest guest;
    if (!id.isEmpty()) {
        const auto existing = m_database.guest(id);
        if (!existing)
            return false;
        guest = *existing;
    }
    guest.eventId = eventId;
    guest.fullName = fullName;
    guest.comment = comment;
    if (!m_database.saveGuest(&guest))
        return false;

    const QString normalizedName = guest.fullName.simplified().toCaseFolded();
    bool sameNameExists = false;
    for (const Guest &other : m_database.guests(eventId)) {
        if (other.id != guest.id && other.fullName.simplified().toCaseFolded() == normalizedName) {
            sameNameExists = true;
            break;
        }
    }
    refreshModels();
    if (sameNameExists) {
        emit notification(QStringLiteral("Добавлен однофамилец — различается по комментарию."));
    }
    return true;
}

bool AppController::deleteGuest(const QString &guestId)
{
    if (!m_database.deleteGuest(guestId))
        return false;
    refreshModels();
    emit notification(QStringLiteral("Гость удалён."));
    return true;
}

QString AppController::guestQr(const QString &guestId)
{
    return m_database.guestQr(guestId);
}

QString AppController::toIsoDateTime(const QString &date, const QString &time)
{
    const QDate parsedDate = QDate::fromString(date, QStringLiteral("dd.MM.yyyy"));
    const QTime parsedTime = QTime::fromString(time, QStringLiteral("HH:mm"));
    if (!parsedDate.isValid() || !parsedTime.isValid()
        || parsedDate.toString(QStringLiteral("dd.MM.yyyy")) != date
        || parsedTime.toString(QStringLiteral("HH:mm")) != time)
        return {};
    return QDateTime(parsedDate, parsedTime, Qt::LocalTime).toUTC().toString(Qt::ISODateWithMs);
}

QVariantMap AppController::validatePayload(const QString &payload, bool exitMode)
{
    QVariantMap result;
    if (m_currentEventId.isEmpty()) {
        return {{QStringLiteral("kind"), QStringLiteral("red")},
            {QStringLiteral("title"), QStringLiteral("Выберите мероприятие")},
            {QStringLiteral("message"), QStringLiteral("Сканирование невозможно")},
            {QStringLiteral("color"), QStringLiteral("#DC2626")}};
    }
    if (payload == m_lastPayload && m_scanDebounce.elapsed() < 1500) {
        return {{QStringLiteral("kind"), QStringLiteral("ignore")}};
    }
    m_lastPayload = payload;
    m_scanDebounce.restart();

    Guest guest;
    const ScanDecision decision = m_database.validateQr(payload.trimmed(), m_currentEventId,
        exitMode ? ValidationLogic::Direction::Exit : ValidationLogic::Direction::Enter, &guest);
    if (decision.kind == ScanKind::Allowed) {
        result = {{QStringLiteral("kind"), QStringLiteral("green")}, {QStringLiteral("color"), QStringLiteral("#16A34A")}};
    } else if (decision.kind == ScanKind::WrongDirection) {
        result = {{QStringLiteral("kind"), QStringLiteral("orange")}, {QStringLiteral("color"), QStringLiteral("#EA580C")}};
    } else {
        result = {{QStringLiteral("kind"), QStringLiteral("red")}, {QStringLiteral("color"), QStringLiteral("#DC2626")}};
    }
    result.insert(QStringLiteral("title"), decision.title);
    result.insert(QStringLiteral("message"), decision.message);
    result.insert(QStringLiteral("guestName"), guest.fullName);
    if (decision.kind != ScanKind::Invalid)
        refreshModels();
    return result;
}

QString AppController::ticketPath(const QString &guestId)
{
    const QString directory = QStandardPaths::writableLocation(QStandardPaths::CacheLocation)
        + QStringLiteral("/tickets");
    QDir().mkpath(directory);
    return directory + '/' + guestId + QStringLiteral(".png");
}

bool AppController::shareTicket(const QString &path)
{
    QString error;
    const bool ok = AndroidShare::sharePng(path, &error);
    if (!ok)
        emit notification(error.isEmpty() ? QStringLiteral("Не удалось отправить билет.") : error);
    return ok;
}

bool AppController::cameraPermissionGranted() const
{
#ifndef Q_OS_ANDROID
    return true;
#else
    return qApp->checkPermission(QCameraPermission()) == Qt::PermissionStatus::Granted;
#endif
}

void AppController::requestCameraPermission()
{
#ifndef Q_OS_ANDROID
    emit cameraPermissionChanged();
#else
    qApp->requestPermission(QCameraPermission(), this, [this](const QPermission &) {
        emit cameraPermissionChanged();
    });
#endif
}

void AppController::playValidationSound(bool approved)
{
#ifdef Q_OS_ANDROID
    const QJniObject context = QNativeInterface::QAndroidApplication::context();
    QJniObject::callStaticMethod<void>("com/meetup/app/ShareUtils", "playSound",
        "(Landroid/content/Context;Z)V", context.object(), approved);
#endif
}

void AppController::refreshCounts()
{
    const EventCounts previous = m_counts;
    m_counts = m_currentEventId.isEmpty() ? EventCounts() : m_database.counts(m_currentEventId);
    if (previous.entered != m_counts.entered || previous.exited != m_counts.exited
        || previous.inside != m_counts.inside)
        emit countsChanged();
}

QVariantList AppController::eventOptions() const
{
    QVariantList options;
    for (const Event &event : m_database.events()) {
        const QString dateStr = event.startAt.toLocalTime().toString(QStringLiteral("dd.MM.yyyy"));
        const QString label = QStringLiteral("%1 (%2 · %3)").arg(event.name, dateStr, event.code);
        options.append(QVariantMap{{QStringLiteral("name"), label}, {QStringLiteral("eventId"), event.id}});
    }
    options.append(QVariantMap{{QStringLiteral("name"), QStringLiteral("По коду мероприятия")}, {QStringLiteral("eventId"), QStringLiteral("__code__")}});
    return options;
}

void AppController::refreshModels()
{
    m_eventModel.reload();
    m_guestModel.reload();
    refreshCounts();
    emit eventOptionsChanged();
}

void AppController::refresh()
{
    refreshModels();
}

bool AppController::exportTicketImage(const QString &fileUrl, const QImage &image)
{
    QString path = QUrl(fileUrl).isLocalFile() ? QUrl(fileUrl).toLocalFile() : fileUrl;
    if (path.isEmpty() || image.isNull()) {
        emit notification(QStringLiteral("Не удалось получить изображение билета."));
        return false;
    }
    if (!path.startsWith(QStringLiteral("content://"))
        && !path.endsWith(QStringLiteral(".png"), Qt::CaseInsensitive))
        path += QStringLiteral(".png");

    QByteArray encoded;
    QBuffer buffer(&encoded);
    if (!buffer.open(QIODevice::WriteOnly) || !image.save(&buffer, "PNG")) {
        emit notification(QStringLiteral("Не удалось создать изображение шаблона."));
        return false;
    }
    buffer.close();
    QString error;
    const bool ok = AndroidShare::writeBytes(path, encoded, &error);
    emit notification(ok ? QStringLiteral("Шаблон билета сохранён.")
                         : (error.isEmpty() ? QStringLiteral("Не удалось сохранить шаблон.") : error));
    return ok;
}

void AppController::enterValidatorMode(const QVariantMap &publicEventData)
{
    m_publicEvent = publicEventData;
    m_validatorMode = true;
    emit notification(QStringLiteral("Данные мероприятия загружены. Подключено по коду: %1")
                          .arg(m_publicEvent.value(QStringLiteral("code")).toString()));
    emit publicEventChanged();
    emit validatorModeChanged();
}

void AppController::exitValidatorMode()
{
    m_validatorMode = false;
    m_publicEvent.clear();
    emit publicEventChanged();
    emit validatorModeChanged();
}

