#include "AndroidShare.h"

#include <QDesktopServices>
#include <QFile>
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

QByteArray AndroidShare::readBytes(const QString &source, QString *error)
{
    if (!source.startsWith(QStringLiteral("content://"))) {
        const QUrl url(source);
        QFile file(url.isLocalFile() ? url.toLocalFile() : source);
        if (!file.open(QIODevice::ReadOnly)) {
            if (error)
                *error = file.errorString();
            return {};
        }
        return file.readAll();
    }
#ifdef Q_OS_ANDROID
    const QJniObject context = QNativeInterface::QAndroidApplication::context();
    const QJniObject uri = QJniObject::fromString(source);
    const QJniObject result = QJniObject::callStaticObjectMethod(
        "com/meetup/app/ShareUtils", "readBytes",
        "(Landroid/content/Context;Ljava/lang/String;)[B",
        context.object(), uri.object());
    QJniEnvironment environment;
    if (environment->ExceptionCheck()) {
        environment->ExceptionClear();
        if (error)
            *error = QStringLiteral("Android не смог прочитать изображение.");
        return {};
    }
    if (!result.isValid()) {
        if (error)
            *error = QStringLiteral("Android не смог прочитать изображение.");
        return {};
    }
    jbyteArray bytes = static_cast<jbyteArray>(result.object());
    const jsize size = environment->GetArrayLength(bytes);
    QByteArray data(size, Qt::Uninitialized);
    environment->GetByteArrayRegion(bytes, 0, size, reinterpret_cast<jbyte *>(data.data()));
    environment->DeleteLocalRef(bytes);
    return data;
#else
    if (error)
        *error = QStringLiteral("Этот адрес изображения не поддерживается.");
    return {};
#endif
}

bool AndroidShare::writeBytes(const QString &target, const QByteArray &data, QString *error)
{
    if (!target.startsWith(QStringLiteral("content://"))) {
        const QUrl url(target);
        const QString path = url.isLocalFile() ? url.toLocalFile() : target;
        QFile file(path);
        if (!file.open(QIODevice::WriteOnly)) {
            if (error)
                *error = file.errorString();
            return false;
        }
        if (file.write(data) != data.size()) {
            if (error)
                *error = file.errorString();
            return false;
        }
        return true;
    }
#ifdef Q_OS_ANDROID
    const QJniObject context = QNativeInterface::QAndroidApplication::context();
    const QJniObject uri = QJniObject::fromString(target);
    QJniEnvironment environment;
    jbyteArray bytes = environment->NewByteArray(data.size());
    if (!bytes) {
        if (error)
            *error = QStringLiteral("Не удалось подготовить PNG для сохранения.");
        return false;
    }
    environment->SetByteArrayRegion(bytes, 0, data.size(),
        reinterpret_cast<const jbyte *>(data.constData()));
    const jboolean written = QJniObject::callStaticMethod<jboolean>(
        "com/meetup/app/ShareUtils", "writeBytes",
        "(Landroid/content/Context;Ljava/lang/String;[B)Z",
        context.object(), uri.object(), bytes);
    environment->DeleteLocalRef(bytes);
    if (environment->ExceptionCheck()) {
        environment->ExceptionClear();
        if (error)
            *error = QStringLiteral("Android не смог сохранить PNG.");
        return false;
    }
    if (!written && error)
        *error = QStringLiteral("Android не смог записать PNG.");
    return written;
#else
    if (error)
        *error = QStringLiteral("Этот адрес файла не поддерживается.");
    return false;
#endif
}
