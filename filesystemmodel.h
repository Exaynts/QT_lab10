#ifndef FILESYSTEMMODEL_H
#define FILESYSTEMMODEL_H

#include <QFileSystemModel>

// QFileSystemModel с русскими заголовками колонок и русским описанием типа.
// Данные (имя, размер, дата) по-прежнему берутся из модели Qt.
class FileSystemModel : public QFileSystemModel
{
public:
    explicit FileSystemModel(QObject *parent = nullptr);

    QVariant headerData(int section, Qt::Orientation orientation, int role) const override;
    QVariant data(const QModelIndex &index, int role) const override;
};

#endif // FILESYSTEMMODEL_H
