#include "DriveSync.h"

#include "Crypto.h"

#include <QDesktopServices>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QHttpMultiPart>
#include <QJsonArray>
#include <QJsonDocument>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QSaveFile>
#include <QTcpSocket>
#include <QUrlQuery>

#ifdef Q_OS_ANDROID
#include <QJniEnvironment>
#include <QJniObject>
#include <QtCore/qcoreapplication_platform.h>
#endif

namespace {
const auto kAuthEndpoint = "https://accounts.google.com/o/oauth2/v2/auth";
const auto kTokenEndpoint = "https://oauth2.googleapis.com/token";
const auto kDriveEndpoint = "https://www.googleapis.com/drive/v3";
const auto kUploadEndpoint = "https://www.googleapis.com/upload/drive/v3";
const auto kScope = "https://www.googleapis.com/auth/drive.file";
const auto kDatabaseName = "meetup.sqlite";
const auto kFolderName = "MeetUP";

QByteArray formBody(const QUrlQuery &query)
{
    return query.toString(QUrl::FullyEncoded).toUtf8();
}

QJsonObject replyJson(QNetworkReply *reply)
{
    return QJsonDocument::fromJson(reply->readAll()).object();
}

QString networkError(QNetworkReply *reply)
{
    const QJsonObject json = replyJson(reply);
    const QString oauthError = json.value(QStringLiteral("error")).toString();
    const QString description = json.value(QStringLiteral("error_description")).toString();
    if (!oauthError.isEmpty() && !description.isEmpty())
        return oauthError + QStringLiteral(": ") + description;
    if (!oauthError.isEmpty())
        return oauthError;
    const QString detail = json.value(QStringLiteral("error")).toObject()
        .value(QStringLiteral("message")).toString();
    if (!detail.isEmpty())
        return detail;
    return reply->errorString();
}
} // namespace

DriveSync::DriveSync(Database *database, QObject *parent)
    : QObject(parent), m_database(database),
      m_settings(QStringLiteral("MeetUP"), QStringLiteral("MeetUP"))
{
    m_clientId = m_settings.value(QStringLiteral("google/clientId")).toString();
    m_clientSecret = m_settings.value(QStringLiteral("google/clientSecret")).toString();
#if defined(MEETUP_OAUTH_CLIENT_ID) && defined(MEETUP_OAUTH_CLIENT_SECRET)
    m_embeddedCredentials = true;
    if (m_clientId.isEmpty())
        m_clientId = QStringLiteral(MEETUP_OAUTH_CLIENT_ID);
    if (m_clientSecret.isEmpty())
        m_clientSecret = QStringLiteral(MEETUP_OAUTH_CLIENT_SECRET);
#endif
    m_signedIn = !m_settings.value(QStringLiteral("google/refreshToken")).toString().isEmpty();
    m_authTimer.setSingleShot(true);
    m_authTimer.setInterval(600000);
    connect(&m_oauthServer, &QTcpServer::newConnection, this, &DriveSync::handleOAuthConnection);
    connect(&m_authTimer, &QTimer::timeout, this, [this]() {
        stopOAuthListener();
        m_pendingVerifier.clear();
        m_pendingState.clear();
        setBusy(false);
        setStatus(QStringLiteral("Вход в Google не завершён. Попробуйте ещё раз."));
    });
}

void DriveSync::setClientId(const QString &clientId)
{
    const QString normalized = clientId.trimmed();
    if (m_clientId == normalized)
        return;
    m_clientId = normalized;
    m_settings.setValue(QStringLiteral("google/clientId"), normalized);
    emit clientIdChanged();
}

void DriveSync::setClientSecret(const QString &clientSecret)
{
    const QString normalized = clientSecret.trimmed();
    if (m_clientSecret == normalized)
        return;
    m_clientSecret = normalized;
    m_settings.setValue(QStringLiteral("google/clientSecret"), normalized);
    emit clientSecretChanged();
}

void DriveSync::setBusy(bool busy)
{
    if (m_busy == busy)
        return;
    m_busy = busy;
    emit busyChanged();
}

void DriveSync::setStatus(const QString &status)
{
    if (m_status == status)
        return;
    m_status = status;
    emit statusChanged();
}

void DriveSync::setConflict(bool conflict)
{
    if (m_conflict == conflict)
        return;
    m_conflict = conflict;
    emit conflictChanged();
}

void DriveSync::setSignedIn(bool signedIn)
{
    if (m_signedIn == signedIn)
        return;
    m_signedIn = signedIn;
    emit signedInChanged();
}

