#include "mainwindow.h"
#include <QVBoxLayout>
#include <QSpinBox>
#include <QDoubleSpinBox>
#include <QHBoxLayout>
#include <QLabel>
#include <QHeaderView>
#include <QMenu>
#include <QAction>
#include <QProcess>
#include <QFileDialog>
#include <QDir>
#include <QFileInfo>
#include <QDebug>
#include <QPalette>
#include <QSplitter>
#include <QColor>
#include <QApplication>
#include <QStatusBar>
#include <QToolBar>
#include <QDockWidget>
#include <QDesktopServices>
#include <QUrl>
#include <QGraphicsDropShadowEffect>
#include <QRegularExpression>
#include <QIcon>
#include <memory>
#include <filesystem>
#include <QtConcurrent/QtConcurrentRun>
#include <QFutureWatcher>
#include <QTimer>
#include <chrono>
#include <poppler/cpp/poppler-document.h>
#include <poppler/cpp/poppler-page.h>
#include "PreviewTextEdit.h"

namespace fs = std::filesystem;

namespace
{
const QString kBgBase        = "#0D0F14";
const QString kBgSurface     = "#151821";
const QString kBgSurface2    = "#1B1F2A";
const QString kBgHover       = "#1F2430";
const QString kBorder        = "#262B37";
const QString kBorderSoft    = "#1C202A";
const QString kTextPrimary   = "#EDF0F5";
const QString kTextSecondary = "#8890A3";
const QString kTextTertiary  = "#5B6375";
const QString kAccent        = "#3ED9C4";
const QString kAccentOn      = "#062A25";

QString buildStylesheet()
{
    QString tmpl = R"(
            QWidget#central { background-color: @@BG_BASE@@; }
            QMainWindow { background-color: @@BG_BASE@@; }

            QLabel#appTitle {
                color: @@TEXT_PRIMARY@@;
                font-size: 14pt;
                font-weight: 600;
            }
            QLabel#appSubtitle {
                color: @@TEXT_SECONDARY@@;
                font-size: 9pt;
            }

            QLineEdit#searchEdit {
                background-color: @@BG_SURFACE@@;
                color: @@TEXT_PRIMARY@@;
                border: 1px solid @@BORDER@@;
                border-radius: 10px;
                padding: 9px 14px;
                font-size: 13pt;
                selection-background-color: @@ACCENT@@;
                selection-color: @@ACCENT_ON@@;
            }
            QLineEdit#searchEdit:focus { border: 1px solid @@ACCENT@@; }
            QLineEdit#searchEdit:disabled { color: @@TEXT_SECONDARY@@; background-color: @@BG_SURFACE@@; }

            QPushButton#addFolderBtn, QPushButton#addFilesBtn, QPushButton#settingsBtn {
                background-color: @@BG_SURFACE@@;
                color: @@TEXT_PRIMARY@@;
                border: 1px solid @@BORDER@@;
                border-radius: 10px;
                font-size: 13pt;
            }
            QPushButton#addFolderBtn:hover, QPushButton#addFilesBtn:hover, QPushButton#settingsBtn:hover {
                background-color: @@BG_HOVER@@;
                border: 1px solid @@ACCENT@@;
            }
            QPushButton#addFolderBtn:disabled, QPushButton#addFilesBtn:disabled, QPushButton#settingsBtn:disabled {
                color: @@TEXT_SECONDARY@@;
                background-color: @@BG_SURFACE@@;
                border: 1px solid @@BORDER@@;
            }

            QSplitter::handle { background-color: @@BORDER@@; }
            QSplitter::handle:hover { background-color: @@ACCENT@@; }

            QStackedWidget#resultsStack { background-color: @@BG_BASE@@; border: none; }

            QListWidget#resultsList {
                background-color: @@BG_BASE@@;
                border: none;
                outline: 0;
            }
            QListWidget#resultsList::item { border: none; margin: 3px 0px; }
            QListWidget#resultsList::item:selected { background-color: transparent; }

            QWidget#resultCard {
                background-color: @@BG_SURFACE@@;
                border: 1px solid @@BORDER@@;
                border-radius: 10px;
            }
            QLabel#resultName { color: @@TEXT_PRIMARY@@; font-size: 11.5pt; font-weight: 600; }
            QLabel#resultScore { color: @@ACCENT@@; font-size: 9.5pt; font-weight: 600; }
            QLabel#resultSnippet { color: @@TEXT_SECONDARY@@; font-size: 10pt; }
            QLabel#resultSnippet b { color: @@TEXT_PRIMARY@@; }
            QLabel#resultMeta { color: @@TEXT_TERTIARY@@; font-size: 8.5pt; }

            QLabel#emptyStateTitle { color: @@TEXT_PRIMARY@@; font-size: 13pt; font-weight: 600; }
            QLabel#emptyStateBody { color: @@TEXT_SECONDARY@@; font-size: 10pt; }

            QPlainTextEdit#previewText {
                background-color: @@BG_SURFACE@@;
                color: @@TEXT_PRIMARY@@;
                border: 1px solid @@BORDER@@;
                border-radius: 10px;
                padding: 10px;
                font: 11pt 'Menlo', 'Consolas', monospace;
                selection-background-color: @@ACCENT@@;
                selection-color: @@ACCENT_ON@@;
            }

            QDockWidget#indexDock {
                color: @@TEXT_PRIMARY@@;
                background-color: @@BG_BASE@@;
                border: none;
            }
            QDockWidget#indexDock QWidget#indexDockTitleBar {
                background-color: @@BG_SURFACE@@;
                border-bottom: 1px solid @@BORDER@@;
            }
            QTreeWidget#indexTree {
                background-color: @@BG_BASE@@;
                color: @@TEXT_PRIMARY@@;
                border: none;
                padding-left: 4px;
                font-size: 10.5pt;
            }
            QTreeWidget#indexTree::item { padding: 5px 6px; border-radius: 6px; }
            QTreeWidget#indexTree::item:selected { background-color: @@BG_HOVER@@; color: @@TEXT_PRIMARY@@; }
            QTreeWidget#indexTree::item:hover { background-color: @@BG_SURFACE_2@@; }
            QHeaderView::section {
                background-color: @@BG_SURFACE@@;
                color: @@TEXT_SECONDARY@@;
                border: none;
                border-right: 1px solid @@BORDER@@;
                border-bottom: 1px solid @@BORDER@@;
                padding: 6px;
                font-size: 9pt;
            }

            QToolBar { background-color: @@BG_BASE@@; border: none; spacing: 4px; padding: 4px; }
            QToolButton { color: @@TEXT_PRIMARY@@; background: transparent; border: none; border-radius: 8px; padding: 6px 10px; }
            QToolButton:hover { background-color: @@BG_SURFACE_2@@; }

            QMenu { background-color: @@BG_SURFACE@@; color: @@TEXT_PRIMARY@@; border: 1px solid @@BORDER@@; padding: 4px; border-radius: 8px; }
            QMenu::item { padding: 6px 20px; border-radius: 6px; }
            QMenu::item:selected { background-color: @@ACCENT@@; color: @@ACCENT_ON@@; }

            QScrollBar:vertical { background: transparent; width: 11px; margin: 2px; }
            QScrollBar::handle:vertical { background: @@BORDER@@; min-height: 24px; border-radius: 5px; }
            QScrollBar::handle:vertical:hover { background: @@ACCENT@@; }
            QScrollBar::add-line:vertical, QScrollBar::sub-line:vertical { height: 0; }
            QScrollBar::add-page:vertical, QScrollBar::sub-page:vertical { background: none; }

            QWidget#settingsPanel { background-color: @@BG_SURFACE@@; border: 1px solid @@BORDER@@; border-radius: 12px; }
            QLabel#settingsLabel { color: @@TEXT_PRIMARY@@; font-size: 10.5pt; font-weight: 600; }
            QLabel#settingsHint { color: @@TEXT_TERTIARY@@; font-size: 8.5pt; }
            QSpinBox, QDoubleSpinBox {
                background-color: @@BG_BASE@@;
                color: @@TEXT_PRIMARY@@;
                border: 1px solid @@BORDER@@;
                border-radius: 6px;
                font-size: 11pt;
                min-height: 26px;
                padding-left: 6px;
            }
            QSpinBox:hover, QDoubleSpinBox:hover { border: 1px solid @@ACCENT@@; }
            QPushButton#applyBtn {
                background-color: @@ACCENT@@;
                color: @@ACCENT_ON@@;
                font-size: 11pt;
                font-weight: 600;
                border-radius: 8px;
                padding: 8px 12px;
                border: none;
            }
            QPushButton#applyBtn:hover { background-color: #55E6D2; }
            QPushButton#applyBtn:pressed { background-color: #2FB6A4; }

            QStatusBar { background-color: @@BG_BASE@@; color: @@TEXT_TERTIARY@@; border-top: 1px solid @@BORDER@@; }
        )";


    tmpl.replace("@@BG_BASE@@", kBgBase);
    tmpl.replace("@@BG_SURFACE_2@@", kBgSurface2);
    tmpl.replace("@@BG_SURFACE@@", kBgSurface);
    tmpl.replace("@@BG_HOVER@@", kBgHover);
    tmpl.replace("@@BORDER@@", kBorder);
    tmpl.replace("@@TEXT_PRIMARY@@", kTextPrimary);
    tmpl.replace("@@TEXT_SECONDARY@@", kTextSecondary);
    tmpl.replace("@@TEXT_TERTIARY@@", kTextTertiary);
    tmpl.replace("@@ACCENT_ON@@", kAccentOn);
    tmpl.replace("@@ACCENT@@", kAccent);

    return tmpl;
}

