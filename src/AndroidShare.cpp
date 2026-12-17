#include "AndroidShare.h"

#include <QDesktopServices>
#include <QFileInfo>
#include <QUrl>

#ifdef Q_OS_ANDROID
#include <QJniEnvironment>
#include <QJniObject>
#include <QtCore/qcoreapplication_platform.h>
#endif

bool AndroidShare::sharePng(const QString &absolutePath, QString *error)
{
    if (!QFileInfo::exists(absolutePath)) {
        if (error)
            *error = QStringLiteral("Файл билета не найден.");
        return false;
    }
#ifdef Q_OS_ANDROID
    const QJniObject context = QNativeInterface::QAndroidApplication::context();
    const QJniObject path = QJniObject::fromString(absolutePath);
    QJniObject::callStaticMethod<void>("com/meetup/app/ShareUtils", "share",
        "(Landroid/content/Context;Ljava/lang/String;)V",
        context.object(), path.object());
    QJniEnvironment environment;
    if (environment->ExceptionCheck()) {
        environment->ExceptionDescribe();
        environment->ExceptionClear();
        if (error)
            *error = QStringLiteral("Android не смог открыть меню отправки.");
        return false;
    }
    return true;
#else
    return QDesktopServices::openUrl(QUrl::fromLocalFile(absolutePath));
#endif
}