int DriveSync::startOAuthListener()
{
    stopOAuthListener();
#ifdef Q_OS_ANDROID
    const QJniObject context = QNativeInterface::QAndroidApplication::context();
    const jint port = QJniObject::callStaticMethod<jint>(
        "com/meetup/app/OAuthLoopback", "start", "(Landroid/content/Context;)I", context.object());
    QJniEnvironment environment;
    if (environment->ExceptionCheck()) {
        environment->ExceptionClear();
        stopOAuthListener();
        return 0;
    }
    return port;
#else
    return m_oauthServer.listen(QHostAddress::LocalHost, 0) ? m_oauthServer.serverPort() : 0;
#endif
}

void DriveSync::stopOAuthListener()
{
#ifdef Q_OS_ANDROID
    QJniObject::callStaticMethod<void>("com/meetup/app/OAuthLoopback", "stop", "()V");
#else
    m_oauthServer.close();
#endif
}

QString DriveSync::redirectUri() const
{
    return m_redirectUri;
}

void DriveSync::signIn()
{
    if (m_busy) {
        setStatus(QStringLiteral("Вход в Google уже выполняется…"));
        return;
    }
    if (m_clientId.isEmpty() || m_clientSecret.isEmpty()) {
        setStatus(QStringLiteral("Укажите OAuth Client ID и Client Secret из Google Cloud."));
        return;
    }
    const int port = startOAuthListener();
    if (port <= 0) {
        setStatus(QStringLiteral("Не удалось запустить локальный приём OAuth."));
        return;
    }
    m_redirectUri = QStringLiteral("http://127.0.0.1:%1/oauth2redirect").arg(port);
    emit redirectUriChanged();
    m_pendingVerifier = QString::fromLatin1(Crypto::randomBytes(64).toBase64(
        QByteArray::Base64UrlEncoding | QByteArray::OmitTrailingEquals));
    m_pendingState = QString::fromLatin1(Crypto::randomBytes(24).toHex());
    const QByteArray challenge = QCryptographicHash::hash(m_pendingVerifier.toUtf8(),
        QCryptographicHash::Sha256).toBase64(QByteArray::Base64UrlEncoding | QByteArray::OmitTrailingEquals);

    QUrlQuery query;
    query.addQueryItem(QStringLiteral("client_id"), m_clientId);
    query.addQueryItem(QStringLiteral("redirect_uri"), redirectUri());
    query.addQueryItem(QStringLiteral("response_type"), QStringLiteral("code"));
    query.addQueryItem(QStringLiteral("scope"), QString::fromLatin1(kScope));
    query.addQueryItem(QStringLiteral("code_challenge"), QString::fromLatin1(challenge));
    query.addQueryItem(QStringLiteral("code_challenge_method"), QStringLiteral("S256"));
    query.addQueryItem(QStringLiteral("state"), m_pendingState);
    query.addQueryItem(QStringLiteral("access_type"), QStringLiteral("offline"));
    query.addQueryItem(QStringLiteral("prompt"), QStringLiteral("consent"));
    QUrl url(QString::fromLatin1(kAuthEndpoint));
    url.setQuery(query);
    setBusy(true);
    m_authTimer.start();
    setStatus(QStringLiteral("Завершите вход в браузере…"));
    if (!QDesktopServices::openUrl(url)) {
        m_authTimer.stop();
        stopOAuthListener();
        setBusy(false);
        setStatus(QStringLiteral("Не удалось открыть браузер Google."));
    }
}

void DriveSync::handleOAuthConnection()
{
    while (QTcpSocket *socket = m_oauthServer.nextPendingConnection()) {
        connect(socket, &QTcpSocket::disconnected, socket, &QObject::deleteLater);
        connect(socket, &QTcpSocket::readyRead, this, [this, socket]() {
            QByteArray request = socket->property("request").toByteArray() + socket->readAll();
            if (!request.contains("\r\n\r\n")) {
                if (request.size() < 16384) {
                    socket->setProperty("request", request);
                    return;
                }
                socket->disconnectFromHost();
                return;
            }

            const QList<QByteArray> parts = request.split(' ');
            const QByteArray target = parts.value(1);
            if (!target.startsWith("/oauth2redirect")) {
                socket->write("HTTP/1.1 404 Not Found\r\nContent-Length: 0\r\nConnection: close\r\n\r\n");
                socket->disconnectFromHost();
                return;
            }

            const QByteArray body = "<!doctype html><meta charset=\"utf-8\"><title>MeetUP</title>"
                "<body style=\"font-family:sans-serif;text-align:center;padding:40px\">"
                "<h2>Вход в Google завершён</h2><p>Вернитесь в MeetUP.</p></body>";
            const QByteArray response = "HTTP/1.1 200 OK\r\nContent-Type: text/html; charset=utf-8\r\n"
                + QByteArray("Content-Length: ") + QByteArray::number(body.size())
                + "\r\nConnection: close\r\n\r\n" + body;
            socket->write(response);
            socket->flush();
            socket->disconnectFromHost();
            stopOAuthListener();
            handleOAuthCallback(QUrl(QStringLiteral("http://127.0.0.1") + QString::fromLatin1(target)));
        });
    }
}