bool lineMatchesQuery(const QString& line, const QStringList& terms)
{
    QString lower = line.toLower();
    for (const QString& term : terms)
    {
        if (lower.contains(term))
            return true;
    }
    return false;
}
}

MainWindow::MainWindow(QWidget* parent)
    : QMainWindow(parent)
{

    QPalette darkPalette;
    darkPalette.setColor(QPalette::Window, QColor(kBgBase));
    darkPalette.setColor(QPalette::WindowText, QColor(kTextPrimary));
    darkPalette.setColor(QPalette::Base, QColor(kBgSurface));
    darkPalette.setColor(QPalette::AlternateBase, QColor(kBgSurface2));
    darkPalette.setColor(QPalette::Text, QColor(kTextPrimary));
    darkPalette.setColor(QPalette::Button, QColor(kBgSurface));
    darkPalette.setColor(QPalette::ButtonText, QColor(kTextPrimary));
    darkPalette.setColor(QPalette::Highlight, QColor(kAccent));
    darkPalette.setColor(QPalette::HighlightedText, QColor(kAccentOn));
    darkPalette.setColor(QPalette::ToolTipBase, QColor(kBgSurface2));
    darkPalette.setColor(QPalette::ToolTipText, QColor(kTextPrimary));
    darkPalette.setColor(QPalette::Disabled, QPalette::Text, QColor(kTextTertiary));
    darkPalette.setColor(QPalette::Disabled, QPalette::ButtonText, QColor(kTextTertiary));
    qApp->setPalette(darkPalette);
    qApp->setStyleSheet(buildStylesheet());

    QWidget* central = new QWidget(this);
    central->setObjectName("central");
    QVBoxLayout* mainLayout = new QVBoxLayout(central);
    mainLayout->setContentsMargins(24, 18, 24, 18);
    mainLayout->setSpacing(14);


    QVBoxLayout* headerLayout = new QVBoxLayout();
    headerLayout->setSpacing(2);
    QLabel* title = new QLabel("Local Search");
    title->setObjectName("appTitle");
    QLabel* subtitle = new QLabel("Search across your indexed files, ranked by relevance.");
    subtitle->setObjectName("appSubtitle");
    headerLayout->addWidget(title);
    headerLayout->addWidget(subtitle);
    mainLayout->addLayout(headerLayout);

    // --- Search row ---
    QHBoxLayout* searchLayout = new QHBoxLayout();
    searchLayout->setSpacing(8);

    searchEdit = new QLineEdit();
    searchEdit->setObjectName("searchEdit");
    searchEdit->setPlaceholderText("Search files… (wrap in \"quotes\" for an exact phrase)");
    searchEdit->setMinimumHeight(40);
    searchLayout->addWidget(searchEdit, 1);

    addFolderBtn = new QPushButton("\U0001F4C1");
    addFolderBtn->setObjectName("addFolderBtn");
    addFolderBtn->setToolTip("Add Folder");
    addFolderBtn->setFixedSize(42, 40);
    searchLayout->addWidget(addFolderBtn);

    addFilesBtn = new QPushButton("+");
    addFilesBtn->setObjectName("addFilesBtn");
    addFilesBtn->setToolTip("Add Files");
    addFilesBtn->setFixedSize(42, 40);
    searchLayout->addWidget(addFilesBtn);

    settingsBtn = new QPushButton("\u2699");
    settingsBtn->setObjectName("settingsBtn");
    settingsBtn->setToolTip("Settings");
    settingsBtn->setFixedSize(42, 40);
    searchLayout->addWidget(settingsBtn);

    mainLayout->addLayout(searchLayout);

    auto* searchShadow = new QGraphicsDropShadowEffect(searchEdit);
    searchShadow->setBlurRadius(28);
    searchShadow->setOffset(0, 6);
    searchShadow->setColor(QColor(0, 0, 0, 90));
    searchEdit->setGraphicsEffect(searchShadow);

    QSplitter* splitter = new QSplitter(Qt::Vertical);
    splitter->setHandleWidth(3);

    resultsStack = new QStackedWidget();
    resultsStack->setObjectName("resultsStack");

    resultsList = new QListWidget();
    resultsList->setObjectName("resultsList");
    resultsList->setSpacing(0);
    resultsList->setVerticalScrollMode(QAbstractItemView::ScrollPerPixel);

    QWidget* emptyState = new QWidget();
    QVBoxLayout* emptyLayout = new QVBoxLayout(emptyState);
    emptyLayout->setAlignment(Qt::AlignCenter);
    emptyLayout->setSpacing(6);
    QLabel* emptyTitle = new QLabel("Nothing to show yet");
    emptyTitle->setObjectName("emptyStateTitle");
    emptyTitle->setAlignment(Qt::AlignCenter);
    emptyStateLabel = new QLabel("Add a folder or a few files, then start typing to search.");
    emptyStateLabel->setObjectName("emptyStateBody");
    emptyStateLabel->setAlignment(Qt::AlignCenter);
    emptyStateLabel->setWordWrap(true);
    emptyLayout->addWidget(emptyTitle);
    emptyLayout->addWidget(emptyStateLabel);

    resultsStack->addWidget(resultsList);
    resultsStack->addWidget(emptyState);
    resultsStack->setCurrentIndex(1);

    previewText = new PreviewTextEdit();
    previewText->setObjectName("previewText");
    previewText->setReadOnly(true);

    connect(previewText, &PreviewTextEdit::doubleClicked, [this](int line) {
        openFileAtLine(currentPreviewFile, line);
    });

    previewText->setContextMenuPolicy(Qt::CustomContextMenu);
    connect(previewText, &QPlainTextEdit::customContextMenuRequested,
            this, &MainWindow::showPreviewContextMenu);

    splitter->addWidget(resultsStack);
    splitter->addWidget(previewText);
    splitter->setStretchFactor(0, 3);
    splitter->setStretchFactor(1, 2);

    mainLayout->addWidget(splitter);

    central->setLayout(mainLayout);
    setCentralWidget(central);
    centralWidget()->installEventFilter(this);

    setupIndexDock();

    statusBar()->showMessage("Ready");

    setWindowTitle("Local File Search Engine");
    resize(1080, 740);

    toggleIndexBtn = new QToolButton(this);
    toggleIndexBtn->setText("\u2261");
    toggleIndexBtn->setToolTip("Indexed Files");
    toggleIndexBtn->setAutoRaise(true);
    QToolBar* toolBar = new QToolBar(this);
    toolBar->setMovable(false);
    addToolBar(Qt::TopToolBarArea, toolBar);
    toolBar->addWidget(toggleIndexBtn);

    searchDebounceTimer = new QTimer(this);
    searchDebounceTimer->setSingleShot(true);
    searchDebounceTimer->setInterval(180);
    connect(searchDebounceTimer, &QTimer::timeout, this, [this]() {
        performSearch(searchEdit->text());
    });

    connect(addFolderBtn, &QPushButton::clicked, this, &MainWindow::onAddFolderClicked);
    connect(addFilesBtn, &QPushButton::clicked, this, &MainWindow::onAddFilesClicked);
    connect(toggleIndexBtn, &QToolButton::clicked, this, &MainWindow::toggleIndexDock);
    connect(settingsBtn, &QPushButton::clicked, this, &MainWindow::onSettingsClicked);

    connect(resultsList, &QListWidget::itemClicked, this, [this](QListWidgetItem* item) {
        showPreviewForItem(item);
    });

    connect(searchEdit, &QLineEdit::textChanged, this, &MainWindow::onSearchChanged);
}

