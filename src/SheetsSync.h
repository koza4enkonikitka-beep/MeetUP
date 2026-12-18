#pragma once

#include "Database.h"

#include <QJsonObject>
#include <QNetworkAccessManager>
#include <QObject>
#include <QSettings>
#include <QTcpServer>
#include <QTimer>
#include <QUrl>
#include <QVariantMap>

class SheetsSync : public QObject
{
    Q_OBJECT
    Q_PROPERTY(bool busy READ busy NOTIFY busyChanged)
    Q_PROPERTY(QString status READ status NOTIFY statusChanged)
    Q_PROPERTY(QString scriptUrl READ scriptUrl WRITE setScriptUrl NOTIFY scriptUrlChanged)
    Q_PROPERTY(bool managedScript READ managedScript CONSTANT)
    Q_PROPERTY(bool connected READ connected NOTIFY connectedChanged)
    Q_PROPERTY(QString accountEmail READ accountEmail NOTIFY accountEmailChanged)
    Q_PROPERTY(QString adminKey READ adminKey WRITE setAdminKey NOTIFY adminKeyChanged)
public:
    explicit SheetsSync(Database *database, QObject *parent = nullptr);

    bool busy() const { return m_busy; }
    QString status() const { return m_status; }
    QString scriptUrl() const { return m_scriptUrl; }
    bool managedScript() const { return m_managedScript; }
    bool connected() const { return m_connected; }
    QString accountEmail() const { return m_accountEmail; }
    void setScriptUrl(const QString &url);
    QString adminKey() const { return m_adminKey; }
    void setAdminKey(const QString &key);

    Q_INVOKABLE void sync();
    Q_INVOKABLE void refreshStats();
    Q_INVOKABLE void connectGoogle();
    Q_INVOKABLE void disconnectGoogle();
    Q_INVOKABLE void joinAsValidator(const QString &uuid);
    Q_INVOKABLE void validateRemoteQr(const QString &uuid, const QString &payload, bool exitMode);

    void handleOAuthCallback(const QUrl &url);
    void resetBaseline();

signals:
    void busyChanged();
    void statusChanged();
    void scriptUrlChanged();
    void connectedChanged();
    void accountEmailChanged();
    void adminKeyChanged();
    void publicEventLoaded(const QVariantMap &eventData);
    void remoteValidationFinished(const QVariantMap &result);
    void statsUpdated();

private:
    void setBusy(bool busy);
    void setStatus(const QString &status);
    void setConnected(bool connected);
    void postAction(const QJsonObject &body, std::function<void(bool, const QJsonObject &)> callback);
    void exchangeCode(const QString &code);
    void saveTokens(const QJsonObject &json);
    int startOAuthListener();
    void stopOAuthListener();
    void handleOAuthConnection();

    Database *m_database;
    QNetworkAccessManager m_network;
    QSettings m_settings;
    bool m_busy = false;
    QString m_status;
    QString m_scriptUrl;
    bool m_managedScript = false;
    bool m_connected = false;
    QString m_accountEmail;
    QString m_adminKey;
    QString m_clientId;
    QString m_clientSecret;
    QString m_pendingVerifier;
    QString m_pendingState;
    QString m_redirectUri;
    QTcpServer m_oauthServer;
    QTimer m_authTimer;
};
