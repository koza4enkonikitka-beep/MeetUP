#include "Crypto.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QMessageAuthenticationCode>
#include <QRandomGenerator>
#include <QSaveFile>
#include <QUuid>

#include <cstring>

#include <argon2.h>

namespace {

QByteArray base64Url(const QByteArray &value)
{
    return value.toBase64(QByteArray::Base64UrlEncoding | QByteArray::OmitTrailingEquals);
}

bool constantTimeEqual(const QByteArray &left, const QByteArray &right)
{
    if (left.size() != right.size())
        return false;
    unsigned char difference = 0;
    for (int i = 0; i < left.size(); ++i)
        difference |= static_cast<unsigned char>(left.at(i) ^ right.at(i));
    return difference == 0;
}

} // namespace

QByteArray Crypto::randomBytes(int size)
{
    QByteArray result(size, Qt::Uninitialized);
    for (int i = 0; i < size; i += 4) {
        const quint32 value = QRandomGenerator::system()->generate();
        const int count = qMin(4, size - i);
        memcpy(result.data() + i, &value, static_cast<size_t>(count));
    }
    return result;
}

QString Crypto::randomCode(int length)
{
    static const char alphabet[] = "23456789ABCDEFGHJKLMNPQRSTUVWXYZ";
    constexpr int alphabetSize = 32;
    const QByteArray bytes = randomBytes(length);
    QString result;
    result.reserve(length);
    for (int i = 0; i < length; ++i)
        result.append(alphabet[static_cast<unsigned char>(bytes.at(i)) % alphabetSize]);
    return result;
}

bool Crypto::saltForDatabase(const QString &path, QByteArray *salt, QString *error)
{
    if (!salt || !error)
        return false;

    QDir().mkpath(QFileInfo(path).absolutePath());
#ifdef MEETUP_PLAIN_SQLITE
    // Desktop-режим без шифрования: соль не пишем в файл (SQLite сочтёт его
    // повреждённым) — используем фиксированную соль приложения.
    Q_UNUSED(error);
    *salt = QByteArrayLiteral("MeetUP-plain-slt"); // ровно 16 байт
    return true;
#else
    QFile file(path);
    if (!file.exists()) {
        *salt = randomBytes(16);
        return true;
    }

    if (file.size() > 0 && file.size() < 16) {
        *error = QStringLiteral("Файл базы повреждён: отсутствует соль SQLCipher.");
        return false;
    }
    if (!file.open(QIODevice::ReadOnly)) {
        *error = file.errorString();
        return false;
    }
    *salt = file.read(16);
    if (salt->size() != 16) {
        *error = QStringLiteral("Не удалось прочитать соль базы.");
        return false;
    }
    return true;
#endif
}

bool Crypto::deriveDatabaseKey(const QString &passphrase, const QByteArray &salt,
                               QByteArray *key, QString *error)
{
    if (!key || !error)
        return false;
    if (passphrase.size() < 8) {
        *error = QStringLiteral("Парольная фраза должна содержать не менее 8 символов.");
        return false;
    }
    if (salt.size() != 16) {
        *error = QStringLiteral("Некорректный размер соли.");
        return false;
    }

    const QByteArray password = passphrase.toUtf8();
    key->resize(32);
    // 64 MiB, three iterations: Argon2id parameters suitable for a modern phone.
    const int status = argon2id_hash_raw(3, 65536, 1,
                                         password.constData(), static_cast<size_t>(password.size()),
                                         salt.constData(), static_cast<size_t>(salt.size()),
                                         key->data(), static_cast<size_t>(key->size()));
    if (status != ARGON2_OK) {
        key->fill('\0');
        *error = QString::fromLatin1(argon2_error_message(status));
        return false;
    }
    return true;
}

QString Crypto::signedGuestPayload(const QString &guestId, const QByteArray &secret)
{
    const QByteArray body = QByteArrayLiteral("MUP1.") + guestId.toUtf8();
    const QByteArray signature = QMessageAuthenticationCode::hash(
        body, secret, QCryptographicHash::Sha256).left(16);
    return QString::fromLatin1(body + '.' + base64Url(signature));
}

QString Crypto::shortGuestPayload(const QString &guestId, const QByteArray &secret)
{
    static const char alphabet[] = "23456789ABCDEFGHJKLMNPQRSTUVWXYZ";
    const QByteArray body = QByteArrayLiteral("MUP2.") + guestId.toUtf8();
    const QByteArray signature = QMessageAuthenticationCode::hash(
        body, secret, QCryptographicHash::Sha256).left(8);
    QString result;
    result.reserve(8);
    for (const char byte : signature)
        result.append(alphabet[static_cast<unsigned char>(byte) % 32]);
    return result;
}

bool Crypto::verifyGuestPayload(const QString &payload, const QByteArray &secret,
                                QString *guestId)
{
    const QStringList parts = payload.split('.');
    if (parts.size() != 3 || parts.at(0) != QStringLiteral("MUP1"))
        return false;

    const QUuid uuid(parts.at(1));
    if (uuid.isNull())
        return false;
    const QByteArray body = QByteArrayLiteral("MUP1.") + parts.at(1).toUtf8();
    const QByteArray actual = QMessageAuthenticationCode::hash(
        body, secret, QCryptographicHash::Sha256).left(16);
    const QByteArray provided = QByteArray::fromBase64(parts.at(2).toLatin1(),
        QByteArray::Base64UrlEncoding | QByteArray::OmitTrailingEquals);
    if (!constantTimeEqual(actual, provided))
        return false;

    if (guestId)
        *guestId = parts.at(1);
    return true;
}

QString Crypto::sha256File(const QString &path)
{
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly))
        return {};
    QCryptographicHash hash(QCryptographicHash::Sha256);
    if (!hash.addData(&file))
        return {};
    return QString::fromLatin1(hash.result().toHex());
}
