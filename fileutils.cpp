#include "fileutils.h"

#include <QLocale>

namespace {

bool hasAny(QFileDevice::Permissions permissions, QFileDevice::Permission first,
            QFileDevice::Permission second, QFileDevice::Permission third,
            QFileDevice::Permission fourth)
{
    return permissions.testFlag(first) || permissions.testFlag(second)
        || permissions.testFlag(third) || permissions.testFlag(fourth);
}

} // namespace

QString FileUtils::formatSize(qint64 bytes)
{
    if (bytes < 0)
        return QStringLiteral("—");
    const QLocale locale = QLocale::system();
    if (bytes < 1024)
        return QStringLiteral("%1 Б").arg(bytes);
    if (bytes < 1024 * 1024)
        return QStringLiteral("%1 КБ").arg(locale.toString(bytes / 1024.0, 'f', 1));
    if (bytes < 1024LL * 1024 * 1024)
        return QStringLiteral("%1 МБ").arg(locale.toString(bytes / (1024.0 * 1024.0), 'f', 1));
    return QStringLiteral("%1 ГБ").arg(locale.toString(bytes / (1024.0 * 1024.0 * 1024.0), 'f', 2));
}

QString FileUtils::formatDateTime(const QDateTime &dateTime)
{
    if (!dateTime.isValid())
        return QStringLiteral("—");
    return dateTime.toString(QStringLiteral("dd.MM.yyyy HH:mm:ss"));
}

QString FileUtils::permissionsToString(QFileDevice::Permissions permissions)
{
    QStringList names;
    if (hasAny(permissions, QFileDevice::ReadOwner, QFileDevice::ReadUser,
               QFileDevice::ReadGroup, QFileDevice::ReadOther)) {
        names << QStringLiteral("чтение");
    }
    if (hasAny(permissions, QFileDevice::WriteOwner, QFileDevice::WriteUser,
               QFileDevice::WriteGroup, QFileDevice::WriteOther)) {
        names << QStringLiteral("запись");
    }
    if (hasAny(permissions, QFileDevice::ExeOwner, QFileDevice::ExeUser,
               QFileDevice::ExeGroup, QFileDevice::ExeOther)) {
        names << QStringLiteral("исполнение");
    }

    QString symbolic;
    symbolic += (permissions.testFlag(QFileDevice::ReadOwner)) ? QLatin1Char('r') : QLatin1Char('-');
    symbolic += (permissions.testFlag(QFileDevice::WriteOwner)) ? QLatin1Char('w') : QLatin1Char('-');
    symbolic += (permissions.testFlag(QFileDevice::ExeOwner)) ? QLatin1Char('x') : QLatin1Char('-');

    if (names.isEmpty())
        return QStringLiteral("нет прав");
    return QStringLiteral("%1 (%2)").arg(names.join(QStringLiteral(", ")), symbolic);
}

QString FileUtils::typeToString(const QFileInfo &info)
{
    if (info.isSymLink())
        return QStringLiteral("Символическая ссылка");
    if (info.isDir())
        return QStringLiteral("Каталог");
    if (info.isFile()) {
        const QString suffix = info.suffix();
        return suffix.isEmpty() ? QStringLiteral("Файл")
                                : QStringLiteral("Файл (*.%1)").arg(suffix);
    }
    return QStringLiteral("Специальный файл");
}