void MainWindow::onSearchChanged(const QString& text)
{
    if (text.trimmed().isEmpty())
    {
        searchDebounceTimer->stop();
        resultsList->clear();
        resultsList->clearSelection();
        previewText->clear();
        updateEmptyState();
        return;
    }


    searchDebounceTimer->start();
}

void MainWindow::updateEmptyState()
{
    resultsStack->setCurrentIndex(resultsList->count() > 0 ? 0 : 1);
}

void MainWindow::showPreviewContextMenu(const QPoint& pos)
{
    if (currentPreviewFile.isEmpty())
        return;

    int clickedLine = previewText->cursorForPosition(pos).blockNumber() + 1;

    QMenu* menu = new QMenu(previewText);
    QAction* openAction = menu->addAction("Open in Editor");

    connect(openAction, &QAction::triggered, this, [this, clickedLine]() {
        openFileAtLine(currentPreviewFile, clickedLine);
    });

    menu->setAttribute(Qt::WA_DeleteOnClose);
    menu->popup(previewText->mapToGlobal(pos));
}

void MainWindow::openFileAtLine(const QString& filePath, int lineNumber)
{
    if (filePath.isEmpty() || !QFileInfo::exists(filePath))
        return;

    QFileInfo fi(filePath);
    QString ext = fi.suffix().toLower();

#ifdef __APPLE__

    if (ext == "txt")
    {
        bool started = QProcess::startDetached(
            "open",
            {"-a", "Visual Studio Code", "--args", "-g", QString("%1:%2").arg(filePath).arg(lineNumber)});
        if (!started)
            QDesktopServices::openUrl(QUrl::fromLocalFile(filePath));
        return;
    }
    if (ext == "pdf")
    {
        int page = pdfLineToPage.value(lineNumber, 1);
        bool started = QProcess::startDetached(
            "open",
            {"-a", "Adobe Acrobat Reader", filePath, "--args", "/A", QString("page=%1").arg(page)});
        if (!started)
            QDesktopServices::openUrl(QUrl::fromLocalFile(filePath));
        return;
    }
#endif


    QDesktopServices::openUrl(QUrl::fromLocalFile(filePath));
}

