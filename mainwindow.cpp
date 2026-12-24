#include "mainwindow.h"

#include "filesystemmodel.h"
#include "fileutils.h"

#include <QAction>
#include <QClipboard>
#include <QCloseEvent>
#include <QColor>
#include <QDateTime>
#include <QDebug>
#include <QDialog>
#include <QDir>
#include <QFile>
#include <QFileDialog>
#include <QFileInfo>
#include <QFileSystemModel>
#include <QFileSystemWatcher>
#include <QFontDatabase>
#include <QFormLayout>
#include <QGroupBox>
#include <QGuiApplication>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QInputDialog>
#include <QItemSelectionModel>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QListWidgetItem>
#include <QMenu>
#include <QMessageBox>
#include <QPalette>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QSplitter>
#include <QStandardPaths>
#include <QTabWidget>
#include <QTreeView>
#include <QVBoxLayout>

MainWindow::MainWindow(QWidget *parent)
    : QWidget(parent)
    , m_model(nullptr)
    , m_watcher(nullptr)
    , m_tree(nullptr)
    , m_rootEdit(nullptr)
    , m_tabs(nullptr)
    , m_metaName(nullptr)
    , m_metaType(nullptr)
    , m_metaSize(nullptr)
    , m_metaDate(nullptr)
    , m_metaPerms(nullptr)
    , m_metaPath(nullptr)
    , m_notesList(nullptr)
    , m_storeLabel(nullptr)
    , m_ioLabel(nullptr)
    , m_ioPreview(nullptr)
    , m_log(nullptr)
    , m_status(nullptr)
    , m_actCopy(nullptr)
    , m_actRename(nullptr)
    , m_actDelete(nullptr)
    , m_actAddNote(nullptr)
    , m_popupMenu(nullptr)
{
    setupUi();
    setupActions();

    m_watcher = new QFileSystemWatcher(this);
    connect(m_watcher, &QFileSystemWatcher::fileChanged, this, &MainWindow::onWatchedFileChanged);

    log(QStringLiteral("[INIT] каталог данных QStandardPaths::AppDataLocation: %1")
            .arg(QDir::toNativeSeparators(m_store.dataDir())));

    // Загрузка данных проекта при старте: JSON из AppDataLocation.
    QString error;
    if (loadProject(&error)) {
        log(QStringLiteral("[LOAD] данные проекта загружены: %1 (заметок: %2)")
                .arg(QDir::toNativeSeparators(m_store.jsonFile()))
                .arg(m_notes.size()));
        if (!error.isEmpty())
            log(QStringLiteral("[LOAD] предупреждение: %1").arg(error));
    } else {
        log(QStringLiteral("[LOAD] %1").arg(error));
    }

    if (m_rootPath.isEmpty()) {
        QString documents = QStandardPaths::writableLocation(QStandardPaths::DocumentsLocation);
        if (documents.isEmpty())
            documents = QDir::homePath();
        setRootPath(documents);
        log(QStringLiteral("[INIT] корень по умолчанию: %1")
                .arg(QDir::toNativeSeparators(documents)));
    }
    log(QStringLiteral("[INIT] готово: выберите файл в дереве слева"));
    m_status->setText(QStringLiteral("Готово"));
}

MainWindow::~MainWindow()
{
    if (m_popupMenu) {
        m_popupMenu->close();
        delete m_popupMenu;
        m_popupMenu = nullptr;
    }
    qDebug() << "[DESTROY] MainWindow";
}

