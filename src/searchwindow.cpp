#include "searchwindow.h"
#include <QApplication>
#include <QWidget>
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QListWidget>
#include <QPlainTextEdit>
#include <QStatusBar>
#include <QPalette>
#include <QColor>
#include "searchwindow.h"
#include <QFileDialog>   // <<< Needed for QFileDialog
#include <QStringList>   // <<< Needed for QStringList
#include <QDebug>        // <<< Optional, for debugging output


SearchWindow::SearchWindow(QWidget* parent)
    : QMainWindow(parent)
{
    // Central widget
    QWidget* central = new QWidget(this);
    QVBoxLayout* mainLayout = new QVBoxLayout(central);

    mainLayout->addStretch(1);

    // Title
    QLabel* title = new QLabel("Search Engine");
    QFont titleFont = title->font();
    titleFont.setPointSize(48);
    titleFont.setBold(true);
    title->setFont(titleFont);
    title->setAlignment(Qt::AlignHCenter);
    mainLayout->addWidget(title);

    // Search bar + buttons
    QHBoxLayout* searchLayout = new QHBoxLayout();

    QLineEdit* searchBar = new QLineEdit();
    searchBar->setPlaceholderText("Search files...");
    searchBar->setMinimumWidth(400);
    searchBar->setMinimumHeight(36);
    searchLayout->addWidget(searchBar);

    QPushButton* addFolderBtn = new QPushButton("📁");
    addFolderBtn->setToolTip("Add Folder");
    searchLayout->addWidget(addFolderBtn);

    QPushButton* addFilesBtn = new QPushButton("+");
    addFilesBtn->setToolTip("Add Files");
    searchLayout->addWidget(addFilesBtn);

    QPushButton* buildIndexBtn = new QPushButton("⚙");
    buildIndexBtn->setToolTip("Build Index");
    searchLayout->addWidget(buildIndexBtn);

    QWidget* searchWidget = new QWidget();
    searchWidget->setLayout(searchLayout);
    mainLayout->addWidget(searchWidget, 0, Qt::AlignHCenter);

    mainLayout->addStretch(2);

    // Results list
    QListWidget* resultsList = new QListWidget();
    resultsList->setObjectName("resultsList");
    mainLayout->addWidget(resultsList);

    // Preview panel
    QPlainTextEdit* previewText = new QPlainTextEdit();
    previewText->setReadOnly(true);
    previewText->setObjectName("previewText");
    mainLayout->addWidget(previewText);

    central->setLayout(mainLayout);
    setCentralWidget(central);

    // Status bar
    statusBar()->showMessage("Ready");

    // Dark + cyan theme
    QPalette darkPalette;
    darkPalette.setColor(QPalette::Window, QColor(18,18,18));
    darkPalette.setColor(QPalette::WindowText, QColor(0,255,255));
    darkPalette.setColor(QPalette::Base, QColor(30,30,30));
    darkPalette.setColor(QPalette::Text, QColor(0,255,255));
    darkPalette.setColor(QPalette::Button, QColor(45,45,45));
    darkPalette.setColor(QPalette::ButtonText, QColor(0,255,255));
    darkPalette.setColor(QPalette::Highlight, QColor(0,200,200));
    darkPalette.setColor(QPalette::HighlightedText, QColor(0,0,0));
    qApp->setPalette(darkPalette);

    setWindowTitle("Local File Search Engine");
    resize(900, 600);
    connect(addFolderBtn, &QPushButton::clicked, this, &SearchWindow::onAddFolderClicked);
    connect(addFilesBtn, &QPushButton::clicked, this, &SearchWindow::onAddFilesClicked);
    connect(searchBar, &QLineEdit::textChanged, this, &SearchWindow::onSearchChanged);


}



void SearchWindow::onAddFolderClicked()
{
    QString folder = QFileDialog::getExistingDirectory(this, "Select Folder");
    qDebug() << "Folder selected:" << folder;
}

void SearchWindow::onAddFilesClicked()
{
    QStringList files = QFileDialog::getOpenFileNames(this, "Select Files");
    qDebug() << "Files selected:" << files;
}

void SearchWindow::onSearchChanged(const QString& text)
{
    qDebug() << "Search changed:" << text;
    // Call updateResultsList() if you implement it
}