void MainWindow::showPreviewForItem(QListWidgetItem* item)
{
    if (!item || searchEdit->text().trimmed().isEmpty())
    {
        resultsList->clearSelection();
        previewText->clear();
        return;
    }

    QString queryText = searchEdit->text().toLower().trimmed();
    QStringList queryTerms;

    if (queryText.size() >= 2 && queryText.startsWith('"') && queryText.endsWith('"'))
    {
        queryTerms << queryText.mid(1, queryText.size() - 2);
    }
    else
    {
        queryTerms = queryText.split(QRegularExpression("\\s+"), Qt::SkipEmptyParts);
    }

    QString filePath = item->data(Qt::UserRole).toString();
    QFileInfo fi(filePath);
    QString ext = fi.suffix().toLower();

    QString preview;

    if (ext == "txt" || ext == "docx")
    {

        const Document* matched = nullptr;
        for (const auto& d : interface.getDocuments())
        {
            if (QString::fromStdString(d.getPath()) == filePath)
            {
                matched = &d;
                break;
            }
        }

        if (!matched)
        {
            preview = "Preview unavailable — the file may have moved or been removed.";
        }
        else
        {
            QString rawText = QString::fromStdString(matched->getRawText());
            QStringList lines = rawText.split('\n');
            for (int i = 0; i < lines.size(); ++i)
            {
                if (lineMatchesQuery(lines[i], queryTerms))
                    preview += QString::number(i + 1) + ": " + lines[i].trimmed() + "\n";
            }
        }
    }
    else if (ext == "pdf")
    {

        std::unique_ptr<poppler::document> doc(
            poppler::document::load_from_file(filePath.toStdString()));

        pdfLineToPage.clear();
        int previewLineNumber = 0;

        if (doc && !doc->is_locked())
        {
            for (int p = 0; p < doc->pages(); ++p)
            {
                std::unique_ptr<poppler::page> page(doc->create_page(p));
                if (!page)
                    continue;

                QString pageText = QString::fromUtf8(page->text().to_utf8().data());
                if (!lineMatchesQuery(pageText, queryTerms))
                    continue;

                preview += QString(" Page #%1 \n").arg(p + 1);
                previewLineNumber++;

                QStringList lines = pageText.split('\n', Qt::SkipEmptyParts);
                for (const QString& line : lines)
                {
                    if (lineMatchesQuery(line, queryTerms))
                    {
                        preview += line.trimmed() + "\n";
                        pdfLineToPage[previewLineNumber] = p + 1;
                        previewLineNumber++;
                    }
                }
                preview += "\n";
            }
        }
        else
        {
            preview = "Cannot read PDF.";
        }
    }
    else
    {
        preview = "Unsupported file type.";
    }

    if (preview.trimmed().isEmpty())
        preview = "No matching lines found in this document.";

    previewText->setPlainText(preview);
    currentPreviewFile = filePath;
}

