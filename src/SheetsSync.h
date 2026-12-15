#pragma once

#include "Database.h"

#include <QJsonObject>
#include <QNetworkAccessManager>
#include <QObject>
#include <QSettings>
#include <QUrl>
#include <QVariantMap>

class SheetsSync : public QObject
{
    Q_OBJECT
    Q_PROPERTY(bool busy READ busy NOTIFY busyChanged)
    Q_PROPERTY(QString status READ status NOTIFY statusChanged)
    Q_PROPERTY(QString scriptUrl READ scriptUrl WRITE setScriptUrl NOTIFY scriptUrlChanged)
    Q_PROPERTY(QString adminKey READ adminKey WRITE setAdminKey NOTIFY adminKeyChanged)
public:
    explicit SheetsSync(Database *database, QObject *parent = nullptr);

    bool busy() const { return m_busy; }
    QString status() const { return m_status; }
    QString scriptUrl() const { return m_scriptUrl; }
    void setScriptUrl(const QString &url);
    QString adminKey() const { return m_adminKey; }
    void setAdminKey(const QString &key);

    Q_INVOKABLE void sync();
    Q_INVOKABLE void joinAsValidator(const QString &uuid);
    Q_INVOKABLE void validateRemoteQr(const QString &uuid, const QString &payload, bool exitMode);

    void handleOAuthCallback(const QUrl &) {}
    void resetBaseline();

signals:
    void busyChanged();
    void statusChanged();
    void scriptUrlChanged();
    void adminKeyChanged();
    void publicEventLoaded(const QVariantMap &eventData);
    void remoteValidationFinished(const QVariantMap &result);

private:
    void setBusy(bool busy);
    void setStatus(const QString &status);
    void postAction(const QJsonObject &body, std::function<void(bool, const QJsonObject &)> callback);

    Database *m_database;
    QNetworkAccessManager m_network;
    QSettings m_settings;
    bool m_busy = false;
    QString m_status;
    QString m_scriptUrl;
    QString m_adminKey;
};