void MainWindow::setupUi()
{
    setWindowTitle(QStringLiteral("Файловый менеджер — QFileSystemModel, JSON, потоки"));
    resize(1280, 860);

    auto *root = new QVBoxLayout(this);
    root->setContentsMargins(12, 12, 12, 12);
    root->setSpacing(8);

    auto *title = new QLabel(
        QStringLiteral("<b>Файловый менеджер</b>: дерево каталогов, метаинформация QFileInfo, "
                       "JSON в AppDataLocation, QTextStream и QDataStream"),
        this);
    title->setWordWrap(true);
    root->addWidget(title);

    auto *rootRow = new QHBoxLayout();
    rootRow->addWidget(new QLabel(QStringLiteral("Корень:"), this));
    m_rootEdit = new QLineEdit(this);
    m_rootEdit->setObjectName(QStringLiteral("rootEdit"));
    m_rootEdit->setReadOnly(true);
    m_rootEdit->setPlaceholderText(QStringLiteral("каталог не выбран"));
    auto *chooseBtn = new QPushButton(QStringLiteral("Выбрать папку…"), this);
    chooseBtn->setObjectName(QStringLiteral("btnChooseRoot"));
    rootRow->addWidget(m_rootEdit, 1);
    rootRow->addWidget(chooseBtn);
    root->addLayout(rootRow);

    auto *buttonRow = new QHBoxLayout();
    auto *saveBtn = new QPushButton(QStringLiteral("Сохранить"), this);
    saveBtn->setObjectName(QStringLiteral("btnSave"));
    auto *loadBtn = new QPushButton(QStringLiteral("Загрузить"), this);
    loadBtn->setObjectName(QStringLiteral("btnLoad"));
    buttonRow->addWidget(saveBtn);
    buttonRow->addWidget(loadBtn);
    buttonRow->addStretch();
    root->addLayout(buttonRow);

    m_model = new FileSystemModel(this);
    m_model->setFilter(QDir::AllEntries | QDir::NoDotAndDotDot);
    m_model->setReadOnly(false);

    auto *splitter = new QSplitter(Qt::Horizontal, this);
    splitter->setChildrenCollapsible(false);

    m_tree = new QTreeView(splitter);
    m_tree->setObjectName(QStringLiteral("treeView"));
    m_tree->setModel(m_model);
    m_tree->setSelectionMode(QAbstractItemView::SingleSelection);
    m_tree->setSelectionBehavior(QAbstractItemView::SelectRows);
    m_tree->setAlternatingRowColors(true);
    m_tree->setSortingEnabled(true);
    m_tree->sortByColumn(0, Qt::AscendingOrder);
    m_tree->setContextMenuPolicy(Qt::CustomContextMenu);
    m_tree->header()->setStretchLastSection(false);
    m_tree->header()->setSectionResizeMode(0, QHeaderView::Stretch);
    m_tree->header()->setSectionResizeMode(1, QHeaderView::ResizeToContents);
    m_tree->header()->setSectionResizeMode(2, QHeaderView::ResizeToContents);
    m_tree->header()->setSectionResizeMode(3, QHeaderView::ResizeToContents);

    // В тёмной теме неактивная строка почти не видна: задаём явный цвет выделения.
    QPalette selectionPalette = m_tree->palette();
    selectionPalette.setColor(QPalette::Active, QPalette::Highlight, QColor(0x2d, 0x6c, 0xb8));
    selectionPalette.setColor(QPalette::Inactive, QPalette::Highlight, QColor(0x2d, 0x6c, 0xb8));
    selectionPalette.setColor(QPalette::Active, QPalette::HighlightedText, Qt::white);
    selectionPalette.setColor(QPalette::Inactive, QPalette::HighlightedText, Qt::white);
    m_tree->setPalette(selectionPalette);
    m_tree->setStyleSheet(QStringLiteral(
        "QTreeView::item:selected { background-color: #2d6cb8; color: white; }"));
    splitter->addWidget(m_tree);

    m_tabs = new QTabWidget(splitter);
    m_tabs->setObjectName(QStringLiteral("tabs"));

    // --- Вкладка «Метаинформация» -----------------------------------------
    auto *metaTab = new QWidget(m_tabs);
    auto *metaLayout = new QVBoxLayout(metaTab);
    auto *metaForm = new QFormLayout();
    metaForm->setLabelAlignment(Qt::AlignRight | Qt::AlignTop);

    auto makeValueLabel = [metaTab]() {
        auto *label = new QLabel(QStringLiteral("—"), metaTab);
        label->setTextInteractionFlags(Qt::TextSelectableByMouse);
        label->setWordWrap(true);
        return label;
    };
    m_metaName = makeValueLabel();
    m_metaType = makeValueLabel();
    m_metaSize = makeValueLabel();
    m_metaDate = makeValueLabel();
    m_metaPerms = makeValueLabel();
    m_metaPath = makeValueLabel();
    metaForm->addRow(QStringLiteral("Имя:"), m_metaName);
    metaForm->addRow(QStringLiteral("Тип:"), m_metaType);
    metaForm->addRow(QStringLiteral("Размер:"), m_metaSize);
    metaForm->addRow(QStringLiteral("Изменён:"), m_metaDate);
    metaForm->addRow(QStringLiteral("Права:"), m_metaPerms);
    metaForm->addRow(QStringLiteral("Путь:"), m_metaPath);
    metaLayout->addLayout(metaForm);

    auto *metaHint = new QLabel(
        QStringLiteral("Сведения получены через QFileInfo и обновляются при выборе файла; "
                       "QFileSystemWatcher следит за изменениями выбранного файла."),
        metaTab);
    metaHint->setWordWrap(true);
    metaHint->setEnabled(false);
    metaLayout->addWidget(metaHint);

    auto *addNoteBtn = new QPushButton(QStringLiteral("Добавить в заметки"), metaTab);
    addNoteBtn->setObjectName(QStringLiteral("btnAddNote"));
    metaLayout->addWidget(addNoteBtn);
    metaLayout->addStretch();
    m_tabs->addTab(metaTab, QStringLiteral("Метаинформация"));

    // --- Вкладка «Заметки проекта» ----------------------------------------
    auto *notesTab = new QWidget(m_tabs);
    auto *notesLayout = new QVBoxLayout(notesTab);
    m_notesList = new QListWidget(notesTab);
    m_notesList->setObjectName(QStringLiteral("notesList"));
    m_notesList->setAlternatingRowColors(true);
    m_notesList->setSelectionMode(QAbstractItemView::SingleSelection);
    m_notesList->setPalette(selectionPalette);
    m_notesList->setStyleSheet(QStringLiteral(
        "QListWidget::item:selected { background-color: #2d6cb8; color: white; }"));
    notesLayout->addWidget(m_notesList, 1);

    auto *notesButtons = new QHBoxLayout();
    auto *removeNoteBtn = new QPushButton(QStringLiteral("Удалить заметку"), notesTab);
    removeNoteBtn->setObjectName(QStringLiteral("btnRemoveNote"));
    notesButtons->addWidget(removeNoteBtn);
    notesButtons->addStretch();
    notesLayout->addLayout(notesButtons);

    auto *notesHint = new QLabel(
        QStringLiteral("Список «заметок» — это данные сквозного проекта. Двойной щелчок "
                       "показывает путь в дереве. Список сохраняется в JSON при закрытии окна "
                       "и загружается при старте."),
        notesTab);
    notesHint->setWordWrap(true);
    notesHint->setEnabled(false);
    notesLayout->addWidget(notesHint);

    m_storeLabel = new QLabel(notesTab);
    m_storeLabel->setObjectName(QStringLiteral("storeLabel"));
    m_storeLabel->setWordWrap(true);
    notesLayout->addWidget(m_storeLabel);
    m_tabs->addTab(notesTab, QStringLiteral("Заметки проекта"));

    // --- Вкладка «Потоки ввода-вывода» ------------------------------------
    auto *ioTab = new QWidget(m_tabs);
    auto *ioLayout = new QVBoxLayout(ioTab);
    m_ioLabel = new QLabel(ioTab);
    m_ioLabel->setObjectName(QStringLiteral("ioLabel"));
    m_ioLabel->setWordWrap(true);
    m_ioLabel->setText(QStringLiteral("Каталог данных: %1\nТекстовый файл: %2\nБинарный файл: %3")
                           .arg(QDir::toNativeSeparators(m_store.dataDir()),
                                QDir::toNativeSeparators(m_store.textFile()),
                                QDir::toNativeSeparators(m_store.binaryFile())));
    ioLayout->addWidget(m_ioLabel);

    auto *textGroup = new QGroupBox(QStringLiteral("QTextStream — текстовый файл UTF-8"), ioTab);
    auto *textButtons = new QHBoxLayout(textGroup);
    auto *writeTextBtn = new QPushButton(QStringLiteral("Записать текст"), textGroup);
    writeTextBtn->setObjectName(QStringLiteral("btnWriteText"));
    auto *readTextBtn = new QPushButton(QStringLiteral("Прочитать текст"), textGroup);
    readTextBtn->setObjectName(QStringLiteral("btnReadText"));
    textButtons->addWidget(writeTextBtn);
    textButtons->addWidget(readTextBtn);
    textButtons->addStretch();
    ioLayout->addWidget(textGroup);

    auto *binaryGroup = new QGroupBox(
        QStringLiteral("QDataStream — бинарный файл (сигнатура LF10, версия 1)"), ioTab);
    auto *binaryButtons = new QHBoxLayout(binaryGroup);
    auto *writeBinaryBtn = new QPushButton(QStringLiteral("Записать бинарный"), binaryGroup);
    writeBinaryBtn->setObjectName(QStringLiteral("btnWriteBinary"));
    auto *readBinaryBtn = new QPushButton(QStringLiteral("Прочитать бинарный"), binaryGroup);
    readBinaryBtn->setObjectName(QStringLiteral("btnReadBinary"));
    binaryButtons->addWidget(writeBinaryBtn);
    binaryButtons->addWidget(readBinaryBtn);
    binaryButtons->addStretch();
    ioLayout->addWidget(binaryGroup);

    m_ioPreview = new QPlainTextEdit(ioTab);
    m_ioPreview->setObjectName(QStringLiteral("ioPreview"));
    m_ioPreview->setReadOnly(true);
    m_ioPreview->setFont(QFontDatabase::systemFont(QFontDatabase::FixedFont));
    ioLayout->addWidget(m_ioPreview, 1);
    m_tabs->addTab(ioTab, QStringLiteral("Потоки ввода-вывода"));

    splitter->addWidget(m_tabs);
    splitter->setStretchFactor(0, 3);
    splitter->setStretchFactor(1, 2);
    root->addWidget(splitter, 1);

    m_log = new QPlainTextEdit(this);
    m_log->setObjectName(QStringLiteral("logView"));
    m_log->setReadOnly(true);
    m_log->setMaximumBlockCount(1000);
    m_log->setMaximumHeight(140);
    root->addWidget(m_log);

    m_status = new QLabel(this);
    m_status->setObjectName(QStringLiteral("statusLabel"));
    m_status->setWordWrap(true);
    root->addWidget(m_status);

    connect(chooseBtn, &QPushButton::clicked, this, &MainWindow::chooseRoot);
    connect(saveBtn, &QPushButton::clicked, this, &MainWindow::saveProjectClicked);
    connect(loadBtn, &QPushButton::clicked, this, &MainWindow::loadProjectClicked);
    connect(addNoteBtn, &QPushButton::clicked, this, &MainWindow::addSelectedNote);
    connect(removeNoteBtn, &QPushButton::clicked, this, &MainWindow::removeSelectedNote);
    connect(writeTextBtn, &QPushButton::clicked, this, &MainWindow::writeTextDemo);
    connect(readTextBtn, &QPushButton::clicked, this, &MainWindow::readTextDemo);
    connect(writeBinaryBtn, &QPushButton::clicked, this, &MainWindow::writeBinaryDemo);
    connect(readBinaryBtn, &QPushButton::clicked, this, &MainWindow::readBinaryDemo);
    connect(m_tree, &QTreeView::customContextMenuRequested,
            this, [this](const QPoint &pos) {
                const QModelIndex index = m_tree->indexAt(pos);
                if (index.isValid())
                    m_tree->setCurrentIndex(index);
                QMenu *menu = createContextMenu();
                menu->exec(m_tree->viewport()->mapToGlobal(pos));
                menu->deleteLater();
            });
    connect(m_tree->selectionModel(), &QItemSelectionModel::currentChanged,
            this, &MainWindow::onSelectionChanged);
    connect(m_notesList, &QListWidget::itemDoubleClicked,
            this, &MainWindow::onNoteActivated);

    refreshNotesList();
}

