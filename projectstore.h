#ifndef PROJECTSTORE_H
#define PROJECTSTORE_H

#include <QString>
#include <QVector>

// Одна запись проекта: путь, который пользователь добавил в список «заметок».
struct ProjectNote
{
    QString path;
    QString title;
    QString addedAt;
};

// Хранилище данных проекта.
//
// JSON-файл лежит в каталоге QStandardPaths::AppDataLocation: на Windows это
// %APPDATA%/<организация>/<приложение>, на Linux — ~/.local/share/<организация>/<приложение>.
// Там же демонстрируются текстовый (QTextStream) и бинарный (QDataStream) файлы.
class ProjectStore
{
public:
    ProjectStore();

    QString dataDir() const;
    QString jsonFile() const;
    QString textFile() const;
    QString binaryFile() const;

    bool save(const QString &rootPath, const QVector<ProjectNote> &notes, QString *error) const;
    bool load(QString *rootPath, QVector<ProjectNote> *notes, QString *error) const;

    bool writeTextDemo(const QString &rootPath, const QVector<ProjectNote> &notes,
                       QString *error) const;
    bool readTextDemo(QString *content, QString *error) const;
    bool writeBinaryDemo(const QString &rootPath, const QVector<ProjectNote> &notes,
                         QString *error) const;
    bool readBinaryDemo(QString *content, QString *error) const;

private:
    bool ensureDataDir(QString *error) const;

    QString m_dataDir;
};

#endif // PROJECTSTORE_H
