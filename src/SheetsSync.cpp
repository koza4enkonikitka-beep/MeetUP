#include "SheetsSync.h"

#include "Crypto.h"

#include <QCryptographicHash>
#include <QDateTime>
#include <QDebug>
#include <QDesktopServices>
#include <QHostAddress>
#include <QJsonArray>
#include <QJsonDocument>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QRandomGenerator>
#include <QSettings>
#include <QTcpSocket>
#include <QUrlQuery>
#include <QUuid>

#ifdef Q_OS_ANDROID
#include <QJniEnvironment>
#include <QJniObject>
#include <QtCore/qcoreapplication_platform.h>
#endif

namespace {
const auto kGoogleAuthEndpoint = "https://accounts.google.com/o/oauth2/v2/auth";
const auto kGoogleTokenEndpoint = "https://oauth2.googleapis.com/token";
const auto kGoogleScope = "openid email";

const auto kYandexAuthEndpoint = "https://oauth.yandex.ru/authorize";
const auto kYandexTokenEndpoint = "https://oauth.yandex.ru/token";
const auto kYandexInfoEndpoint = "https://login.yandex.ru/info?format=json";
const auto kYandexScope = "login:email";
constexpr int kYandexOAuthPort = 48123;

QByteArray formBody(const QUrlQuery &query)
{
    return query.toString(QUrl::FullyEncoded).toUtf8();
}

QString networkError(QNetworkReply *reply)
{
    const QJsonObject json = QJsonDocument::fromJson(reply->readAll()).object();
    const QString detail = json.value(QStringLiteral("error")).toObject()
        .value(QStringLiteral("message")).toString();
    if (!detail.isEmpty())
        return detail;
    const QString description = json.value(QStringLiteral("error_description")).toString();
    return description.isEmpty() ? reply->errorString() : description;
}
}

SheetsSync::SheetsSync(Database *database, QObject *parent)
    : QObject(parent), m_database(database),
      m_settings(QStringLiteral("MeetUP"), QStringLiteral("MeetUP"))
{
#if defined(MEETUP_SCRIPT_URL)
    m_scriptUrl = QStringLiteral(MEETUP_SCRIPT_URL);
    m_managedScript = true;
#else
    m_scriptUrl = m_settings.value(QStringLiteral("sheets/scriptUrl")).toString();
#endif
    const bool hasGoogle = !m_settings.value(QStringLiteral("google/refreshToken")).toString().isEmpty();
    const bool hasYandex = !m_settings.value(QStringLiteral("yandex/accessToken")).toString().isEmpty();
    m_connected = hasGoogle || hasYandex;

    m_accountProvider = m_settings.value(QStringLiteral("auth/provider")).toString();
    if (m_accountProvider.isEmpty()) {
        if (hasYandex) m_accountProvider = QStringLiteral("yandex");
        else if (hasGoogle) m_accountProvider = QStringLiteral("google");
    }

    m_accountEmail = m_settings.value(QStringLiteral("auth/accountEmail")).toString();
    if (m_accountEmail.isEmpty())
        m_accountEmail = m_settings.value(QStringLiteral("google/accountEmail")).toString();

    m_adminKey = m_settings.value(QStringLiteral("sheets/adminKey")).toString();
#if defined(MEETUP_OAUTH_CLIENT_ID) && defined(MEETUP_OAUTH_CLIENT_SECRET)
    m_clientId = QStringLiteral(MEETUP_OAUTH_CLIENT_ID);
    m_clientSecret = QStringLiteral(MEETUP_OAUTH_CLIENT_SECRET);
#else
    m_clientId = m_settings.value(QStringLiteral("google/clientId")).toString();
    m_clientSecret = m_settings.value(QStringLiteral("google/clientSecret")).toString();
#endif
#if defined(MEETUP_YANDEX_CLIENT_ID) && defined(MEETUP_YANDEX_CLIENT_SECRET)
    m_yandexClientId = QStringLiteral(MEETUP_YANDEX_CLIENT_ID);
    m_yandexClientSecret = QStringLiteral(MEETUP_YANDEX_CLIENT_SECRET);
    m_managedYandex = true;
#else
    m_yandexClientId = m_settings.value(QStringLiteral("yandex/clientId")).toString();
    m_yandexClientSecret = m_settings.value(QStringLiteral("yandex/clientSecret")).toString();
#endif
    m_authTimer.setSingleShot(true);
    m_authTimer.setInterval(600000);
    connect(&m_oauthServer, &QTcpServer::newConnection, this, &SheetsSync::handleOAuthConnection);
    connect(&m_authTimer, &QTimer::timeout, this, [this]() {
        stopOAuthListener();
        m_pendingProvider.clear();
        setBusy(false);
        setStatus(QStringLiteral("Вход в аккаунт не завершён."));
    });
}