void DriveSync::handleOAuthCallback(const QUrl &url)
{
    m_authTimer.stop();
    stopOAuthListener();
    const QUrlQuery query(url);
    if (query.queryItemValue(QStringLiteral("state")) != m_pendingState || m_pendingState.isEmpty()) {
        setBusy(false);
        setStatus(QStringLiteral("OAuth: не совпал параметр state."));
        return;
    }
    const QString error = query.queryItemValue(QStringLiteral("error"));
    if (!error.isEmpty()) {
        setBusy(false);
        setStatus(QStringLiteral("Google отклонил авторизацию: %1").arg(error));
        return;
    }
    const QString code = query.queryItemValue(QStringLiteral("code"));
    if (code.isEmpty()) {
        setBusy(false);
        setStatus(QStringLiteral("Google не вернул код авторизации."));
        return;
    }
    exchangeCode(code);
}

void DriveSync::exchangeCode(const QString &code)
{
    QUrlQuery form;
    form.addQueryItem(QStringLiteral("client_id"), m_clientId);
    form.addQueryItem(QStringLiteral("client_secret"), m_clientSecret);
    form.addQueryItem(QStringLiteral("code"), code);
    form.addQueryItem(QStringLiteral("code_verifier"), m_pendingVerifier);
    form.addQueryItem(QStringLiteral("grant_type"), QStringLiteral("authorization_code"));
    form.addQueryItem(QStringLiteral("redirect_uri"), redirectUri());
    QNetworkRequest request(QUrl(QString::fromLatin1(kTokenEndpoint)));
    request.setHeader(QNetworkRequest::ContentTypeHeader, QStringLiteral("application/x-www-form-urlencoded"));
    QNetworkReply *reply = m_network.post(request, formBody(form));
    m_pendingVerifier.clear();
    m_pendingState.clear();
    connect(reply, &QNetworkReply::finished, this, [this, reply]() {
        reply->deleteLater();
        setBusy(false);
        if (reply->error() != QNetworkReply::NoError) {
            setStatus(networkError(reply));
            return;
        }
        saveTokens(replyJson(reply));
        setSignedIn(true);
        setStatus(QStringLiteral("Google подключён."));
    });
}

void DriveSync::saveTokens(const QJsonObject &json)
{
    const QString access = json.value(QStringLiteral("access_token")).toString();
    const QString refresh = json.value(QStringLiteral("refresh_token")).toString();
    if (!access.isEmpty())
        m_settings.setValue(QStringLiteral("google/accessToken"), access);
    if (!refresh.isEmpty())
        m_settings.setValue(QStringLiteral("google/refreshToken"), refresh);
    const qint64 expires = QDateTime::currentSecsSinceEpoch() + json.value(QStringLiteral("expires_in")).toInt(3600);
    m_settings.setValue(QStringLiteral("google/expiry"), expires);
}

