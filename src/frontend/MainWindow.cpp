#include "MainWindow.h"

#include "../library/GameScanner.h"
#include "../storage/DiscDriveManager.h"
#include "../storage/MemoryCardManager.h"

#include <QDir>
#include <QAction>
#include <QDesktopServices>
#include <QMenuBar>
#include <QStorageInfo>
#include <QStandardPaths>
#include <QUrl>
#include <QFileDialog>
#include <QFileInfo>
#include <QFile>
#include <QHBoxLayout>
#include <QLabel>
#include <QListWidget>
#include <QMessageBox>
#include <QInputDialog>
#include <QLineEdit>
#include <QRegularExpression>
#include <QPushButton>
#include <QSettings>
#include <QSizePolicy>
#include <QSplitter>
#include <QStackedWidget>
#include <QVBoxLayout>
#include <QWidget>

MainWindow::MainWindow(QWidget *parent)
    : QMainWindow(parent)
{
    QSettings settings;
    m_gameFolders = settings.value("library/folders").toStringList();

    buildInterface();

    auto *mediaMenu = menuBar()->addMenu("MEDIA");
    mediaMenu->addAction("Open disc drive status", this, &MainWindow::showDiscDrives);
    mediaMenu->addAction("Import game to Saved Games…", this, &MainWindow::importGameToSavedLibrary);
    mediaMenu->addAction("PS1 Memory Cards (.mc)…", this, &MainWindow::manageMemoryCards);

    applyTheme();
    rescanLibrary();
    rescanSavedGames();

    resize(1180, 720);
    setMinimumSize(850, 540);
    setWindowTitle("RetroStation");
}