bool MainWindow::eventFilter(QObject* obj, QEvent* event)
{
    if (obj == centralWidget() && event->type() == QEvent::MouseButtonPress)
    {
        resultsList->clearSelection();
        previewText->clear();
    }
    return QMainWindow::eventFilter(obj, event);
}

void MainWindow::toggleIndexDock()
{
    indexDock->setVisible(!indexDock->isVisible());
}

void MainWindow::setupIndexDock()
{
    indexDock = new QDockWidget("Indexed Files", this);
    indexDock->setObjectName("indexDock");
    indexDock->setAllowedAreas(Qt::LeftDockWidgetArea);
    indexDock->setFeatures(QDockWidget::DockWidgetClosable | QDockWidget::DockWidgetMovable);
    indexDock->setVisible(false);

    indexTree = new QTreeWidget(indexDock);
    indexTree->setObjectName("indexTree");
    indexTree->setHeaderLabels({"Name", "Size"});
    indexTree->setAlternatingRowColors(false);
    indexTree->setRootIsDecorated(true);
    indexTree->setIndentation(22);
    indexTree->setIconSize(QSize(16, 16));
    indexTree->setTextElideMode(Qt::ElideNone);
    indexTree->header()->setSectionResizeMode(0, QHeaderView::Stretch);
    indexTree->header()->setSectionResizeMode(1, QHeaderView::ResizeToContents);
    indexTree->header()->setHighlightSections(false);
    indexTree->setContextMenuPolicy(Qt::CustomContextMenu);
    connect(indexTree, &QTreeWidget::customContextMenuRequested, this, &MainWindow::onIndexTreeContextMenu);

    QWidget* titleBar = new QWidget(indexDock);
    titleBar->setObjectName("indexDockTitleBar");
    titleBar->setFixedHeight(36);
    QHBoxLayout* titleLayout = new QHBoxLayout(titleBar);
    titleLayout->setContentsMargins(8, 0, 0, 0);
    titleLayout->setAlignment(Qt::AlignLeft);

    QLabel* titleLabel = new QLabel("Indexed Files");
    titleLabel->setStyleSheet(QString("color: %1; font-weight: 600; font-size: 10pt;").arg(kTextPrimary));

    QToolButton* toggleButton = new QToolButton(titleBar);
    toggleButton->setText("\u2261");
    toggleButton->setFixedSize(28, 28);
    connect(toggleButton, &QToolButton::clicked, this, [this]() {
        indexDock->setVisible(!indexDock->isVisible());
    });

    titleLayout->addWidget(toggleButton);
    titleLayout->addWidget(titleLabel);
    titleLayout->addStretch();
    indexDock->setTitleBarWidget(titleBar);

    indexDock->setWidget(indexTree);
    addDockWidget(Qt::LeftDockWidgetArea, indexDock);
}