void MainWindow::setupActions()
{
    m_actCopy = new QAction(QStringLiteral("Копировать путь"), this);
    m_actCopy->setObjectName(QStringLiteral("actCopy"));
    connect(m_actCopy, &QAction::triggered, this, &MainWindow::copySelectedPath);

    m_actRename = new QAction(QStringLiteral("Переименовать…"), this);
    m_actRename->setObjectName(QStringLiteral("actRename"));
    connect(m_actRename, &QAction::triggered, this, &MainWindow::renameSelected);

    m_actDelete = new QAction(QStringLiteral("Удалить…"), this);
    m_actDelete->setObjectName(QStringLiteral("actDelete"));
    connect(m_actDelete, &QAction::triggered, this, &MainWindow::deleteSelected);

    m_actAddNote = new QAction(QStringLiteral("Добавить в заметки"), this);
    m_actAddNote->setObjectName(QStringLiteral("actAddNote"));
    connect(m_actAddNote, &QAction::triggered, this, &MainWindow::addSelectedNote);
}

QMenu *MainWindow::createContextMenu()
{
    auto *menu = new QMenu(this);
    const bool hasSelection = !selectedPath().isEmpty();
    m_actCopy->setEnabled(hasSelection);
    m_actRename->setEnabled(hasSelection);
    m_actDelete->setEnabled(hasSelection);
    m_actAddNote->setEnabled(hasSelection);
    menu->addAction(m_actCopy);
    menu->addAction(m_actRename);
    menu->addAction(m_actDelete);
    menu->addSeparator();
    menu->addAction(m_actAddNote);
    return menu;
}