void DriveSync::ensureAccessToken(const BoolCallback &callback)
{
    const QString access = m_settings.value(QStringLiteral("google/accessToken")).toString();
    const qint64 expiry = m_settings.value(QStringLiteral("google/expiry")).toLongLong();
    if (!access.isEmpty() && expiry > QDateTime::currentSecsSinceEpoch() + 60) {
        callback(true);
        return;
    }
    const QString refresh = m_settings.value(QStringLiteral("google/refreshToken")).toString();
    if (refresh.isEmpty()) {
        setSignedIn(false);
        setStatus(QStringLiteral("Нужно снова войти в Google."));
        callback(false);
        return;
    }

    QUrlQuery form;
    form.addQueryItem(QStringLiteral("client_id"), m_clientId);
    form.addQueryItem(QStringLiteral("client_secret"), m_clientSecret);
    form.addQueryItem(QStringLiteral("refresh_token"), refresh);
    form.addQueryItem(QStringLiteral("grant_type"), QStringLiteral("refresh_token"));
    QNetworkRequest request(QUrl(QString::fromLatin1(kTokenEndpoint)));
    request.setHeader(QNetworkRequest::ContentTypeHeader, QStringLiteral("application/x-www-form-urlencoded"));
    QNetworkReply *reply = m_network.post(request, formBody(form));
    connect(reply, &QNetworkReply::finished, this, [this, reply, callback]() {
        reply->deleteLater();
        if (reply->error() != QNetworkReply::NoError) {
            setStatus(networkError(reply));
            callback(false);
            return;
        }
        saveTokens(replyJson(reply));
        callback(true);
    });
}

void DriveSync::getJson(const QUrl &url, const JsonCallback &callback)
{
    ensureAccessToken([this, url, callback](bool ready) {
        if (!ready)
            return;
        QNetworkRequest request(url);
        request.setRawHeader("Authorization", "Bearer " + m_settings.value(QStringLiteral("google/accessToken")).toByteArray());
        QNetworkReply *reply = m_network.get(request);
        connect(reply, &QNetworkReply::finished, this, [this, reply, callback]() {
            reply->deleteLater();
            if (reply->error() != QNetworkReply::NoError) {
                setStatus(networkError(reply));
                callback(false, {});
                return;
            }
            callback(true, replyJson(reply));
        });
    });
}

void DriveSync::ensureFolder(const FolderCallback &callback)
{
    QUrlQuery query;
    query.addQueryItem(QStringLiteral("q"), QStringLiteral("name='%1' and mimeType='application/vnd.google-apps.folder' and trashed=false").arg(QString::fromLatin1(kFolderName)));
    query.addQueryItem(QStringLiteral("fields"), QStringLiteral("files(id,name)"));
    QUrl url(QString::fromLatin1(kDriveEndpoint) + QStringLiteral("/files"));
    url.setQuery(query);
    getJson(url, [this, callback](bool ok, const QJsonObject &json) {
        if (!ok) {
            callback(false, {});
            return;
        }
        const QJsonArray files = json.value(QStringLiteral("files")).toArray();
        if (!files.isEmpty()) {
            callback(true, files.first().toObject().value(QStringLiteral("id")).toString());
            return;
        }
        ensureAccessToken([this, callback](bool ready) {
            if (!ready)
                return;
            QNetworkRequest request(QUrl(QString::fromLatin1(kDriveEndpoint) + QStringLiteral("/files?fields=id")));
            request.setRawHeader("Authorization", "Bearer " + m_settings.value(QStringLiteral("google/accessToken")).toByteArray());
            request.setHeader(QNetworkRequest::ContentTypeHeader, QStringLiteral("application/json"));
            const QJsonObject body{{QStringLiteral("name"), QString::fromLatin1(kFolderName)},
                {QStringLiteral("mimeType"), QStringLiteral("application/vnd.google-apps.folder")}};
            QNetworkReply *reply = m_network.post(request, QJsonDocument(body).toJson(QJsonDocument::Compact));
            connect(reply, &QNetworkReply::finished, this, [this, reply, callback]() {
                reply->deleteLater();
                if (reply->error() != QNetworkReply::NoError) {
                    setStatus(networkError(reply));
                    callback(false, {});
                    return;
                }
                callback(true, replyJson(reply).value(QStringLiteral("id")).toString());
            });
        });
    });
}

void DriveSync::findFile(const QString &folderId, const FileCallback &callback)
{
    QUrlQuery query;
    query.addQueryItem(QStringLiteral("q"), QStringLiteral("'%1' in parents and name='%2' and trashed=false").arg(folderId, QString::fromLatin1(kDatabaseName)));
    query.addQueryItem(QStringLiteral("fields"), QStringLiteral("files(id,name,md5Checksum,modifiedTime)"));
    QUrl url(QString::fromLatin1(kDriveEndpoint) + QStringLiteral("/files"));
    url.setQuery(query);
    getJson(url, [callback](bool ok, const QJsonObject &json) {
        if (!ok) {
            callback(false, {});
            return;
        }
        const QJsonArray files = json.value(QStringLiteral("files")).toArray();
        if (files.isEmpty()) {
            callback(true, {});
            return;
        }
        const QJsonObject file = files.first().toObject();
        callback(true, {file.value(QStringLiteral("id")).toString(),
                        file.value(QStringLiteral("md5Checksum")).toString()});
    });
}