void MainWindow::buildInterface()
{
    auto *root = new QWidget(this);
    auto *rootLayout = new QVBoxLayout(root);
    rootLayout->setContentsMargins(34, 24, 34, 24);
    rootLayout->setSpacing(18);

    auto *top = new QHBoxLayout;
    auto *brand = new QLabel("RETROSTATION", root);
    brand->setObjectName("brand");
    auto *tagline = new QLabel("PLAYSTATION EXPERIENCE", root);
    tagline->setObjectName("tagline");
    top->addWidget(brand);
    top->addSpacing(18);
    top->addWidget(tagline);
    top->addStretch();

    auto *nav = new QHBoxLayout;
    nav->setSpacing(8);
    const QStringList labels = {
        "PS1 GAMES", "PS2 GAMES", "SAVED GAMES", "RECENT", "SETTINGS"
    };

    for (int i = 0; i < labels.size(); ++i) {
        auto *button = new QPushButton(labels.at(i), root);
        button->setObjectName("navButton");
        button->setCheckable(true);
        button->setChecked(i == 0);
        connect(button, &QPushButton::clicked, this, [this, i, nav]() {
            setPage(i);
            for (int j = 0; j < nav->count(); ++j) {
                if (auto *item = qobject_cast<QPushButton *>(nav->itemAt(j)->widget()))
                    item->setChecked(j == i);
            }
        });
        nav->addWidget(button);
    }

    m_pages = new QStackedWidget(root);

    // PS1 library page
    auto *libraryPage = new QWidget(m_pages);
    auto *libraryLayout = new QVBoxLayout(libraryPage);
    libraryLayout->setContentsMargins(0, 10, 0, 0);
    libraryLayout->setSpacing(14);

    auto *heading = new QHBoxLayout;
    auto *headingLabel = new QLabel("YOUR GAME LIBRARY", libraryPage);
    headingLabel->setObjectName("sectionTitle");
    auto *addFolder = new QPushButton("+ ADD FOLDER", libraryPage);
    auto *scan = new QPushButton("RESCAN", libraryPage);
    addFolder->setObjectName("actionButton");
    scan->setObjectName("actionButton");
    connect(addFolder, &QPushButton::clicked, this, &MainWindow::addGameFolder);
    connect(scan, &QPushButton::clicked, this, &MainWindow::rescanLibrary);
    heading->addWidget(headingLabel);
    heading->addStretch();
    heading->addWidget(addFolder);
    heading->addWidget(scan);
    libraryLayout->addLayout(heading);

    auto *splitter = new QSplitter(Qt::Horizontal, libraryPage);
    m_gameList = new QListWidget(splitter);
    m_gameList->setObjectName("gameList");
    m_gameList->setMinimumWidth(340);
    m_gameList->setSpacing(5);

    auto *details = new QWidget(splitter);
    auto *detailsLayout = new QVBoxLayout(details);
    detailsLayout->setContentsMargins(28, 24, 28, 24);
    detailsLayout->addStretch();

    m_gameTitle = new QLabel("Select a game", details);
    m_gameTitle->setObjectName("gameTitle");
    m_gameTitle->setWordWrap(true);
    m_gamePath = new QLabel("Your scanned games will appear here.", details);
    m_gamePath->setObjectName("muted");
    m_gamePath->setWordWrap(true);
    m_status = new QLabel("LIBRARY READY", details);
    m_status->setObjectName("status");
    m_startButton = new QPushButton("EMULATION BACKEND NOT CONNECTED", details);
    m_startButton->setObjectName("disabledAction");
    m_startButton->setEnabled(false);

    detailsLayout->addWidget(m_gameTitle);
    detailsLayout->addSpacing(12);
    detailsLayout->addWidget(m_gamePath);
    detailsLayout->addSpacing(20);
    detailsLayout->addWidget(m_status);
    detailsLayout->addSpacing(20);
    detailsLayout->addWidget(m_startButton);
    detailsLayout->addStretch();

    splitter->addWidget(m_gameList);
    splitter->addWidget(details);
    splitter->setStretchFactor(0, 1);
    splitter->setStretchFactor(1, 2);
    libraryLayout->addWidget(splitter, 1);

    connect(m_gameList, &QListWidget::currentRowChanged,
            this, [this](int) { showSelectedGame(); });

    m_pages->addWidget(libraryPage);

    // PS2 page: clearly report the actual backend limitation.
    auto *ps2Page = new QWidget(m_pages);
    auto *ps2Layout = new QVBoxLayout(ps2Page);
    ps2Layout->setContentsMargins(36, 36, 36, 36);
    ps2Layout->addStretch();
    auto *ps2Title = new QLabel("PLAYSTATION 2", ps2Page);
    ps2Title->setObjectName("gameTitle");
    auto *ps2Info = new QLabel(
        "PS2 emulation is not available yet. Upstream DuckStation is a "
        "PlayStation 1 emulator and does not emulate PS2. RetroStation "
        "will only enable this page when a real PS2-capable backend is "
        "implemented and tested.",
        ps2Page);
    ps2Info->setObjectName("muted");
    ps2Info->setWordWrap(true);
    ps2Info->setMaximumWidth(680);
    ps2Layout->addWidget(ps2Title);
    ps2Layout->addSpacing(16);
    ps2Layout->addWidget(ps2Info);
    ps2Layout->addStretch();
    m_pages->addWidget(ps2Page);

    // Saved Games page: imported copies are kept separately from removable media.
    auto *savedPage = new QWidget(m_pages);
    auto *savedLayout = new QVBoxLayout(savedPage);
    savedLayout->setContentsMargins(0, 10, 0, 0);
    auto *savedHeading = new QHBoxLayout;
    auto *savedTitle = new QLabel("YOUR SAVED GAMES", savedPage);
    savedTitle->setObjectName("sectionTitle");
    auto *savedImport = new QPushButton("+ IMPORT GAME", savedPage);
    savedImport->setObjectName("actionButton");
    connect(savedImport, &QPushButton::clicked, this, &MainWindow::importGameToSavedLibrary);
    savedHeading->addWidget(savedTitle);
    savedHeading->addStretch();
    savedHeading->addWidget(savedImport);
    savedLayout->addLayout(savedHeading);
    m_savedGameList = new QListWidget(savedPage);
    m_savedGameList->setObjectName("gameList");
    savedLayout->addWidget(m_savedGameList, 1);
    m_pages->addWidget(savedPage);

    // Recent page
    auto *recentPage = new QWidget(m_pages);
    auto *recentLayout = new QVBoxLayout(recentPage);
    recentLayout->setContentsMargins(36, 36, 36, 36);
    auto *recentText = new QLabel(
        "Recently played games will be shown here once an emulator backend is connected.",
        recentPage);
    recentText->setObjectName("muted");
    recentText->setWordWrap(true);
    recentLayout->addWidget(recentText);
    recentLayout->addStretch();
    m_pages->addWidget(recentPage);

    // Settings page
    auto *settingsPage = new QWidget(m_pages);
    auto *settingsLayout = new QVBoxLayout(settingsPage);
    settingsLayout->setContentsMargins(36, 36, 36, 36);
    auto *settingsTitle = new QLabel("SETTINGS", settingsPage);
    settingsTitle->setObjectName("sectionTitle");
    auto *settingsText = new QLabel(
        "Library folders are saved automatically. BIOS selection, video, "
        "audio and controller settings will appear when their real backend "
        "services are implemented.",
        settingsPage);
    settingsText->setObjectName("muted");
    settingsText->setWordWrap(true);
    settingsText->setMaximumWidth(700);
    settingsLayout->addWidget(settingsTitle);
    settingsLayout->addSpacing(12);
    settingsLayout->addWidget(settingsText);
    settingsLayout->addStretch();
    m_pages->addWidget(settingsPage);

    rootLayout->addLayout(top);
    rootLayout->addLayout(nav);
    rootLayout->addWidget(m_pages, 1);

    auto *footer = new QLabel(
        "CROSS-PLATFORM  •  C++20  •  QT 6     |     EARLY DEVELOPMENT",
        root);
    footer->setObjectName("footer");
    rootLayout->addWidget(footer);

    setCentralWidget(root);
}