void MainWindow::log(const QString &line)
{
    if (m_log)
        m_log->appendPlainText(line);
    qDebug().noquote() << line;
    if (m_status)
        m_status->setText(line);
}

void MainWindow::showWarning(const QString &title, const QString &text)
{
    QMessageBox box(this);
    box.setIcon(QMessageBox::Warning);
    box.setWindowTitle(title);
    box.setText(text);
    box.addButton(QStringLiteral("Закрыть"), QMessageBox::AcceptRole);
    box.exec();
}

void MainWindow::onSelectionChanged(const QModelIndex &current, const QModelIndex &previous)
{
    Q_UNUSED(previous)
    if (!current.isValid()) {
        updateMeta(QString());
        return;
    }
    updateMeta(m_model->filePath(current));
}

void MainWindow::updateMeta(const QString &path)
{
    if (m_watcher && !m_watchedPath.isEmpty()) {
        m_watcher->removePath(m_watchedPath);
        m_watchedPath.clear();
    }

    if (path.isEmpty()) {
        for (QLabel *label : {m_metaName, m_metaType, m_metaSize, m_metaDate, m_metaPerms, m_metaPath})
            label->setText(QStringLiteral("—"));
        return;
    }

    const QFileInfo info(path);
    m_metaName->setText(info.fileName().isEmpty() ? QDir::toNativeSeparators(info.absoluteFilePath())
                                                  : info.fileName());
    m_metaType->setText(FileUtils::typeToString(info));
    if (info.isDir())
        m_metaSize->setText(QStringLiteral("— (каталог)"));
    else
        m_metaSize->setText(QStringLiteral("%1 (%2 байт)")
                                .arg(FileUtils::formatSize(info.size()))
                                .arg(info.size()));

    m_metaDate->setText(FileUtils::formatDateTime(info.lastModified()));

    QStringList access;
    if (info.isReadable())
        access << QStringLiteral("чтение");
    if (info.isWritable())
        access << QStringLiteral("запись");
    const QString effective = access.isEmpty() ? QStringLiteral("нет") : access.join(QStringLiteral(", "));
    m_metaPerms->setText(QStringLiteral("%1; доступ: %2")
                             .arg(FileUtils::permissionsToString(info.permissions()), effective));
    m_metaPath->setText(QDir::toNativeSeparators(info.absoluteFilePath()));

    // QFileSystemWatcher: следим за выбранным файлом, чтобы обновлять метаданные.
    if (m_watcher && info.isFile() && info.exists() && m_watcher->addPath(path))
        m_watchedPath = path;
}