void DriveSync::sync()
{
    beginSyncOperation(false, false);
}

void DriveSync::forceUpload()
{
    beginSyncOperation(true, false);
}

void DriveSync::forceDownload()
{
    beginSyncOperation(false, true);
}

void DriveSync::beginSyncOperation(bool forceLocal, bool forceRemote)
{
    if (m_busy)
        return;
    if (!m_database->isOpen()) {
        setStatus(QStringLiteral("Сначала откройте базу парольной фразой."));
        return;
    }
    setBusy(true);
    setConflict(false);
    setStatus(QStringLiteral("Проверяю Google Drive…"));
    ensureFolder([this, forceLocal, forceRemote](bool folderOk, const QString &folderId) {
        if (!folderOk) {
            setBusy(false);
            return;
        }
        findFile(folderId, [this, folderId, forceLocal, forceRemote](bool fileOk, const RemoteFile &remote) {
            if (!fileOk) {
                setBusy(false);
                return;
            }
            if (forceLocal || remote.id.isEmpty()) {
                uploadLocal(folderId, remote.id);
                return;
            }
            if (forceRemote) {
                downloadRemote(remote);
                return;
            }

            const QString localHash = m_database->localHash();
            const QString lastLocal = m_settings.value(QStringLiteral("sync/localHash")).toString();
            const QString lastRemote = m_settings.value(QStringLiteral("sync/remoteMd5")).toString();
            const bool localChanged = localHash != lastLocal;
            const bool remoteChanged = remote.md5 != lastRemote;

            if (lastLocal.isEmpty() || lastRemote.isEmpty() || (localChanged && remoteChanged)) {
                setConflict(true);
                setStatus(QStringLiteral("Обе версии изменились. Выберите, какую сохранить."));
                setBusy(false);
            } else if (localChanged) {
                uploadLocal(folderId, remote.id);
            } else if (remoteChanged) {
                downloadRemote(remote);
            } else {
                setStatus(QStringLiteral("Данные уже синхронизированы."));
                setBusy(false);
            }
        });
    });
}

void DriveSync::uploadLocal(const QString &folderId, const QString &remoteId)
{
    const QByteArray bytes = m_database->encryptedBytes();
    if (bytes.isEmpty()) {
        setStatus(m_database->lastError());
        setBusy(false);
        return;
    }
    setStatus(QStringLiteral("Загружаю зашифрованную базу…"));
    ensureAccessToken([this, bytes, folderId, remoteId](bool ready) {
        if (!ready) {
            setBusy(false);
            return;
        }
        QNetworkRequest request;
        QHttpMultiPart *multiPart = nullptr;
        if (remoteId.isEmpty()) {
            request.setUrl(QUrl(QString::fromLatin1(kUploadEndpoint) + QStringLiteral("/files?uploadType=multipart&fields=id,md5Checksum")));
            multiPart = new QHttpMultiPart(QHttpMultiPart::RelatedType);
            QHttpPart metadata;
            metadata.setHeader(QNetworkRequest::ContentTypeHeader, QStringLiteral("application/json; charset=UTF-8"));
            const QJsonObject json{{QStringLiteral("name"), QString::fromLatin1(kDatabaseName)},
                {QStringLiteral("parents"), QJsonArray{folderId}}};
            metadata.setBody(QJsonDocument(json).toJson(QJsonDocument::Compact));
            QHttpPart media;
            media.setHeader(QNetworkRequest::ContentTypeHeader, QStringLiteral("application/octet-stream"));
            media.setBody(bytes);
            multiPart->append(metadata);
            multiPart->append(media);
        } else {
            request.setUrl(QUrl(QString::fromLatin1(kUploadEndpoint) + QStringLiteral("/files/%1?uploadType=media&fields=id,md5Checksum").arg(remoteId)));
            request.setHeader(QNetworkRequest::ContentTypeHeader, QStringLiteral("application/octet-stream"));
        }
        request.setRawHeader("Authorization", "Bearer " + m_settings.value(QStringLiteral("google/accessToken")).toByteArray());
        QNetworkReply *reply = multiPart ? m_network.post(request, multiPart) : m_network.put(request, bytes);
        if (multiPart)
            multiPart->setParent(reply);
        connect(reply, &QNetworkReply::finished, this, [this, reply, folderId, remoteId, bytes]() {
            reply->deleteLater();
            if (reply->error() == QNetworkReply::ContentNotFoundError && !remoteId.isEmpty()) {
                uploadLocal(folderId, {});
                return;
            }
            setBusy(false);
            if (reply->error() != QNetworkReply::NoError) {
                setStatus(networkError(reply));
                return;
            }
            const QString remoteMd5 = replyJson(reply).value(QStringLiteral("md5Checksum")).toString();
            const QString localHash = QString::fromLatin1(QCryptographicHash::hash(bytes, QCryptographicHash::Sha256).toHex());
            saveBaseline(localHash, remoteMd5);
            setStatus(QStringLiteral("Зашифрованная база загружена в Drive."));
        });
    });
}