QString SheetsSync::yandexRedirectUri() const
{
    return QStringLiteral("http://127.0.0.1:%1/oauth2redirect").arg(kYandexOAuthPort);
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

void SheetsSync::setYandexClientId(const QString &clientId)
{
    if (m_managedYandex)
        return;
    const QString normalized = clientId.trimmed();
    if (m_yandexClientId == normalized)
        return;
    m_yandexClientId = normalized;
    m_settings.setValue(QStringLiteral("yandex/clientId"), normalized);
    emit yandexCredentialsChanged();
}

void SheetsSync::setYandexClientSecret(const QString &clientSecret)
{
    if (m_managedYandex)
        return;
    const QString normalized = clientSecret.trimmed();
    if (m_yandexClientSecret == normalized)
        return;
    m_yandexClientSecret = normalized;
    m_settings.setValue(QStringLiteral("yandex/clientSecret"), normalized);
    emit yandexCredentialsChanged();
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

void SheetsSync::setConnected(bool connected)
{
    if (m_connected == connected)
        return;
    m_connected = connected;
    emit connectedChanged();
}

void SheetsSync::setAccountProvider(const QString &provider)
{
    if (m_accountProvider == provider)
        return;
    m_accountProvider = provider;
    if (provider.isEmpty())
        m_settings.remove(QStringLiteral("auth/provider"));
    else
        m_settings.setValue(QStringLiteral("auth/provider"), provider);
    emit accountProviderChanged();
}

void SheetsSync::setAccountEmail(const QString &email)
{
    if (m_accountEmail == email)
        return;
    m_accountEmail = email;
    if (email.isEmpty())
        m_settings.remove(QStringLiteral("auth/accountEmail"));
    else
        m_settings.setValue(QStringLiteral("auth/accountEmail"), email);
    emit accountEmailChanged();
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

int SheetsSync::startOAuthListener(int fixedPort)
{
    stopOAuthListener();
#ifdef Q_OS_ANDROID
    const QJniObject context = QNativeInterface::QAndroidApplication::context();
    const jint port = QJniObject::callStaticMethod<jint>(
        "com/meetup/app/OAuthLoopback", "start", "(Landroid/content/Context;I)I",
        context.object(), static_cast<jint>(fixedPort));
    QJniEnvironment env;
    if (env->ExceptionCheck()) {
        env->ExceptionClear();
        stopOAuthListener();
        return 0;
    }
    return port;
#else
    return m_oauthServer.listen(QHostAddress::LocalHost, static_cast<quint16>(fixedPort))
               ? static_cast<int>(m_oauthServer.serverPort())
               : 0;
#endif
}

void SheetsSync::stopOAuthListener()
{
#ifdef Q_OS_ANDROID
    QJniObject::callStaticMethod<void>("com/meetup/app/OAuthLoopback", "stop", "()V");
#else
    m_oauthServer.close();
#endif
}

void SheetsSync::connectGoogle()
{
    if (m_busy || m_connected)
        return;
    if (m_clientId.isEmpty() || m_clientSecret.isEmpty()) {
        setStatus(QStringLiteral("Не настроены данные Google OAuth-клиента."));
        return;
    }
    const int port = startOAuthListener(0);
    if (port <= 0) {
        setStatus(QStringLiteral("Не удалось запустить локальный приём OAuth."));
        return;
    }
    m_pendingProvider = QStringLiteral("google");
    m_redirectUri = QStringLiteral("http://127.0.0.1:%1/oauth2redirect").arg(port);
    m_pendingVerifier = QString::fromLatin1(Crypto::randomBytes(64).toBase64(
        QByteArray::Base64UrlEncoding | QByteArray::OmitTrailingEquals));
    m_pendingState = QString::fromLatin1(Crypto::randomBytes(24).toHex());
    const QByteArray challenge = QCryptographicHash::hash(m_pendingVerifier.toUtf8(),
        QCryptographicHash::Sha256).toBase64(QByteArray::Base64UrlEncoding | QByteArray::OmitTrailingEquals);

    QUrlQuery query;
    query.addQueryItem(QStringLiteral("client_id"), m_clientId);
    query.addQueryItem(QStringLiteral("redirect_uri"), m_redirectUri);
    query.addQueryItem(QStringLiteral("response_type"), QStringLiteral("code"));
    query.addQueryItem(QStringLiteral("scope"), QString::fromLatin1(kGoogleScope));
    query.addQueryItem(QStringLiteral("code_challenge"), QString::fromLatin1(challenge));
    query.addQueryItem(QStringLiteral("code_challenge_method"), QStringLiteral("S256"));
    query.addQueryItem(QStringLiteral("state"), m_pendingState);
    query.addQueryItem(QStringLiteral("access_type"), QStringLiteral("offline"));
    query.addQueryItem(QStringLiteral("prompt"), QStringLiteral("select_account consent"));
    QUrl url(QString::fromLatin1(kGoogleAuthEndpoint));
    url.setQuery(query);
    setBusy(true);
    m_authTimer.start();
    setStatus(QStringLiteral("Выберите аккаунт Google в браузере…"));
    if (!QDesktopServices::openUrl(url)) {
        m_authTimer.stop();
        stopOAuthListener();
        m_pendingProvider.clear();
        setBusy(false);
        setStatus(QStringLiteral("Не удалось открыть браузер."));
    }
}

void SheetsSync::connectYandex()
{
    if (m_busy || m_connected)
        return;
    if (m_yandexClientId.isEmpty() || m_yandexClientSecret.isEmpty()) {
        setStatus(QStringLiteral("Укажите Client ID и Client Secret приложения Яндекс OAuth."));
        return;
    }
    const int port = startOAuthListener(kYandexOAuthPort);
    if (port <= 0) {
        setStatus(QStringLiteral("Не удалось занять локальный порт %1 для входа через Яндекс.").arg(kYandexOAuthPort));
        return;
    }
    m_pendingProvider = QStringLiteral("yandex");
    m_redirectUri = QStringLiteral("http://127.0.0.1:%1/oauth2redirect").arg(port);
    m_pendingVerifier.clear();
    m_pendingState = QString::fromLatin1(Crypto::randomBytes(24).toHex());

    QUrlQuery query;
    query.addQueryItem(QStringLiteral("response_type"), QStringLiteral("code"));
    query.addQueryItem(QStringLiteral("client_id"), m_yandexClientId);
    query.addQueryItem(QStringLiteral("redirect_uri"), m_redirectUri);
    query.addQueryItem(QStringLiteral("scope"), QString::fromLatin1(kYandexScope));
    query.addQueryItem(QStringLiteral("state"), m_pendingState);
    query.addQueryItem(QStringLiteral("force_confirm"), QStringLiteral("yes"));
    QUrl url(QString::fromLatin1(kYandexAuthEndpoint));
    url.setQuery(query);
    setBusy(true);
    m_authTimer.start();
    setStatus(QStringLiteral("Войдите в аккаунт Яндекс в браузере…"));
    if (!QDesktopServices::openUrl(url)) {
        m_authTimer.stop();
        stopOAuthListener();
        m_pendingProvider.clear();
        setBusy(false);
        setStatus(QStringLiteral("Не удалось открыть браузер."));
    }
}

void SheetsSync::handleOAuthConnection()
{
    while (QTcpSocket *socket = m_oauthServer.nextPendingConnection()) {
        connect(socket, &QTcpSocket::disconnected, socket, &QObject::deleteLater);
        connect(socket, &QTcpSocket::readyRead, this, [this, socket]() {
            QByteArray request = socket->property("request").toByteArray() + socket->readAll();
            if (!request.contains("\r\n\r\n")) {
                socket->setProperty("request", request);
                return;
            }
            const QByteArray target = request.split(' ').value(1);
            if (!target.startsWith("/oauth2redirect")) {
                socket->write("HTTP/1.1 404 Not Found\r\nContent-Length: 0\r\nConnection: close\r\n\r\n");
                socket->flush();
                socket->disconnectFromHost();
                return;
            }
            const QByteArray body = "<!doctype html><meta charset=\"utf-8\"><h2>Вход завершён</h2><p>Вернитесь в MeetUP.</p>";
            socket->write("HTTP/1.1 200 OK\r\nContent-Type: text/html; charset=utf-8\r\nContent-Length: "
                          + QByteArray::number(body.size()) + "\r\nConnection: close\r\n\r\n" + body);
            socket->flush();
            socket->disconnectFromHost();
            stopOAuthListener();
            handleOAuthCallback(QUrl(QStringLiteral("http://127.0.0.1") + QString::fromLatin1(target)));
        });
    }
}

void SheetsSync::handleOAuthCallback(const QUrl &url)
{
    m_authTimer.stop();
    stopOAuthListener();
    const QUrlQuery query(url);
    if (m_pendingState.isEmpty() || query.queryItemValue(QStringLiteral("state")) != m_pendingState) {
        m_pendingProvider.clear();
        setBusy(false);
        setStatus(QStringLiteral("OAuth: не совпал state."));
        return;
    }
    const QString oauthError = query.queryItemValue(QStringLiteral("error_description"));
    const QString code = query.queryItemValue(QStringLiteral("code"));
    if (code.isEmpty()) {
        m_pendingProvider.clear();
        setBusy(false);
        setStatus(oauthError.isEmpty()
                      ? QStringLiteral("Вход отменён или код авторизации не получен.")
                      : oauthError);
        return;
    }
    if (m_pendingProvider == QStringLiteral("yandex"))
        exchangeYandexCode(code);
    else
        exchangeGoogleCode(code);
}

void SheetsSync::exchangeGoogleCode(const QString &code)
{
    QUrlQuery form;
    form.addQueryItem(QStringLiteral("client_id"), m_clientId);
    form.addQueryItem(QStringLiteral("client_secret"), m_clientSecret);
    form.addQueryItem(QStringLiteral("code"), code);
    form.addQueryItem(QStringLiteral("code_verifier"), m_pendingVerifier);
    form.addQueryItem(QStringLiteral("grant_type"), QStringLiteral("authorization_code"));
    form.addQueryItem(QStringLiteral("redirect_uri"), m_redirectUri);
    QNetworkRequest request{QUrl(QString::fromLatin1(kGoogleTokenEndpoint))};
    request.setHeader(QNetworkRequest::ContentTypeHeader, QStringLiteral("application/x-www-form-urlencoded"));
    QNetworkReply *reply = m_network.post(request, formBody(form));
    m_pendingVerifier.clear();
    m_pendingState.clear();
    m_pendingProvider.clear();
    connect(reply, &QNetworkReply::finished, this, [this, reply]() {
        reply->deleteLater();
        setBusy(false);
        if (reply->error() != QNetworkReply::NoError) {
            setStatus(networkError(reply));
            return;
        }
        const QJsonObject json = QJsonDocument::fromJson(reply->readAll()).object();
        saveGoogleTokens(json);
        if (json.value(QStringLiteral("access_token")).toString().isEmpty()) {
            setStatus(QStringLiteral("Google не вернул токен доступа."));
            return;
        }
        setAccountProvider(QStringLiteral("google"));
        setConnected(true);
        setStatus(m_accountEmail.isEmpty()
                      ? QStringLiteral("Google подключён.")
                      : QStringLiteral("Подключён Google: %1.").arg(m_accountEmail));
    });
}

void SheetsSync::exchangeYandexCode(const QString &code)
{
    QUrlQuery form;
    form.addQueryItem(QStringLiteral("grant_type"), QStringLiteral("authorization_code"));
    form.addQueryItem(QStringLiteral("code"), code);
    form.addQueryItem(QStringLiteral("client_id"), m_yandexClientId);
    form.addQueryItem(QStringLiteral("client_secret"), m_yandexClientSecret);
    form.addQueryItem(QStringLiteral("redirect_uri"), m_redirectUri);
    QNetworkRequest request{QUrl(QString::fromLatin1(kYandexTokenEndpoint))};
    request.setHeader(QNetworkRequest::ContentTypeHeader, QStringLiteral("application/x-www-form-urlencoded"));
    QNetworkReply *reply = m_network.post(request, formBody(form));
    m_pendingVerifier.clear();
    m_pendingState.clear();
    m_pendingProvider.clear();
    connect(reply, &QNetworkReply::finished, this, [this, reply]() {
        reply->deleteLater();
        if (reply->error() != QNetworkReply::NoError) {
            setBusy(false);
            setStatus(networkError(reply));
            return;
        }
        const QJsonObject json = QJsonDocument::fromJson(reply->readAll()).object();
        const QString access = json.value(QStringLiteral("access_token")).toString();
        const QString refresh = json.value(QStringLiteral("refresh_token")).toString();
        if (access.isEmpty()) {
            setBusy(false);
            setStatus(QStringLiteral("Яндекс не вернул токен доступа."));
            return;
        }
        m_settings.setValue(QStringLiteral("yandex/accessToken"), access);
        if (!refresh.isEmpty())
            m_settings.setValue(QStringLiteral("yandex/refreshToken"), refresh);
        m_settings.setValue(QStringLiteral("yandex/expiry"),
                            QDateTime::currentSecsSinceEpoch() + json.value(QStringLiteral("expires_in")).toInt(3600));
        fetchYandexUserInfo(access);
    });
}

void SheetsSync::fetchYandexUserInfo(const QString &accessToken)
{
    QNetworkRequest request{QUrl(QString::fromLatin1(kYandexInfoEndpoint))};
    request.setRawHeader("Authorization", QByteArrayLiteral("OAuth ") + accessToken.toUtf8());
    QNetworkReply *reply = m_network.get(request);
    connect(reply, &QNetworkReply::finished, this, [this, reply]() {
        reply->deleteLater();
        setBusy(false);
        QString email;
        if (reply->error() == QNetworkReply::NoError) {
            const QJsonObject info = QJsonDocument::fromJson(reply->readAll()).object();
            email = info.value(QStringLiteral("default_email")).toString();
            if (email.isEmpty()) {
                const QJsonArray emails = info.value(QStringLiteral("emails")).toArray();
                if (!emails.isEmpty())
                    email = emails.first().toString();
            }
        }
        setAccountProvider(QStringLiteral("yandex"));
        if (!email.isEmpty())
            setAccountEmail(email);
        setConnected(true);
        setStatus(m_accountEmail.isEmpty()
                      ? QStringLiteral("Яндекс подключён.")
                      : QStringLiteral("Подключён Яндекс: %1.").arg(m_accountEmail));
    });
}

void SheetsSync::saveGoogleTokens(const QJsonObject &json)
{
    const QString access = json.value(QStringLiteral("access_token")).toString();
    const QString refresh = json.value(QStringLiteral("refresh_token")).toString();
    if (!access.isEmpty())
        m_settings.setValue(QStringLiteral("google/accessToken"), access);
    if (!refresh.isEmpty())
        m_settings.setValue(QStringLiteral("google/refreshToken"), refresh);
    m_settings.setValue(QStringLiteral("google/expiry"),
                        QDateTime::currentSecsSinceEpoch() + json.value(QStringLiteral("expires_in")).toInt(3600));

    const QList<QByteArray> parts = json.value(QStringLiteral("id_token")).toString().toUtf8().split('.');
    if (parts.size() < 2)
        return;
    const QJsonObject payload = QJsonDocument::fromJson(
        QByteArray::fromBase64(parts[1], QByteArray::Base64UrlEncoding)).object();
    const QString email = payload.value(QStringLiteral("email")).toString();
    if (email.isEmpty())
        return;
    m_settings.setValue(QStringLiteral("google/accountEmail"), email);
    setAccountEmail(email);
}

void SheetsSync::disconnectGoogle()
{
    m_authTimer.stop();
    stopOAuthListener();
    m_pendingProvider.clear();
    setBusy(false);
    m_settings.remove(QStringLiteral("google/accessToken"));
    m_settings.remove(QStringLiteral("google/refreshToken"));
    m_settings.remove(QStringLiteral("google/expiry"));
    m_settings.remove(QStringLiteral("google/accountEmail"));
    m_settings.remove(QStringLiteral("yandex/accessToken"));
    m_settings.remove(QStringLiteral("yandex/refreshToken"));
    m_settings.remove(QStringLiteral("yandex/expiry"));
    m_settings.remove(QStringLiteral("sheets/ownerToken"));
    m_settings.remove(QStringLiteral("sheets/adminKey"));
    m_adminKey.clear();
    setAccountEmail(QString());
    setAccountProvider(QString());
    emit adminKeyChanged();
    setConnected(false);
    setStatus(QStringLiteral("Аккаунт отключён. Мероприятия сохранены на устройстве."));
}

void SheetsSync::sync()
{
    if (m_busy)
        return;
    if (!m_connected) {
        setStatus(QStringLiteral("Войдите через Google или Яндекс для публикации."));
        return;
    }
    if (!m_database->isOpen()) {
        setStatus(QStringLiteral("Сначала откройте базу парольной фразой."));
        return;
    }
    if (m_scriptUrl.isEmpty()) {
        setStatus(QStringLiteral("Общий сервис Apps Script ещё не подключён."));
        return;
    }
    QString ownerToken = m_settings.value(QStringLiteral("sheets/ownerToken")).toString();
    if (ownerToken.size() != 64) {
        ownerToken = QString::fromLatin1(Crypto::randomBytes(32).toHex());
        m_settings.setValue(QStringLiteral("sheets/ownerToken"), ownerToken);
    }
    QJsonArray eventsArr;
    const auto events = m_database->events();
    for (const Event &ev : events) {
        QJsonArray guestsArr;
        const auto guests = m_database->guests(ev.id);
        for (const Guest &g : guests) {
            guestsArr.append(QJsonObject{
                {QStringLiteral("id"), g.id},
                {QStringLiteral("fullName"), g.fullName},
                {QStringLiteral("comment"), g.comment},
                {QStringLiteral("status"), g.status},
                {QStringLiteral("entries"), g.entries},
                {QStringLiteral("exits"), g.exits},
                {QStringLiteral("qr"), m_database->guestQr(g.id)}
            });
        }
        eventsArr.append(QJsonObject{
            {QStringLiteral("id"), ev.id},
            {QStringLiteral("code"), ev.code},
            {QStringLiteral("name"), ev.name},
            {QStringLiteral("venue"), ev.venue},
            {QStringLiteral("startAt"), ev.startAt.toLocalTime().toString(QStringLiteral("dd.MM.yyyy  HH:mm"))},
            {QStringLiteral("ticketTemplate"), ev.ticketTemplate},
            {QStringLiteral("guests"), guestsArr}
        });
    }
    setBusy(true);
    setStatus(QStringLiteral("Публикую мероприятия…"));
    postAction(QJsonObject{
        {QStringLiteral("action"), QStringLiteral("upsertEvents")},
        {QStringLiteral("ownerToken"), ownerToken},
        {QStringLiteral("events"), eventsArr}
    }, [this, count = eventsArr.size()](bool ok, const QJsonObject &res) {
        setBusy(false);
        if (!ok)
            return;
        if (res.value(QStringLiteral("ok")).toBool()) {
            const auto codes = res.value(QStringLiteral("codes")).toArray();
            for (const QJsonValue &value : codes) {
                const QJsonObject entry = value.toObject();
                m_database->setEventCode(entry.value(QStringLiteral("id")).toString(),
                                         entry.value(QStringLiteral("code")).toString());
            }
            const auto stats = res.value(QStringLiteral("guestStats")).toArray();
            for (const QJsonValue &value : stats) {
                const QJsonObject entry = value.toObject();
                m_database->updateGuestStats(entry.value(QStringLiteral("id")).toString(),
                                             entry.value(QStringLiteral("status")).toInt(),
                                             entry.value(QStringLiteral("entries")).toInt(),
                                             entry.value(QStringLiteral("exits")).toInt());
            }
            emit statsUpdated();
            setStatus(QStringLiteral("Опубликовано мероприятий: %1").arg(count));
        } else {
            setStatus(res.value(QStringLiteral("error")).toString(QStringLiteral("Ошибка публикации.")));
        }
    });
}

void SheetsSync::refreshStats()
{
    if (m_busy || !m_connected || !m_database->isOpen() || m_scriptUrl.isEmpty())
        return;
    const QString ownerToken = m_settings.value(QStringLiteral("sheets/ownerToken")).toString();
    if (ownerToken.size() != 64)
        return;
    setBusy(true);
    postAction(QJsonObject{
        {QStringLiteral("action"), QStringLiteral("getOrganizerStats")},
        {QStringLiteral("ownerToken"), ownerToken}
    }, [this](bool ok, const QJsonObject &res) {
        setBusy(false);
        if (!ok || !res.value(QStringLiteral("ok")).toBool())
            return;
        bool changed = false;
        const auto guests = res.value(QStringLiteral("guests")).toArray();
        for (const QJsonValue &value : guests) {
            const QJsonObject guest = value.toObject();
            const QString id = guest.value(QStringLiteral("id")).toString();
            const auto current = m_database->guest(id);
            if (!current)
                continue;
            const int status = guest.value(QStringLiteral("status")).toInt();
            const int entries = guest.value(QStringLiteral("entries")).toInt();
            const int exits = guest.value(QStringLiteral("exits")).toInt();
            if (current->status == status && current->entries == entries && current->exits == exits)
                continue;
            changed = m_database->updateGuestStats(id, status, entries, exits) || changed;
        }
        if (changed)
            emit statsUpdated();
    });
}

void SheetsSync::pullStats()
{
    refreshStats();
}

void SheetsSync::joinAsValidator(const QString &uuid)
{
    if (m_busy)
        return;
    const QString normalized = uuid.trimmed().toUpperCase();
    setBusy(true);
    setStatus(QStringLiteral("Загружаю открытые данные мероприятия…"));
    postAction(QJsonObject{
        {QStringLiteral("action"), QStringLiteral("getPublicEvent")},
        {QStringLiteral("code"), normalized},
        {QStringLiteral("uuid"), normalized}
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
    const QString normalized = uuid.trimmed().toUpperCase();
    qDebug().noquote() << QStringLiteral("MeetUP remote scan: event=%1 payload=%2").arg(normalized, payload);
    postAction(QJsonObject{
        {QStringLiteral("action"), QStringLiteral("validateQr")},
        {QStringLiteral("code"), normalized},
        {QStringLiteral("uuid"), normalized},
        {QStringLiteral("payload"), payload.trimmed()},
        {QStringLiteral("exitMode"), exitMode},
        {QStringLiteral("requestId"), QUuid::createUuid().toString(QUuid::WithoutBraces)}
    }, [this, normalized](bool ok, const QJsonObject &res) {
        qDebug().noquote() << QStringLiteral("MeetUP remote validation: event=%1 response=%2")
                              .arg(normalized, QString::fromUtf8(QJsonDocument(res).toJson(QJsonDocument::Compact)));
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