void MainWindow::onWatchedFileChanged(const QString &path)
{
    if (path != m_watchedPath)
        return;
    log(QStringLiteral("[WATCH] файл изменился на диске: %1")
            .arg(QDir::toNativeSeparators(path)));
    updateMeta(path);
}

void MainWindow::setRootPath(const QString &path)
{
    const QFileInfo info(path);
    if (!info.exists() || !info.isDir()) {
        const QString message = QStringLiteral("Каталог не найден: %1")
                                    .arg(QDir::toNativeSeparators(path));
        log(QStringLiteral("[ERROR] %1").arg(message));
        m_status->setText(message);
        return;
    }

    m_rootPath = info.absoluteFilePath();
    m_rootEdit->setText(QDir::toNativeSeparators(m_rootPath));
    const QModelIndex index = m_model->setRootPath(m_rootPath);
    m_tree->setRootIndex(index);
    updateMeta(QString());
    log(QStringLiteral("[ROOT] корень дерева: %1").arg(QDir::toNativeSeparators(m_rootPath)));
}

void MainWindow::chooseRoot()
{
    const QString directory = QFileDialog::getExistingDirectory(
        this, QStringLiteral("Выбрать корневой каталог"),
        m_rootPath.isEmpty() ? QDir::homePath() : m_rootPath);
    if (!directory.isEmpty())
        setRootPath(directory);
}

QString MainWindow::selectedPath() const
{
    const QModelIndex index = m_tree->currentIndex();
    if (!index.isValid())
        return QString();
    return m_model->filePath(index);
}

void MainWindow::selectPath(const QString &path)
{
    const QModelIndex index = m_model->index(path);
    if (!index.isValid()) {
        log(QStringLiteral("[ERROR] путь отсутствует в модели: %1")
                .arg(QDir::toNativeSeparators(path)));
        return;
    }
    m_tree->setCurrentIndex(index);
    m_tree->scrollTo(index);
    m_tree->setFocus();
    updateMeta(path);
}

