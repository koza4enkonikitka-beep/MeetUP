#pragma once

#include <QString>

namespace AndroidShare {
bool sharePng(const QString &absolutePath, QString *error = nullptr);
}
