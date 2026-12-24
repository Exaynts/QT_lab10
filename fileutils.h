#ifndef FILEUTILS_H
#define FILEUTILS_H

#include <QDateTime>
#include <QFileDevice>
#include <QFileInfo>
#include <QString>

// Вспомогательные функции форматирования метаинформации QFileInfo.
namespace FileUtils {

QString formatSize(qint64 bytes);
QString formatDateTime(const QDateTime &dateTime);
QString permissionsToString(QFileDevice::Permissions permissions);
QString typeToString(const QFileInfo &info);

} // namespace FileUtils

#endif // FILEUTILS_H