void MainWindow::applyTheme()
{
    setStyleSheet(R"(
        QMainWindow, QWidget {
            background-color: #07172d;
            color: #eef6ff;
            font-family: "Segoe UI", "Noto Sans", sans-serif;
            font-size: 13px;
        }
        QLabel#brand {
            color: #ffffff;
            font-size: 25px;
            font-weight: 800;
            letter-spacing: 3px;
        }
        QLabel#tagline, QLabel#footer {
            color: #82a8ce;
            font-size: 10px;
            letter-spacing: 2px;
        }
        QLabel#sectionTitle {
            color: #d9edff;
            font-size: 16px;
            font-weight: 700;
            letter-spacing: 2px;
        }
        QLabel#gameTitle {
            color: #ffffff;
            font-size: 27px;
            font-weight: 700;
        }
        QLabel#muted {
            color: #9bb2ca;
            font-size: 14px;
        }
        QLabel#status {
            color: #77d8ff;
            font-size: 11px;
            font-weight: 700;
            letter-spacing: 2px;
        }
        QPushButton#navButton {
            background: transparent;
            color: #91abc7;
            border: 1px solid #254463;
            border-radius: 5px;
            padding: 11px 17px;
            font-size: 11px;
            font-weight: 700;
            letter-spacing: 1px;
        }
        QPushButton#navButton:hover, QPushButton#navButton:checked {
            background: #174d7b;
            color: white;
            border: 1px solid #52c7ff;
        }
        QPushButton#actionButton {
            background: #123b61;
            color: #e8f6ff;
            border: 1px solid #28628f;
            border-radius: 4px;
            padding: 9px 13px;
            font-size: 10px;
            font-weight: 700;
        }
        QPushButton#actionButton:hover {
            background: #1b5a89;
        }
        QPushButton#disabledAction {
            background: #26384c;
            color: #91a2b4;
            border: 1px solid #3b5066;
            border-radius: 4px;
            padding: 12px;
            font-size: 10px;
            font-weight: 700;
        }
        QListWidget#gameList {
            background: rgba(8, 30, 54, 220);
            border: 1px solid #234565;
            border-radius: 7px;
            padding: 8px;
            outline: none;
        }
        QListWidget#gameList::item {
            background: #102b49;
            color: #dcecff;
            border: 1px solid #1c4163;
            border-radius: 4px;
            padding: 13px;
            margin: 3px;
        }
        QListWidget#gameList::item:selected {
            background: #176093;
            border: 1px solid #62d0ff;
            color: white;
        }
        QSplitter::handle {
            background: #183957;
            width: 3px;
        }
    )");
}

void MainWindow::setPage(int index)
{
    if (m_pages)
        m_pages->setCurrentIndex(index);
}

void MainWindow::addGameFolder()
{
    const QString folder = QFileDialog::getExistingDirectory(
        this, "Choose a folder containing PlayStation game images");

    if (folder.isEmpty())
        return;

    const QString normalized = QDir::cleanPath(folder);
    if (!m_gameFolders.contains(normalized)) {
        m_gameFolders.append(normalized);
        QSettings settings;
        settings.setValue("library/folders", m_gameFolders);
    }

    rescanLibrary();
}

