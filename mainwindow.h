#ifndef MAINWINDOW_H
#define MAINWINDOW_H

#include "projectstore.h"

#include <QModelIndex>
#include <QVector>
#include <QWidget>

class QAction;
class QCloseEvent;
class QFileSystemModel;
class QFileSystemWatcher;
class QLabel;
class QLineEdit;
class QListWidget;
class QListWidgetItem;
class QMenu;
class QPlainTextEdit;
class QTabWidget;
class QTreeView;

class MainWindow : public QWidget
{
    Q_OBJECT

public:
    explicit MainWindow(QWidget *parent = nullptr);
    ~MainWindow() override;

    // --- API для сценария съёмки кадров и автотеста -------------------------
    void setRootPath(const QString &path);
    void selectPath(const QString &path);
    void addNoteForDemo(const QString &path);
    void showContextMenuForDemo(const QString &path);
    void closeContextMenuForDemo();
    void renamePathForDemo(const QString &path);
    void deletePathForDemo(const QString &path);
    void switchToTab(int index);
    bool saveProject(QString *error);
    bool loadProject(QString *error);
    QStringList notePaths() const;
    QString jsonFilePath() const;
    QTreeView *treeView() const;

protected:
    void closeEvent(QCloseEvent *event) override;

private slots:
    void chooseRoot();
    void onSelectionChanged(const QModelIndex &current, const QModelIndex &previous);
    void onNoteActivated(QListWidgetItem *item);
    void copySelectedPath();
    void renameSelected();
    void deleteSelected();
    void addSelectedNote();
    void removeSelectedNote();
    void saveProjectClicked();
    void loadProjectClicked();
    void writeTextDemo();
    void readTextDemo();
    void writeBinaryDemo();
    void readBinaryDemo();
    void onWatchedFileChanged(const QString &path);

private:
    void setupUi();
    void setupActions();
    void updateMeta(const QString &path);
    void refreshNotesList();
    void addNoteInternal(const QString &path);
    QString selectedPath() const;
    QMenu *createContextMenu();
    void showWarning(const QString &title, const QString &text);
    void log(const QString &line);

    ProjectStore m_store;
    QVector<ProjectNote> m_notes;
    QString m_rootPath;
    QString m_watchedPath;

    QFileSystemModel *m_model;
    QFileSystemWatcher *m_watcher;
    QTreeView *m_tree;
    QLineEdit *m_rootEdit;
    QTabWidget *m_tabs;
    QLabel *m_metaName;
    QLabel *m_metaType;
    QLabel *m_metaSize;
    QLabel *m_metaDate;
    QLabel *m_metaPerms;
    QLabel *m_metaPath;
    QListWidget *m_notesList;
    QLabel *m_storeLabel;
    QLabel *m_ioLabel;
    QPlainTextEdit *m_ioPreview;
    QPlainTextEdit *m_log;
    QLabel *m_status;
    QAction *m_actCopy;
    QAction *m_actRename;
    QAction *m_actDelete;
    QAction *m_actAddNote;
    QMenu *m_popupMenu;
};

#endif // MAINWINDOW_H
