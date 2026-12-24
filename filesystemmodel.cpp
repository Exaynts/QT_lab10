#include "filesystemmodel.h"

#include "fileutils.h"

#include <QFileInfo>

FileSystemModel::FileSystemModel(QObject *parent)
    : QFileSystemModel(parent)
{
}

QVariant FileSystemModel::headerData(int section, Qt::Orientation orientation, int role) const
{
    if (orientation == Qt::Horizontal && role == Qt::DisplayRole) {
        switch (section) {
        case 0:
            return QStringLiteral("Имя");
        case 1:
            return QStringLiteral("Размер");
        case 2:
            return QStringLiteral("Тип");
        case 3:
            return QStringLiteral("Дата изменения");
        default:
            break;
        }
    }
    return QFileSystemModel::headerData(section, orientation, role);
}

QVariant FileSystemModel::data(const QModelIndex &index, int role) const
{
    if (index.column() == 2 && role == Qt::DisplayRole) {
        const QFileInfo info = fileInfo(index);
        if (info.exists())
            return FileUtils::typeToString(info);
    }
    return QFileSystemModel::data(index, role);
}