void MainWindow::rescanLibrary()
{
    GameScanner scanner;
    m_games = scanner.scan(m_gameFolders);

    m_gameList->clear();
    for (const GameEntry &game : m_games) {
        const QString label = QString("%1    [%2]")
                                  .arg(game.title, game.extension.toUpper());
        m_gameList->addItem(label);
    }

    if (m_games.isEmpty()) {
        m_gameTitle->setText("No games found");
        m_gamePath->setText(
            "Use + ADD FOLDER to select a directory containing game images. "
            "The library scanner indexes files; game execution is not "
            "available until a real emulator backend is integrated.");
        m_status->setText("0 GAMES FOUND");
    } else {
        m_status->setText(QString("%1 GAME FILE(S) FOUND").arg(m_games.size()));
        m_gameList->setCurrentRow(0);
    }
}

void MainWindow::showSelectedGame()
{
    const int row = m_gameList->currentRow();
    if (row < 0 || row >= m_games.size())
        return;

    const GameEntry &game = m_games.at(row);
    m_gameTitle->setText(game.title);
    m_gamePath->setText(
        QString("%1\n\nFormat: %2\nSize: %3 MB")
            .arg(game.filePath,
                 game.extension.toUpper(),
                 QString::number(game.fileSize / (1024.0 * 1024.0), 'f', 2)));
    m_status->setText("IMAGE INDEXED  •  CORE NOT CONNECTED");
}


