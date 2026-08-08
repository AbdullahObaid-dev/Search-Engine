#ifndef MAINWINDOW_H
#define MAINWINDOW_H

#include <vector>
#include <string>
#include <QMainWindow>
#include <QListWidget>
#include <QTreeWidget>
#include <QDockWidget>
#include <QLineEdit>
#include <QToolButton>
#include <QPushButton>
#include <QPlainTextEdit>
#include <QTimer>
#include <QLabel>
#include <QMap>
#include <QStackedWidget>
#include "PublicInterface.h"
#include "PreviewTextEdit.h"


class MainWindow : public QMainWindow
{
    Q_OBJECT
public:
    explicit MainWindow(QWidget* parent = nullptr);

private slots:
    void onAddFolderClicked();
    void onAddFilesClicked();
    void onSearchChanged(const QString& text);
    void toggleIndexDock();
    void onSettingsClicked();
    bool eventFilter(QObject* obj, QEvent* event) override;
    void onIndexTreeContextMenu(const QPoint& pos);
    void showPreviewContextMenu(const QPoint& pos);

private:
    PreviewTextEdit* previewText;
    QMap<int, int> pdfLineToPage;
    QString currentPreviewFile;

    void showPreviewForItem(QListWidgetItem* item);
    QWidget* buildResultCard(const SearchResult& res);
    void setIndexingInProgress(bool busy);
    void updateEmptyState();

    PublicInterface interface;

    QStackedWidget* resultsStack;
    QListWidget* resultsList;
    QLineEdit* searchEdit;
    QPushButton* addFolderBtn;
    QPushButton* addFilesBtn;
    QPushButton* settingsBtn;
    QLabel* emptyStateLabel;
    QTimer* searchDebounceTimer;

    void openFileAtLine(const QString& filePath, int lineNumber);

    void setupIndexDock();
    void populateIndexTree();
    void performSearch(const QString& queryText);

    qint64 directorySize(const QString& path);
    int maxResults = 50;

    QDockWidget* indexDock;
    QTreeWidget* indexTree;
    QToolButton* toggleIndexBtn;
};

#endif
