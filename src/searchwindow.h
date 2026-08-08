#ifndef SEARCHWINDOW_H
#define SEARCHWINDOW_H

#include <QMainWindow>
#include <QListWidget>
#include <QLineEdit>
#include <QPushButton>
#include <QPlainTextEdit>

class SearchWindow : public QMainWindow
{
    Q_OBJECT
public:
    explicit SearchWindow(QWidget* parent = nullptr);

private slots:
    void onAddFolderClicked();
    void onAddFilesClicked();
    void onSearchChanged(const QString& text);

private:
    QListWidget* resultsList;
    QLineEdit* searchEdit;
    QPlainTextEdit* previewText;

    void updateResultsList();
};

#endif // SEARCHWINDOW_H