void MainWindow::copySelectedPath()
{
    const QString path = selectedPath();
    if (path.isEmpty()) {
        log(QStringLiteral("[COPY] файл не выбран"));
        return;
    }
    const QString native = QDir::toNativeSeparators(path);
    QGuiApplication::clipboard()->setText(native);
    log(QStringLiteral("[COPY] путь скопирован в буфер обмена: %1").arg(native));
}

void MainWindow::renameSelected()
{
    const QString path = selectedPath();
    if (path.isEmpty()) {
        log(QStringLiteral("[RENAME] файл не выбран"));
        return;
    }
    const QFileInfo info(path);
    QInputDialog dialog(this);
    dialog.setWindowTitle(QStringLiteral("Переименование"));
    dialog.setLabelText(QStringLiteral("Новое имя для «%1»:").arg(info.fileName()));
    dialog.setTextValue(info.fileName());
    dialog.setOkButtonText(QStringLiteral("Переименовать"));
    dialog.setCancelButtonText(QStringLiteral("Отмена"));
    dialog.resize(480, dialog.sizeHint().height());
    if (dialog.exec() != QDialog::Accepted)
        return;

    const QString trimmed = dialog.textValue().trimmed();
    if (trimmed.isEmpty() || trimmed == info.fileName())
        return;
    if (trimmed.contains(QLatin1Char('/')) || trimmed.contains(QLatin1Char('\\'))) {
        const QString message = QStringLiteral("Имя не должно содержать разделители пути.");
        log(QStringLiteral("[ERROR] %1").arg(message));
        showWarning(QStringLiteral("Ошибка переименования"), message);
        return;
    }

    const QString target = info.absolutePath() + QLatin1Char('/') + trimmed;
    if (QFileInfo::exists(target)) {
        const QString message = QStringLiteral("Объект с именем «%1» уже существует.").arg(trimmed);
        log(QStringLiteral("[ERROR] %1").arg(message));
        showWarning(QStringLiteral("Ошибка переименования"), message);
        return;
    }

    if (!QDir(info.absolutePath()).rename(info.fileName(), trimmed)) {
        const QString message =
            QStringLiteral("Не удалось переименовать «%1».\n"
                           "Проверьте права доступа и не занят ли файл другой программой.")
                .arg(info.fileName());
        log(QStringLiteral("[ERROR] %1").arg(message));
        showWarning(QStringLiteral("Ошибка переименования"), message);
        return;
    }

    log(QStringLiteral("[RENAME] %1 → %2")
            .arg(QDir::toNativeSeparators(path), QDir::toNativeSeparators(target)));
    if (path == m_rootPath)
        setRootPath(target);
    else
        selectPath(target);
}

void MainWindow::deleteSelected()
{
    const QString path = selectedPath();
    if (path.isEmpty()) {
        log(QStringLiteral("[DELETE] файл не выбран"));
        return;
    }
    if (path == m_rootPath) {
        const QString message = QStringLiteral("Нельзя удалить корневой каталог дерева.");
        log(QStringLiteral("[ERROR] %1").arg(message));
        showWarning(QStringLiteral("Удаление"), message);
        return;
    }

    const QFileInfo info(path);
    QString question = QStringLiteral("Удалить «%1»?").arg(info.fileName());
    if (info.isDir())
        question += QStringLiteral("\nКаталог будет удалён со всем содержимым.");

    QMessageBox box(this);
    box.setIcon(QMessageBox::Question);
    box.setWindowTitle(QStringLiteral("Подтверждение удаления"));
    box.setText(question);
    QPushButton *removeButton =
        box.addButton(QStringLiteral("Удалить"), QMessageBox::DestructiveRole);
    QPushButton *cancelButton =
        box.addButton(QStringLiteral("Отмена"), QMessageBox::RejectRole);
    box.setDefaultButton(cancelButton);
    box.setEscapeButton(cancelButton);
    box.exec();
    if (box.clickedButton() != removeButton) {
        log(QStringLiteral("[DELETE] удаление отменено: %1")
                .arg(QDir::toNativeSeparators(path)));
        return;
    }

    const bool removed = info.isDir() ? QDir(path).removeRecursively() : QFile::remove(path);
    if (!removed) {
        const QString message =
            QStringLiteral("Не удалось удалить «%1».\n"
                           "Возможные причины: нет прав, файл занят другой программой, "
                           "диск защищён от записи.")
                .arg(info.fileName());
        log(QStringLiteral("[ERROR] %1").arg(message));
        showWarning(QStringLiteral("Ошибка удаления"), message);
        return;
    }
    log(QStringLiteral("[DELETE] удалён: %1").arg(QDir::toNativeSeparators(path)));
    updateMeta(QString());
}

