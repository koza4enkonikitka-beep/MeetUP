#pragma once

#include "Database.h"

#include <QJsonObject>
#include <QNetworkAccessManager>
#include <QObject>
#include <QSettings>
#include <QTcpServer>
#include <QTimer>

#include <functional>

class QNetworkReply;

class DriveSync : public QObject
{
    Q_OBJECT
    Q_PROPERTY(bool signedIn READ signedIn NOTIFY signedInChanged)
    Q_PROPERTY(bool busy READ busy NOTIFY busyChanged)
    Q_PROPERTY(bool conflict READ conflict NOTIFY conflictChanged)
    Q_PROPERTY(QString status READ status NOTIFY statusChanged)
    Q_PROPERTY(QString clientId READ clientId WRITE setClientId NOTIFY clientIdChanged)
    Q_PROPERTY(QString clientSecret READ clientSecret WRITE setClientSecret NOTIFY clientSecretChanged)
    Q_PROPERTY(QString redirectUri READ redirectUri NOTIFY redirectUriChanged)
    Q_PROPERTY(bool embeddedCredentials READ embeddedCredentials CONSTANT)
public:
    explicit DriveSync(Database *database, QObject *parent = nullptr);

    bool signedIn() const { return m_signedIn; }
    bool busy() const { return m_busy; }
    bool conflict() const { return m_conflict; }
    QString status() const { return m_status; }
    QString clientId() const { return m_clientId; }
    void setClientId(const QString &clientId);
    QString clientSecret() const { return m_clientSecret; }
    void setClientSecret(const QString &clientSecret);
    bool embeddedCredentials() const { return m_embeddedCredentials; }

    Q_INVOKABLE void signIn();
    Q_INVOKABLE void signOut();
    Q_INVOKABLE void sync();
    Q_INVOKABLE void forceUpload();
    Q_INVOKABLE void forceDownload();
    Q_INVOKABLE void downloadFresh();

    void handleOAuthCallback(const QUrl &url);
    void resetBaseline();

signals:
    void signedInChanged();
    void busyChanged();
    void conflictChanged();
    void statusChanged();
    void clientIdChanged();
    void clientSecretChanged();
    void redirectUriChanged();
    void databaseChanged();
    void freshDatabaseDownloaded();

private:
    struct RemoteFile { QString id; QString md5; };
    using BoolCallback = std::function<void(bool)>;
    using JsonCallback = std::function<void(bool, const QJsonObject &)>;
    using FolderCallback = std::function<void(bool, const QString &)>;
    using FileCallback = std::function<void(bool, const RemoteFile &)>;

    void ensureAccessToken(const BoolCallback &callback);
    void exchangeCode(const QString &code);
    void saveTokens(const QJsonObject &json);
    void getJson(const QUrl &url, const JsonCallback &callback);
    void ensureFolder(const FolderCallback &callback);
    void findFile(const QString &folderId, const FileCallback &callback);
    void uploadLocal(const QString &folderId, const QString &remoteId);
    void downloadRemote(const RemoteFile &remote, bool fresh = false);
    void beginSyncOperation(bool forceLocal, bool forceRemote);
    void setBusy(bool busy);
    void setStatus(const QString &status);
    void setConflict(bool conflict);
    void setSignedIn(bool signedIn);
    void saveBaseline(const QString &localHash, const QString &remoteMd5);
    void handleOAuthConnection();
    QString redirectUri() const;
    int startOAuthListener();
    void stopOAuthListener();

    Database *m_database;
    QNetworkAccessManager m_network;
    QSettings m_settings;
    bool m_signedIn = false;
    bool m_busy = false;
    bool m_conflict = false;
    QString m_status;
    QString m_clientId;
    QString m_clientSecret;
    bool m_embeddedCredentials = false;
    QString m_pendingVerifier;
    QString m_pendingState;
    QString m_redirectUri;
    QTcpServer m_oauthServer;
    QTimer m_authTimer;
};
