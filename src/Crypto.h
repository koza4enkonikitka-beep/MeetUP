#pragma once

#include <QByteArray>
#include <QString>

namespace Crypto {

QByteArray randomBytes(int size);
QString randomCode(int length = 8);
bool saltForDatabase(const QString &path, QByteArray *salt, QString *error);
bool deriveDatabaseKey(const QString &passphrase, const QByteArray &salt,
                       QByteArray *key, QString *error);
QString signedGuestPayload(const QString &guestId, const QByteArray &secret);
QString shortGuestPayload(const QString &guestId, const QByteArray &secret);
bool verifyGuestPayload(const QString &payload, const QByteArray &secret,
                        QString *guestId);
QString sha256File(const QString &path);

} // namespace Crypto