void MainWindow::importGameToSavedLibrary()
{
    const QString source = QFileDialog::getOpenFileName(
        this, "Import a game image into Saved Games", {},
        "PlayStation game images (*.cue *.bin *.chd *.iso *.img *.pbp *.m3u *.cso *.mdf *.nrg);;All files (*)");
    if (source.isEmpty())
        return;

    const QString destinationDir = QStandardPaths::writableLocation(
        QStandardPaths::AppDataLocation) + "/Saved Games";
    if (!QDir().mkpath(destinationDir)) {
        QMessageBox::critical(this, "Import failed", "Could not create the Saved Games folder.");
        return;
    }

    // CUE files refer to separate track files. Import the complete set,
    // not just the small text index, or the saved copy will be unusable.
    const QFileInfo selected(source);
    QStringList filesToCopy;
    if (selected.suffix().compare("cue", Qt::CaseInsensitive) == 0) {
        QFile cue(source);
        if (!cue.open(QIODevice::ReadOnly | QIODevice::Text)) {
            QMessageBox::critical(this, "Import failed", "Could not read the CUE sheet.");
            return;
        }
        const QString cueText = QString::fromUtf8(cue.readAll());
        const QRegularExpression fileLine(
            R"(^\s*FILE\s+"?([^"\r\n]+?)"?\s+(?:BINARY|MOTOROLA|WAVE)\s*$)",
            QRegularExpression::CaseInsensitiveOption | QRegularExpression::MultilineOption);
        auto it = fileLine.globalMatch(cueText);
        while (it.hasNext()) {
            const QString relativeTrack = it.next().captured(1).trimmed();
            const QString trackPath = QDir(selected.absolutePath()).filePath(relativeTrack);
            if (!QFileInfo::exists(trackPath)) {
                QMessageBox::critical(this, "Import failed",
                    "The CUE references a missing track:\n" + trackPath);
                return;
            }
            if (!filesToCopy.contains(trackPath))
                filesToCopy.append(trackPath);
        }
        if (filesToCopy.isEmpty()) {
            QMessageBox::critical(this, "Import failed", "No FILE tracks were found in this CUE sheet.");
            return;
        }
        filesToCopy.append(source);
    } else {
        filesToCopy.append(source);
        if (selected.suffix().compare("bin", Qt::CaseInsensitive) == 0) {
            const QString cuePath = selected.absolutePath() + "/" + selected.completeBaseName() + ".cue";
            if (QFileInfo::exists(cuePath))
                filesToCopy.append(cuePath);
        }
    }

    QStringList createdFiles;
    for (const QString &inputPath : filesToCopy) {
        const QString outputPath = destinationDir + "/" + QFileInfo(inputPath).fileName();
        if (QFileInfo::exists(outputPath)) {
            for (const QString &created : createdFiles)
                QFile::remove(created);
            QMessageBox::warning(this, "Already imported",
                "A file named " + QFileInfo(inputPath).fileName()
                + " already exists. Nothing was overwritten.");
            return;
        }
        if (!QFile::copy(inputPath, outputPath)) {
            for (const QString &created : createdFiles)
                QFile::remove(created);
            QMessageBox::critical(this, "Import failed",
                "Could not copy " + inputPath + ". Check free disk space and permissions.");
            return;
        }
        createdFiles.append(outputPath);
    }

    if (!m_gameFolders.contains(destinationDir)) {
        m_gameFolders.append(destinationDir);
        QSettings settings;
        settings.setValue("library/folders", m_gameFolders);
    }
    rescanLibrary();
    rescanSavedGames();
    QMessageBox::information(this, "Game imported",
        QString("Copied %1 file(s) into Saved Games. The original files were not changed.")
            .arg(createdFiles.size()));
}

void MainWindow::showDiscDrives()
{
    DiscDriveManager manager;
    const auto drives = manager.opticalDrives();
    QString message;
    for (const QStorageInfo &drive : drives)
        message += QString("%1  (%2)\\n").arg(drive.rootPath(), drive.name());

    if (message.isEmpty())
        message = "No mounted optical-media volume was detected.";

    message += "\\nDirect play from a physical PlayStation disc still requires the PS1 emulator core. "
               "RetroStation does not yet contain that core, so it will not pretend that a detected drive can already run a game.";
    QMessageBox::information(this, "Disc drive", message);
}

void MainWindow::manageMemoryCards()
{
    MemoryCardManager manager;
    const QStringList actions = {"Create blank .mc", "Import .mc", "Export .mc", "Open card folder"};
    bool accepted = false;
    const QString action = QInputDialog::getItem(this, "PS1 Memory Cards",
        "Choose an operation:", actions, 0, false, &accepted);
    if (!accepted) return;

    if (action == actions.at(0)) {
        const QString name = QInputDialog::getText(this, "Create card", "Card name:",
            QLineEdit::Normal, "Memory Card 1", &accepted);
        if (!accepted || name.trimmed().isEmpty()) return;
        const QString path = manager.createCard(name);
        if (path.isEmpty()) QMessageBox::critical(this, "Memory Card", "Could not create the file.");
        else QMessageBox::information(this, "Created", "128 KiB PS1 card created:\n" + path);
        return;
    }
    if (action == actions.at(1)) {
        const QString source = QFileDialog::getOpenFileName(this, "Import memory card", {}, "PS1 cards (*.mc)");
        if (source.isEmpty()) return;
        if (!manager.isValidCard(source)) {
            QMessageBox::warning(this, "Invalid card", "Expected a 131072-byte raw PS1 card with MC signature.");
            return;
        }
        QString dest = manager.cardsDirectory() + "/" + QFileInfo(source).fileName();
        const QString base = QFileInfo(source).completeBaseName();
        for (int n = 2; QFileInfo::exists(dest); ++n)
            dest = manager.cardsDirectory() + "/" + base + " (" + QString::number(n) + ").mc";
        if (!QFile::copy(source, dest)) QMessageBox::critical(this, "Import", "Copy failed.");
        else QMessageBox::information(this, "Imported", dest);
        return;
    }
    if (action == actions.at(2)) {
        const QStringList cards = manager.cards();
        if (cards.isEmpty()) { QMessageBox::information(this, "Export", "No cards found."); return; }
        const QString card = QInputDialog::getItem(this, "Export", "Select card:", cards, 0, false, &accepted);
        if (!accepted) return;
        const QString target = QFileDialog::getSaveFileName(this, "Export .mc", card, "PS1 cards (*.mc)");
        if (target.isEmpty()) return;
        if (!QFile::copy(manager.cardsDirectory() + "/" + card, target))
            QMessageBox::critical(this, "Export", "Could not export the card (target may already exist).");
        else QMessageBox::information(this, "Exported", target);
        return;
    }
    QDesktopServices::openUrl(QUrl::fromLocalFile(manager.cardsDirectory()));
}

void MainWindow::rescanSavedGames()
{
    const QString folder = QStandardPaths::writableLocation(
        QStandardPaths::AppDataLocation) + "/Saved Games";
    GameScanner scanner;
    m_savedGames = scanner.scan({folder});
    if (!m_savedGameList)
        return;
    m_savedGameList->clear();
    for (const GameEntry &game : m_savedGames) {
        m_savedGameList->addItem(QString("%1    [%2]").arg(
            game.title, game.extension.toUpper()));
    }
    if (m_savedGames.isEmpty())
        m_savedGameList->addItem("No saved games yet — use + IMPORT GAME.");
}
