#pragma once

#include <QByteArray>
#include <QString>

namespace AndroidShare {
bool sharePng(const QString &absolutePath, QString *error = nullptr);
QByteArray readBytes(const QString &source, QString *error = nullptr);
bool writeBytes(const QString &target, const QByteArray &data, QString *error = nullptr);
}