void DriveSync::downloadRemote(const RemoteFile &remote, bool fresh)
{
    setStatus(QStringLiteral("Скачиваю зашифрованную базу…"));
    ensureAccessToken([this, remote, fresh](bool ready) {
        if (!ready) {
            setBusy(false);
            return;
        }
        const QString target = fresh ? Database::defaultFilePath() : m_database->filePath() + QStringLiteral(".download");
        QDir().mkpath(QFileInfo(target).absolutePath());
        QNetworkRequest request(QUrl(QString::fromLatin1(kDriveEndpoint) + QStringLiteral("/files/%1?alt=media").arg(remote.id)));
        request.setRawHeader("Authorization", "Bearer " + m_settings.value(QStringLiteral("google/accessToken")).toByteArray());
        QNetworkReply *reply = m_network.get(request);
        connect(reply, &QNetworkReply::finished, this, [this, reply, target, remote, fresh]() {
            reply->deleteLater();
            if (reply->error() != QNetworkReply::NoError) {
                setStatus(networkError(reply));
                setBusy(false);
                return;
            }
            const QByteArray bytes = reply->readAll();
            QSaveFile file(target);
            if (!file.open(QIODevice::WriteOnly) || file.write(bytes) != bytes.size() || !file.commit()) {
                setStatus(QStringLiteral("Не удалось сохранить скачанную базу."));
                setBusy(false);
                return;
            }
            if (!fresh && !m_database->replaceWithDownloaded(target)) {
                setStatus(m_database->lastError());
                setBusy(false);
                return;
            }
            saveBaseline(fresh ? Crypto::sha256File(target) : m_database->localHash(), remote.md5);
            setBusy(false);
            setConflict(false);
            setStatus(fresh ? QStringLiteral("База скачана. Теперь введите общую парольную фразу.")
                            : QStringLiteral("Облачная версия установлена локально."));
            if (fresh)
                emit freshDatabaseDownloaded();
            else
                emit databaseChanged();
        });
    });
}

void DriveSync::downloadFresh()
{
    if (m_busy)
        return;
    if (Database::localDatabaseExists()) {
        setStatus(QStringLiteral("Локальная база уже существует. Используйте обычную синхронизацию."));
        return;
    }
    setBusy(true);
    setStatus(QStringLiteral("Ищу базу MeetUP на Drive…"));
    ensureFolder([this](bool folderOk, const QString &folderId) {
        if (!folderOk) {
            setBusy(false);
            return;
        }
        findFile(folderId, [this](bool fileOk, const RemoteFile &remote) {
            if (!fileOk) {
                setBusy(false);
                return;
            }
            if (remote.id.isEmpty()) {
                setStatus(QStringLiteral("На Drive пока нет базы MeetUP. Создайте локальную базу."));
                setBusy(false);
                return;
            }
            downloadRemote(remote, true);
        });
    });
}

void DriveSync::saveBaseline(const QString &localHash, const QString &remoteMd5)
{
    m_settings.setValue(QStringLiteral("sync/localHash"), localHash);
    m_settings.setValue(QStringLiteral("sync/remoteMd5"), remoteMd5);
}

void DriveSync::resetBaseline()
{
    m_settings.remove(QStringLiteral("sync/localHash"));
    m_settings.remove(QStringLiteral("sync/remoteMd5"));
    setConflict(false);
    setStatus(QString());
}

void DriveSync::signOut()
{
    m_authTimer.stop();
    stopOAuthListener();
    m_settings.remove(QStringLiteral("google/accessToken"));
    m_settings.remove(QStringLiteral("google/refreshToken"));
    m_settings.remove(QStringLiteral("google/expiry"));
    setSignedIn(false);
    setConflict(false);
    setStatus(QStringLiteral("Google отключён. Локальная база сохранена."));
}