void MainWindow::onIndexTreeContextMenu(const QPoint& pos)
{
    QTreeWidgetItem* item = indexTree->itemAt(pos);
    if (!item)
        return;

    QMenu menu(this);
    QAction* openAction = menu.addAction("Open in File Explorer");
    QAction* selectedAction = menu.exec(indexTree->viewport()->mapToGlobal(pos));
    if (!selectedAction)
        return;

    QString path = item->toolTip(0);
    if (selectedAction != openAction)
        return;

    QFileInfo fi(path);

#ifdef _WIN32
    if (fi.isDir())
        QProcess::startDetached("explorer", {QDir::toNativeSeparators(fi.absoluteFilePath())});
    else
        QProcess::startDetached("explorer", {"/select,", QDir::toNativeSeparators(fi.absoluteFilePath())});
#elif __APPLE__
    if (fi.isDir())
        QProcess::startDetached("open", {QDir::toNativeSeparators(fi.canonicalFilePath())});
    else
        QProcess::startDetached("open", {"-R", QDir::toNativeSeparators(fi.canonicalFilePath())});
#else
    QProcess::startDetached("xdg-open", {fi.absoluteFilePath()});
#endif
}

void MainWindow::populateIndexTree()
{
    indexTree->clear();
    QTreeWidgetItem* root = indexTree->invisibleRootItem();
    const auto& docs = interface.getDocuments();

    QMap<QString, QTreeWidgetItem*> folderMap;

    for (const auto& doc : docs)
    {
        QString path = QString::fromStdString(doc.getPath());
        QFileInfo fi(path);
        QString folderPath = fi.dir().absolutePath();

        QTreeWidgetItem* parentNode = folderMap.value(folderPath, nullptr);

        if (!parentNode)
        {
            if (interface.isFolderIndexed(folderPath.toStdString()))
            {
                parentNode = new QTreeWidgetItem(root);
                parentNode->setText(0, fi.dir().dirName());
                parentNode->setIcon(0, QIcon::fromTheme("folder"));
                parentNode->setToolTip(0, folderPath);

                qint64 folderSize = directorySize(folderPath);
                parentNode->setText(1, folderSize > 1'000'000
                                           ? QString::number(folderSize / (1024.0 * 1024.0), 'f', 1) + " MB"
                                           : QString::number(folderSize / 1024.0, 'f', 1) + " KB");

                folderMap[folderPath] = parentNode;
            }
            else
            {
                parentNode = root;
                folderMap[folderPath] = parentNode;
            }
        }

        QTreeWidgetItem* fileNode = new QTreeWidgetItem(parentNode);
        fileNode->setText(0, fi.fileName());
        fileNode->setIcon(0, QIcon::fromTheme("text-x-generic"));
        fileNode->setToolTip(0, path);

        uint64_t fileSize = fs::exists(doc.getPath()) ? fs::file_size(doc.getPath()) : 0;
        fileNode->setText(1, fileSize > 1'000'000
                                 ? QString::number(fileSize / (1024.0 * 1024.0), 'f', 1) + " MB"
                                 : QString::number(fileSize / 1024.0, 'f', 1) + " KB");
    }

    for (int i = 0; i < root->childCount(); ++i)
        root->child(i)->setExpanded(true);
}

qint64 MainWindow::directorySize(const QString& path)
{
    qint64 size = 0;
    QDir dir(path);

    QFileInfoList files = dir.entryInfoList(QDir::Files | QDir::Dirs | QDir::NoDotAndDotDot);
    for (const QFileInfo& fi : files)
    {
        if (fi.isDir())
            size += directorySize(fi.absoluteFilePath());
        else
            size += fi.size();
    }
    return size;
}

void MainWindow::setIndexingInProgress(bool busy)
{
    searchEdit->setEnabled(!busy);
    addFolderBtn->setEnabled(!busy);
    addFilesBtn->setEnabled(!busy);
    settingsBtn->setEnabled(!busy);
    statusBar()->showMessage(busy ? "Indexing…" : "Ready");
}