void MainWindow::addSelectedNote()
{
    addNoteInternal(selectedPath());
}

void MainWindow::addNoteInternal(const QString &path)
{
    if (path.isEmpty()) {
        log(QStringLiteral("[NOTES] путь не выбран"));
        return;
    }
    for (const ProjectNote &note : m_notes) {
        if (note.path == path) {
            log(QStringLiteral("[NOTES] путь уже есть в списке: %1")
                    .arg(QDir::toNativeSeparators(path)));
            return;
        }
    }
    ProjectNote note;
    note.path = path;
    note.title = QFileInfo(path).fileName();
    if (note.title.isEmpty())
        note.title = QDir::toNativeSeparators(path);
    note.addedAt = QDateTime::currentDateTime().toString(Qt::ISODate);
    m_notes.append(note);
    refreshNotesList();
    m_notesList->setCurrentRow(m_notes.size() - 1);
    log(QStringLiteral("[NOTES] добавлена заметка: %1 (всего: %2)")
            .arg(QDir::toNativeSeparators(path))
            .arg(m_notes.size()));
}

void MainWindow::removeSelectedNote()
{
    const int row = m_notesList->currentRow();
    if (row < 0 || row >= m_notes.size()) {
        log(QStringLiteral("[NOTES] заметка не выбрана"));
        return;
    }
    const QString path = m_notes.at(row).path;
    m_notes.removeAt(row);
    refreshNotesList();
    log(QStringLiteral("[NOTES] заметка удалена: %1 (осталось: %2)")
            .arg(QDir::toNativeSeparators(path))
            .arg(m_notes.size()));
}

void MainWindow::onNoteActivated(QListWidgetItem *item)
{
    if (!item)
        return;
    const QString path = item->data(Qt::UserRole).toString();
    selectPath(path);
    m_tabs->setCurrentIndex(0);
}

void MainWindow::refreshNotesList()
{
    if (!m_notesList)
        return;
    m_notesList->clear();
    for (const ProjectNote &note : m_notes) {
        auto *item = new QListWidgetItem(
            QStringLiteral("%1  —  %2").arg(note.title, QDir::toNativeSeparators(note.path)),
            m_notesList);
        item->setData(Qt::UserRole, note.path);
        item->setToolTip(QDir::toNativeSeparators(note.path));
    }
    if (m_storeLabel) {
        m_storeLabel->setText(QStringLiteral("Файл данных: %1\nЗаметок: %2")
                                  .arg(QDir::toNativeSeparators(m_store.jsonFile()))
                                  .arg(m_notes.size()));
    }
}

bool MainWindow::saveProject(QString *error)
{
    return m_store.save(m_rootPath, m_notes, error);
}

bool MainWindow::loadProject(QString *error)
{
    QString rootPath;
    QVector<ProjectNote> notes;
    if (!m_store.load(&rootPath, &notes, error))
        return false;

    m_notes = notes;
    refreshNotesList();
    if (!rootPath.isEmpty()) {
        const QFileInfo info(rootPath);
        if (info.exists() && info.isDir())
            setRootPath(rootPath);
        else
            log(QStringLiteral("[LOAD] каталог из JSON недоступен: %1")
                    .arg(QDir::toNativeSeparators(rootPath)));
    }
    return true;
}

void MainWindow::saveProjectClicked()
{
    QString error;
    if (!saveProject(&error)) {
        log(QStringLiteral("[ERROR] не удалось сохранить JSON: %1").arg(error));
        showWarning(QStringLiteral("Сохранение данных"),
                    QStringLiteral("Не удалось сохранить JSON:\n%1").arg(error));
        return;
    }
    refreshNotesList();
    log(QStringLiteral("[SAVE] JSON сохранён: %1")
            .arg(QDir::toNativeSeparators(m_store.jsonFile())));
}

void MainWindow::loadProjectClicked()
{
    QString error;
    if (!loadProject(&error)) {
        log(QStringLiteral("[ERROR] не удалось загрузить JSON: %1").arg(error));
        showWarning(QStringLiteral("Загрузка данных"),
                    QStringLiteral("Не удалось загрузить JSON:\n%1").arg(error));
        return;
    }
    log(QStringLiteral("[LOAD] JSON загружен: %1 (заметок: %2)")
            .arg(QDir::toNativeSeparators(m_store.jsonFile()))
            .arg(m_notes.size()));
    if (!error.isEmpty())
        log(QStringLiteral("[LOAD] предупреждение: %1").arg(error));
}

