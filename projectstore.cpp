#include "projectstore.h"

#include <QCoreApplication>
#include <QDateTime>
#include <QDebug>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSaveFile>
#include <QStandardPaths>
#include <QStringConverter>
#include <QTextStream>

namespace {

constexpr int kFormatVersion = 1;
constexpr quint32 kBinaryMagic = 0x4C463130; // "LF10" — сигнатура бинарного файла

QString fileError(const QString &path, const QFileDevice &file)
{
    return QStringLiteral("%1: %2").arg(QDir::toNativeSeparators(path), file.errorString());
}

} // namespace

ProjectStore::ProjectStore()
{
    // Кроссплатформенный выбор каталога данных:
    //   1) APP_DATA_DIR — явное переопределение для демонстрации/тестов;
    //   2) QStandardPaths::AppDataLocation — %APPDATA%/SKFU/FileManager на Windows,
    //      ~/.local/share/SKFU/FileManager на Linux;
    //   3) локальный data/ рядом с исполняемым файлом, если стандартный каталог
    //      недоступен (мандатная песочница, права, съёмный носитель);
    //   4) временный каталог — крайний случай, чтобы приложение не падало.
    QString dataDir = qEnvironmentVariable("APP_DATA_DIR");
    if (dataDir.isEmpty())
        dataDir = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);

    bool ready = !dataDir.isEmpty() && QDir().mkpath(dataDir);
    if (!ready) {
        const QString local = QCoreApplication::applicationDirPath() + QStringLiteral("/data");
        if (QDir().mkpath(local)) {
            dataDir = local;
            ready = true;
            qWarning().noquote() << "[DATA] fallback на локальный каталог:"
                                 << QDir::toNativeSeparators(local);
        }
    }
    if (!ready) {
        const QString temporary = QDir::temp().filePath(QStringLiteral("FileManager"));
        if (QDir().mkpath(temporary)) {
            dataDir = temporary;
            ready = true;
            qWarning().noquote() << "[DATA] fallback на временный каталог:"
                                 << QDir::toNativeSeparators(temporary);
        }
    }
    if (!ready) {
        // Даже временный каталог недоступен: работаем с пустым путём, операции
        // сохранения вернут понятную ошибку вместо падения приложения.
        dataDir = QDir::homePath() + QStringLiteral("/.file-manager");
        qWarning().noquote() << "[DATA] не удалось подготовить каталог данных, используется"
                             << QDir::toNativeSeparators(dataDir);
    }
    m_dataDir = dataDir;
}

QString ProjectStore::dataDir() const
{
    return m_dataDir;
}

QString ProjectStore::jsonFile() const
{
    return m_dataDir + QStringLiteral("/project.json");
}

QString ProjectStore::textFile() const
{
    return m_dataDir + QStringLiteral("/notes.txt");
}

QString ProjectStore::binaryFile() const
{
    return m_dataDir + QStringLiteral("/notes.bin");
}

bool ProjectStore::ensureDataDir(QString *error) const
{
    if (QDir().mkpath(m_dataDir))
        return true;
    if (error) {
        *error = QStringLiteral("не удалось создать каталог данных: %1")
                     .arg(QDir::toNativeSeparators(m_dataDir));
    }
    return false;
}

bool ProjectStore::save(const QString &rootPath, const QVector<ProjectNote> &notes,
                        QString *error) const
{
    if (!ensureDataDir(error))
        return false;

    QJsonArray notesArray;
    for (const ProjectNote &note : notes) {
        QJsonObject object;
        object.insert(QStringLiteral("path"), note.path);
        object.insert(QStringLiteral("title"), note.title);
        object.insert(QStringLiteral("addedAt"), note.addedAt);
        notesArray.append(object);
    }

    QJsonObject root;
    root.insert(QStringLiteral("application"), QStringLiteral("FileManager"));
    root.insert(QStringLiteral("version"), kFormatVersion);
    root.insert(QStringLiteral("savedAt"), QDateTime::currentDateTime().toString(Qt::ISODate));
    root.insert(QStringLiteral("rootPath"), rootPath);
    root.insert(QStringLiteral("notes"), notesArray);

    const QByteArray payload = QJsonDocument(root).toJson(QJsonDocument::Indented);

    // QSaveFile пишет во временный файл и подменяет его при commit(): при сбое
    // старый JSON остаётся целым.
    QSaveFile file(jsonFile());
    if (!file.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
        if (error)
            *error = fileError(jsonFile(), file);
        return false;
    }
    if (file.write(payload) != payload.size()) {
        if (error)
            *error = fileError(jsonFile(), file);
        file.cancelWriting();
        return false;
    }
    if (!file.commit()) {
        if (error)
            *error = fileError(jsonFile(), file);
        return false;
    }
    return true;
}