void MainWindow::onAddFolderClicked()
{
    QString folder = QFileDialog::getExistingDirectory(this, "Select Folder");
    if (folder.isEmpty())
        return;

    setIndexingInProgress(true);

    auto future = QtConcurrent::run([this, folder]() {
        auto start = std::chrono::high_resolution_clock::now();

        size_t oldCount = interface.getDocuments().size();

        interface.addFolder(folder.toStdString());
        interface.reindex();

        const auto& allDocs = interface.getDocuments();
        std::vector<Document> newDocs(allDocs.begin() + oldCount, allDocs.end());

        size_t totalDocs = newDocs.size();
        size_t totalData = 0;
        for (const auto& doc : newDocs)
        {
            QFileInfo fi(QString::fromStdString(doc.getPath()));
            totalData += fi.size();
        }

        auto end = std::chrono::high_resolution_clock::now();
        auto duration = std::chrono::duration_cast<std::chrono::milliseconds>(end - start).count();

        return std::make_tuple(totalData, static_cast<long long>(duration), totalDocs);
    });

    auto* watcher = new QFutureWatcher<std::tuple<size_t, long long, size_t>>(this);

    connect(watcher, &QFutureWatcher<std::tuple<size_t, long long, size_t>>::finished, this, [this, watcher]() {
        auto [totalData, duration, totalDocs] = watcher->result();

        populateIndexTree();
        setIndexingInProgress(false);
        performSearch(searchEdit->text());

        QLabel* infoLabel = new QLabel(this);
        infoLabel->setStyleSheet(QString(
                                     "color: %1; background-color: %2; font-size: 10.5pt; padding: 6px 10px; border-radius: 8px; border: 1px solid %3;")
                                     .arg(kTextPrimary, kBgSurface2, kBorder));
        infoLabel->setText(
            QString("%1 MB parsed and indexed in %2 s across %3 document%4")
                .arg(QString::number(totalData / 1024.0 / 1024.0, 'f', 2))
                .arg(duration / 1000.0, 0, 'f', 2)
                .arg(totalDocs)
                .arg(totalDocs == 1 ? "" : "s"));
        infoLabel->adjustSize();

        QPoint belowSearch = searchEdit->mapTo(this, QPoint(0, searchEdit->height() + 6));
        infoLabel->move(belowSearch);
        infoLabel->show();

        QTimer::singleShot(5000, infoLabel, &QLabel::deleteLater);
        watcher->deleteLater();
    });

    watcher->setFuture(future);
}

void MainWindow::onAddFilesClicked()
{
    QStringList files = QFileDialog::getOpenFileNames(
        this, "Select Files", "", "Documents (*.txt *.pdf *.docx)");

    if (files.isEmpty())
        return;

    setIndexingInProgress(true);

    auto future = QtConcurrent::run([this, files]() {
        auto start = std::chrono::high_resolution_clock::now();

        size_t oldCount = interface.getDocuments().size();

        for (const QString& f : files)
            interface.parseAndAddFile(f.toStdString());

        interface.reindex();

        const auto& allDocs = interface.getDocuments();
        std::vector<Document> newDocs(allDocs.begin() + oldCount, allDocs.end());

        size_t totalDocs = newDocs.size();
        size_t totalData = 0;
        for (const auto& doc : newDocs)
        {
            QFileInfo fi(QString::fromStdString(doc.getPath()));
            totalData += fi.size();
        }

        auto end = std::chrono::high_resolution_clock::now();
        auto duration = std::chrono::duration_cast<std::chrono::milliseconds>(end - start).count();

        return std::make_tuple(totalData, static_cast<long long>(duration), totalDocs);
    });

    auto* watcher = new QFutureWatcher<std::tuple<size_t, long long, size_t>>(this);

    connect(watcher, &QFutureWatcher<std::tuple<size_t, long long, size_t>>::finished, this, [this, watcher]() {
        auto [totalData, duration, totalDocs] = watcher->result();

        populateIndexTree();
        setIndexingInProgress(false);
        performSearch(searchEdit->text());

        QLabel* infoLabel = new QLabel(this);
        infoLabel->setStyleSheet(QString(
                                     "color: %1; background-color: %2; font-size: 10.5pt; padding: 6px 10px; border-radius: 8px; border: 1px solid %3;")
                                     .arg(kTextPrimary, kBgSurface2, kBorder));
        infoLabel->setText(
            QString("%1 MB parsed and indexed in %2 s across %3 document%4")
                .arg(QString::number(totalData / 1024.0 / 1024.0, 'f', 2))
                .arg(duration / 1000.0, 0, 'f', 2)
                .arg(totalDocs)
                .arg(totalDocs == 1 ? "" : "s"));
        infoLabel->adjustSize();

        QPoint belowSearch = searchEdit->mapTo(this, QPoint(0, searchEdit->height() + 6));
        infoLabel->move(belowSearch);
        infoLabel->show();

        QTimer::singleShot(5000, infoLabel, &QLabel::deleteLater);
        watcher->deleteLater();
    });

    watcher->setFuture(future);
}