void MainWindow::writeTextDemo()
{
    QString error;
    if (!m_store.writeTextDemo(m_rootPath, m_notes, &error)) {
        log(QStringLiteral("[ERROR] QTextStream: %1").arg(error));
        return;
    }
    const QFileInfo file(m_store.textFile());
    m_ioPreview->appendPlainText(
        QStringLiteral("=== Записан текстовый файл: %1 (%2 байт) ===")
            .arg(QDir::toNativeSeparators(file.absoluteFilePath()))
            .arg(file.size()));
    log(QStringLiteral("[TEXT] QTextStream записал %1 байт: %2")
            .arg(file.size())
            .arg(QDir::toNativeSeparators(file.absoluteFilePath())));
}

void MainWindow::readTextDemo()
{
    QString content;
    QString error;
    if (!m_store.readTextDemo(&content, &error)) {
        log(QStringLiteral("[ERROR] QTextStream: %1").arg(error));
        return;
    }
    m_ioPreview->appendPlainText(
        QStringLiteral("=== notes.txt, QTextStream, UTF-8 ==="));
    m_ioPreview->appendPlainText(content.trimmed());
    log(QStringLiteral("[TEXT] QTextStream прочитал %1 строк, %2 символов")
            .arg(content.count(QLatin1Char('\n')))
            .arg(content.size()));
}

void MainWindow::writeBinaryDemo()
{
    QString error;
    if (!m_store.writeBinaryDemo(m_rootPath, m_notes, &error)) {
        log(QStringLiteral("[ERROR] QDataStream: %1").arg(error));
        return;
    }
    const QFileInfo file(m_store.binaryFile());
    m_ioPreview->appendPlainText(
        QStringLiteral("=== Записан бинарный файл: %1 (%2 байт) ===")
            .arg(QDir::toNativeSeparators(file.absoluteFilePath()))
            .arg(file.size()));
    log(QStringLiteral("[BIN] QDataStream записал %1 байт: %2")
            .arg(file.size())
            .arg(QDir::toNativeSeparators(file.absoluteFilePath())));
}

void MainWindow::readBinaryDemo()
{
    QString content;
    QString error;
    if (!m_store.readBinaryDemo(&content, &error)) {
        log(QStringLiteral("[ERROR] QDataStream: %1").arg(error));
        return;
    }
    m_ioPreview->appendPlainText(
        QStringLiteral("=== notes.bin, QDataStream, Qt_6_0 ==="));
    m_ioPreview->appendPlainText(content);
    log(QStringLiteral("[BIN] QDataStream прочитал %1 записей")
            .arg(m_notes.size()));
}

QStringList MainWindow::notePaths() const
{
    QStringList paths;
    paths.reserve(m_notes.size());
    for (const ProjectNote &note : m_notes)
        paths << note.path;
    return paths;
}

QString MainWindow::jsonFilePath() const
{
    return m_store.jsonFile();
}

QTreeView *MainWindow::treeView() const
{
    return m_tree;
}

void MainWindow::switchToTab(int index)
{
    if (index >= 0 && index < m_tabs->count())
        m_tabs->setCurrentIndex(index);
}

void MainWindow::addNoteForDemo(const QString &path)
{
    selectPath(path);
    addNoteInternal(path);
}

void MainWindow::showContextMenuForDemo(const QString &path)
{
    selectPath(path);
    const QModelIndex index = m_model->index(path);
    if (!index.isValid())
        return;
    closeContextMenuForDemo();
    m_popupMenu = createContextMenu();
    const QRect rect = m_tree->visualRect(index);
    m_popupMenu->popup(m_tree->viewport()->mapToGlobal(rect.bottomLeft()));
}

void MainWindow::closeContextMenuForDemo()
{
    if (!m_popupMenu)
        return;
    m_popupMenu->close();
    delete m_popupMenu;
    m_popupMenu = nullptr;
}

void MainWindow::renamePathForDemo(const QString &path)
{
    selectPath(path);
    if (selectedPath().isEmpty())
        return;
    renameSelected();
}

void MainWindow::deletePathForDemo(const QString &path)
{
    selectPath(path);
    if (selectedPath().isEmpty())
        return;
    deleteSelected();
}

void MainWindow::closeEvent(QCloseEvent *event)
{
    QString error;
    if (saveProject(&error))
        log(QStringLiteral("[CLOSE] данные проекта сохранены при закрытии: %1")
                .arg(QDir::toNativeSeparators(m_store.jsonFile())));
    else
        log(QStringLiteral("[ERROR] не удалось сохранить данные при закрытии: %1").arg(error));
    QWidget::closeEvent(event);
}