bool ProjectStore::load(QString *rootPath, QVector<ProjectNote> *notes, QString *error) const
{
    QFile file(jsonFile());
    if (!file.exists()) {
        if (error)
            *error = QStringLiteral("файл данных ещё не создан: %1")
                         .arg(QDir::toNativeSeparators(jsonFile()));
        return false;
    }
    if (!file.open(QIODevice::ReadOnly)) {
        if (error)
            *error = fileError(jsonFile(), file);
        return false;
    }

    const QByteArray payload = file.readAll();
    if (payload.trimmed().isEmpty()) {
        if (error)
            *error = QStringLiteral("файл данных пуст: %1")
                         .arg(QDir::toNativeSeparators(jsonFile()));
        return false;
    }

    QJsonParseError parseError;
    const QJsonDocument document = QJsonDocument::fromJson(payload, &parseError);
    if (parseError.error != QJsonParseError::NoError) {
        if (error) {
            *error = QStringLiteral("неверный JSON в позиции %1: %2")
                         .arg(parseError.offset)
                         .arg(parseError.errorString());
        }
        return false;
    }
    if (!document.isObject()) {
        if (error)
            *error = QStringLiteral("корневой элемент JSON — не объект");
        return false;
    }

    const QJsonObject root = document.object();
    const int version = root.value(QStringLiteral("version")).toInt(0);
    if (version < 1 || version > kFormatVersion) {
        if (error) {
            *error = QStringLiteral("неподдерживаемая версия формата: %1 (ожидается %2)")
                         .arg(version)
                         .arg(kFormatVersion);
        }
        return false;
    }

    const QJsonValue notesValue = root.value(QStringLiteral("notes"));
    if (!notesValue.isArray()) {
        if (error)
            *error = QStringLiteral("поле \"notes\" отсутствует или не является массивом");
        return false;
    }

    QVector<ProjectNote> loaded;
    int skipped = 0;
    const QJsonArray array = notesValue.toArray();
    loaded.reserve(array.size());
    for (const QJsonValue &value : array) {
        if (!value.isObject()) {
            ++skipped;
            continue;
        }
        const QJsonObject object = value.toObject();
        const QString path = object.value(QStringLiteral("path")).toString().trimmed();
        if (path.isEmpty()) {
            ++skipped;
            continue;
        }
        ProjectNote note;
        note.path = QDir::fromNativeSeparators(path);
        note.title = object.value(QStringLiteral("title")).toString().trimmed();
        if (note.title.isEmpty())
            note.title = QFileInfo(note.path).fileName();
        note.addedAt = object.value(QStringLiteral("addedAt")).toString();
        loaded.append(note);
    }
    if (skipped > 0) {
        if (error) {
            *error = QStringLiteral("часть записей JSON пропущена: %1").arg(skipped);
        }
    }

    if (rootPath)
        *rootPath = QDir::fromNativeSeparators(root.value(QStringLiteral("rootPath")).toString());
    if (notes)
        *notes = loaded;
    return true;
}

bool ProjectStore::writeTextDemo(const QString &rootPath, const QVector<ProjectNote> &notes,
                                 QString *error) const
{
    if (!ensureDataDir(error))
        return false;

    QFile file(textFile());
    if (!file.open(QIODevice::WriteOnly | QIODevice::Text | QIODevice::Truncate)) {
        if (error)
            *error = fileError(textFile(), file);
        return false;
    }

    QTextStream out(&file);
    out.setEncoding(QStringConverter::Utf8);
    out << QStringLiteral("FileManager: текстовый отчёт (QTextStream)\n");
    out << QStringLiteral("Записан: ")
        << QDateTime::currentDateTime().toString(QStringLiteral("dd.MM.yyyy HH:mm:ss")) << '\n';
    out << QStringLiteral("Корень: ") << (rootPath.isEmpty() ? QStringLiteral("не выбран") : rootPath)
        << '\n';
    out << QStringLiteral("Заметок: ") << notes.size() << '\n';
    for (int i = 0; i < notes.size(); ++i) {
        out << (i + 1) << QStringLiteral(". ") << notes.at(i).path << QStringLiteral(" — ")
            << notes.at(i).title << '\n';
    }
    out.flush();
    if (out.status() != QTextStream::Ok) {
        if (error) {
            *error = QStringLiteral("ошибка записи QTextStream: %1")
                         .arg(QDir::toNativeSeparators(textFile()));
        }
        return false;
    }
    return true;
}