void MainWindow::onSettingsClicked()
{
    QWidget* settingsWidget = new QWidget(this, Qt::Window | Qt::WindowStaysOnTopHint);
    settingsWidget->setObjectName("settingsPanel");
    settingsWidget->setWindowTitle("Search Settings");
    settingsWidget->setFixedSize(300, 250);

    QVBoxLayout* layout = new QVBoxLayout(settingsWidget);
    layout->setContentsMargins(18, 18, 18, 18);
    layout->setSpacing(10);

    QLabel* kLabel = new QLabel("Max results to display");
    kLabel->setObjectName("settingsLabel");
    QSpinBox* kSpin = new QSpinBox(settingsWidget);
    kSpin->setRange(1, 1000);
    kSpin->setValue(maxResults);

    layout->addWidget(kLabel);
    layout->addWidget(kSpin);

    QLabel* advancedLabel = new QLabel("Advanced: BM25 tuning");
    advancedLabel->setObjectName("settingsLabel");
    layout->addSpacing(6);
    layout->addWidget(advancedLabel);

    auto [currentK1, currentB] = interface.getBM25Params();

    QLabel* k1Hint = new QLabel("k1 — term frequency saturation");
    k1Hint->setObjectName("settingsHint");
    QDoubleSpinBox* k1Spin = new QDoubleSpinBox(settingsWidget);
    k1Spin->setRange(0.1, 3.0);
    k1Spin->setSingleStep(0.1);
    k1Spin->setDecimals(2);
    k1Spin->setValue(currentK1);
    layout->addWidget(k1Hint);
    layout->addWidget(k1Spin);

    QLabel* bHint = new QLabel("b — document length normalization");
    bHint->setObjectName("settingsHint");
    QDoubleSpinBox* bSpin = new QDoubleSpinBox(settingsWidget);
    bSpin->setRange(0.0, 1.0);
    bSpin->setSingleStep(0.05);
    bSpin->setDecimals(2);
    bSpin->setValue(currentB);
    layout->addWidget(bHint);
    layout->addWidget(bSpin);

    QPushButton* saveBtn = new QPushButton("Apply");
    saveBtn->setObjectName("applyBtn");
    saveBtn->setCursor(Qt::PointingHandCursor);
    layout->addWidget(saveBtn);

    connect(saveBtn, &QPushButton::clicked, this, [this, settingsWidget, kSpin, k1Spin, bSpin]() {
        maxResults = kSpin->value();
        interface.setBM25Params(k1Spin->value(), bSpin->value());
        settingsWidget->close();
        performSearch(searchEdit->text());
    });

    settingsWidget->show();
}

QWidget* MainWindow::buildResultCard(const SearchResult& res)
{
    QWidget* card = new QWidget();
    card->setObjectName("resultCard");
    card->setAttribute(Qt::WA_StyledBackground, true);
    card->setFixedHeight(78);

    QVBoxLayout* layout = new QVBoxLayout(card);
    layout->setContentsMargins(14, 10, 14, 8);
    layout->setSpacing(3);

    QHBoxLayout* topRow = new QHBoxLayout();
    topRow->setSpacing(8);

    QLabel* nameLabel = new QLabel(QString::fromStdString(res.name));
    nameLabel->setObjectName("resultName");

    QLabel* scoreLabel = new QLabel(QString("\u2605 %1").arg(res.score, 0, 'f', 2));
    scoreLabel->setObjectName("resultScore");
    scoreLabel->setAlignment(Qt::AlignRight | Qt::AlignVCenter);

    topRow->addWidget(nameLabel, 1);
    topRow->addWidget(scoreLabel);
    layout->addLayout(topRow);

    QLabel* snippetLabel = new QLabel(res.snippet.empty()
                                          ? "No preview available."
                                          : QString::fromStdString(res.snippet));
    snippetLabel->setObjectName("resultSnippet");
    snippetLabel->setWordWrap(false);
    snippetLabel->setTextFormat(Qt::RichText);
    layout->addWidget(snippetLabel);

    QString meta = QString("%1  \u00B7  %2 KB  \u00B7  %3 match%4")
                       .arg(QString::fromStdString(res.path))
                       .arg(res.size / 1024.0, 0, 'f', 1)
                       .arg(res.entries)
                       .arg(res.entries == 1 ? "" : "es");
    QLabel* metaLabel = new QLabel(meta);
    metaLabel->setObjectName("resultMeta");
    layout->addWidget(metaLabel);

    return card;
}

void MainWindow::performSearch(const QString& queryText)
{
    resultsList->clear();

    if (queryText.trimmed().isEmpty())
    {
        updateEmptyState();
        return;
    }

    std::string query = queryText.toStdString();
    bool phraseSearch = (query.size() >= 2 && query.front() == '"' && query.back() == '"');

    std::vector<SearchResult> results = interface.search(query, phraseSearch, static_cast<size_t>(maxResults));

    for (const auto& res : results)
    {
        QListWidgetItem* item = new QListWidgetItem(resultsList);
        QWidget* card = buildResultCard(res);
        item->setSizeHint(QSize(0, card->height() + 6));

        QString filePath = QString::fromStdString(res.path);
        item->setData(Qt::UserRole, filePath);
        item->setToolTip(filePath);

        resultsList->setItemWidget(item, card);
    }

    updateEmptyState();

    if (results.empty())
    {
        emptyStateLabel->setText("No matches for that search. Try a different term or check your indexed folders.");
    }
    else
    {
        emptyStateLabel->setText("Add a folder or a few files, then start typing to search.");
    }
}
