#include "SheetsSync.h"

#include <QJsonArray>
#include <QJsonDocument>
#include <QNetworkReply>
#include <QNetworkRequest>

SheetsSync::SheetsSync(Database *database, QObject *parent)
    : QObject(parent), m_database(database),
      m_settings(QStringLiteral("MeetUP"), QStringLiteral("MeetUP"))
{
    m_scriptUrl = m_settings.value(QStringLiteral("sheets/scriptUrl")).toString();
    m_adminKey = m_settings.value(QStringLiteral("sheets/adminKey")).toString();
}

void SheetsSync::setScriptUrl(const QString &url)
{
    const QString normalized = url.trimmed();
    if (m_scriptUrl == normalized)
        return;
    m_scriptUrl = normalized;
    m_settings.setValue(QStringLiteral("sheets/scriptUrl"), normalized);
    emit scriptUrlChanged();
}

void SheetsSync::setAdminKey(const QString &key)
{
    const QString normalized = key.trimmed();
    if (m_adminKey == normalized)
        return;
    m_adminKey = normalized;
    m_settings.setValue(QStringLiteral("sheets/adminKey"), normalized);
    emit adminKeyChanged();
}

void SheetsSync::setBusy(bool busy)
{
    if (m_busy == busy)
        return;
    m_busy = busy;
    emit busyChanged();
}

void SheetsSync::setStatus(const QString &status)
{
    if (m_status == status)
        return;
    m_status = status;
    emit statusChanged();
}

void SheetsSync::resetBaseline()
{
    setStatus(QString());
}

void SheetsSync::postAction(const QJsonObject &body, std::function<void(bool, const QJsonObject &)> callback)
{
    if (m_scriptUrl.isEmpty()) {
        setStatus(QStringLiteral("Укажите URL веб-приложения Google Apps Script."));
        callback(false, {});
        return;
    }
    QNetworkRequest req{QUrl(m_scriptUrl)};
    req.setHeader(QNetworkRequest::ContentTypeHeader, QStringLiteral("application/json; charset=UTF-8"));
    req.setAttribute(QNetworkRequest::RedirectPolicyAttribute, QNetworkRequest::NoLessSafeRedirectPolicy);
    QNetworkReply *reply = m_network.post(req, QJsonDocument(body).toJson(QJsonDocument::Compact));
    connect(reply, &QNetworkReply::finished, this, [this, reply, callback]() {
        reply->deleteLater();
        if (reply->error() != QNetworkReply::NoError) {
            setStatus(reply->errorString());
            callback(false, {});
            return;
        }
        const QJsonObject obj = QJsonDocument::fromJson(reply->readAll()).object();
        callback(true, obj);
    });
}

void SheetsSync::sync()
{
    if (m_busy)
        return;
    if (!m_database->isOpen()) {
        setStatus(QStringLiteral("Сначала откройте базу парольной фразой."));
        return;
    }
    if (m_adminKey.isEmpty()) {
        setStatus(QStringLiteral("Укажите ключ создателя (ADMIN_KEY)."));
        return;
    }

    QJsonArray eventsArr;
    QJsonArray guestsArr;
    const auto events = m_database->events();
    for (const Event &ev : events) {
        eventsArr.append(QJsonObject{
            {QStringLiteral("id"), ev.id},
            {QStringLiteral("code"), ev.code},
            {QStringLiteral("name"), ev.name},
            {QStringLiteral("venue"), ev.venue},
            {QStringLiteral("startAt"), ev.startAt.toLocalTime().toString(QStringLiteral("dd.MM.yyyy  HH:mm"))},
            {QStringLiteral("ticketTemplate"), ev.ticketTemplate}
        });
        const auto guests = m_database->guests(ev.id);
        for (const Guest &g : guests) {
            guestsArr.append(QJsonObject{
                {QStringLiteral("id"), g.id},
                {QStringLiteral("eventId"), g.eventId},
                {QStringLiteral("fullName"), g.fullName},
                {QStringLiteral("comment"), g.comment},
                {QStringLiteral("status"), g.status},
                {QStringLiteral("entries"), g.entries},
                {QStringLiteral("exits"), g.exits},
                {QStringLiteral("qr"), m_database->guestQr(g.id)}
            });
        }
    }

    setBusy(true);
    setStatus(QStringLiteral("Отправляю данные в Google Таблицу…"));
    postAction(QJsonObject{
        {QStringLiteral("action"), QStringLiteral("pushAll")},
        {QStringLiteral("adminKey"), m_adminKey},
        {QStringLiteral("events"), eventsArr},
        {QStringLiteral("guests"), guestsArr}
    }, [this](bool ok, const QJsonObject &res) {
        setBusy(false);
        if (!ok)
            return;
        if (res.value(QStringLiteral("ok")).toBool())
            setStatus(QStringLiteral("Данные синхронизированы с Google Таблицей."));
        else
            setStatus(res.value(QStringLiteral("error")).toString(QStringLiteral("Ошибка синхронизации.")));
    });
}

void SheetsSync::joinAsValidator(const QString &uuid)
{
    if (m_busy)
        return;
    setBusy(true);
    setStatus(QStringLiteral("Загружаю открытые данные мероприятия…"));
    postAction(QJsonObject{
        {QStringLiteral("action"), QStringLiteral("getPublicEvent")},
        {QStringLiteral("uuid"), uuid.trimmed()}
    }, [this](bool ok, const QJsonObject &res) {
        setBusy(false);
        if (!ok)
            return;
        if (!res.value(QStringLiteral("ok")).toBool()) {
            setStatus(res.value(QStringLiteral("error")).toString(QStringLiteral("Мероприятие не найдено.")));
            return;
        }
        const QJsonObject ev = res.value(QStringLiteral("event")).toObject();
        setStatus(QString());
        emit publicEventLoaded(ev.toVariantMap());
    });
}

void SheetsSync::validateRemoteQr(const QString &uuid, const QString &payload, bool exitMode)
{
    postAction(QJsonObject{
        {QStringLiteral("action"), QStringLiteral("validateQr")},
        {QStringLiteral("uuid"), uuid.trimmed()},
        {QStringLiteral("payload"), payload.trimmed()},
        {QStringLiteral("exitMode"), exitMode}
    }, [this](bool ok, const QJsonObject &res) {
        QVariantMap out;
        if (!ok) {
            out = {{QStringLiteral("kind"), QStringLiteral("red")},
                   {QStringLiteral("color"), QStringLiteral("#DC2626")},
                   {QStringLiteral("title"), QStringLiteral("Ошибка сети")},
                   {QStringLiteral("message"), m_status}};
        } else {
            const QString kind = res.value(QStringLiteral("kind")).toString(QStringLiteral("red"));
            const QString color = kind == QStringLiteral("green") ? QStringLiteral("#16A34A")
                                : (kind == QStringLiteral("orange") ? QStringLiteral("#EA580C")
                                                                    : QStringLiteral("#DC2626"));
            out = {{QStringLiteral("kind"), kind},
                   {QStringLiteral("color"), color},
                   {QStringLiteral("title"), res.value(QStringLiteral("title")).toString()},
                   {QStringLiteral("message"), res.value(QStringLiteral("message")).toString()}};
        }
        emit remoteValidationFinished(out);
    });
}