bool ProjectStore::readTextDemo(QString *content, QString *error) const
{
    QFile file(textFile());
    if (!file.exists()) {
        if (error)
            *error = QStringLiteral("текстовый файл ещё не создан: %1")
                         .arg(QDir::toNativeSeparators(textFile()));
        return false;
    }
    if (!file.open(QIODevice::ReadOnly | QIODevice::Text)) {
        if (error)
            *error = fileError(textFile(), file);
        return false;
    }

    QTextStream in(&file);
    in.setEncoding(QStringConverter::Utf8);
    const QString text = in.readAll();
    if (in.status() != QTextStream::Ok) {
        if (error)
            *error = QStringLiteral("ошибка чтения QTextStream: %1")
                         .arg(QDir::toNativeSeparators(textFile()));
        return false;
    }
    if (content)
        *content = text;
    return true;
}

bool ProjectStore::writeBinaryDemo(const QString &rootPath, const QVector<ProjectNote> &notes,
                                   QString *error) const
{
    if (!ensureDataDir(error))
        return false;

    QFile file(binaryFile());
    if (!file.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
        if (error)
            *error = fileError(binaryFile(), file);
        return false;
    }

    QDataStream out(&file);
    out.setVersion(QDataStream::Qt_6_0);
    out << kBinaryMagic;
    out << static_cast<qint32>(kFormatVersion);
    out << rootPath;
    out << static_cast<qint32>(notes.size());
    for (const ProjectNote &note : notes) {
        out << note.path;
        out << note.title;
    }
    if (out.status() != QDataStream::Ok) {
        if (error) {
            *error = QStringLiteral("ошибка записи QDataStream: %1")
                         .arg(QDir::toNativeSeparators(binaryFile()));
        }
        return false;
    }
    return true;
}

bool ProjectStore::readBinaryDemo(QString *content, QString *error) const
{
    QFile file(binaryFile());
    if (!file.exists()) {
        if (error)
            *error = QStringLiteral("бинарный файл ещё не создан: %1")
                         .arg(QDir::toNativeSeparators(binaryFile()));
        return false;
    }
    if (!file.open(QIODevice::ReadOnly)) {
        if (error)
            *error = fileError(binaryFile(), file);
        return false;
    }

    QDataStream in(&file);
    in.setVersion(QDataStream::Qt_6_0);

    quint32 magic = 0;
    qint32 version = 0;
    in >> magic >> version;
    if (in.status() != QDataStream::Ok) {
        if (error)
            *error = QStringLiteral("бинарный файл повреждён: не удалось прочитать заголовок");
        return false;
    }
    if (magic != kBinaryMagic) {
        if (error)
            *error = QStringLiteral("неверная сигнатура бинарного файла: 0x%1")
                         .arg(magic, 8, 16, QLatin1Char('0'));
        return false;
    }
    if (version != kFormatVersion) {
        if (error) {
            *error = QStringLiteral("неподдерживаемая версия бинарного формата: %1").arg(version);
        }
        return false;
    }

    QString rootPath;
    qint32 count = 0;
    in >> rootPath >> count;
    if (in.status() != QDataStream::Ok || count < 0 || count > 100000) {
        if (error)
            *error = QStringLiteral("бинарный файл повреждён: некорректное число записей");
        return false;
    }

    QStringList lines;
    lines << QStringLiteral("Сигнатура: 0x%1, версия формата: %2")
                 .arg(magic, 8, 16, QLatin1Char('0'))
                 .arg(version);
    lines << QStringLiteral("Корень: %1").arg(rootPath.isEmpty() ? QStringLiteral("не выбран") : rootPath);
    lines << QStringLiteral("Заметок: %1").arg(count);
    for (qint32 i = 0; i < count; ++i) {
        QString path;
        QString title;
        in >> path >> title;
        if (in.status() != QDataStream::Ok) {
            if (error)
                *error = QStringLiteral("бинарный файл обрывается на записи %1").arg(i + 1);
            return false;
        }
        lines << QStringLiteral("%1. %2 — %3").arg(i + 1).arg(path, title);
    }

    if (content)
        *content = lines.join(QLatin1Char('\n'));
    return true;
}
