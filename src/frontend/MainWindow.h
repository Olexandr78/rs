#pragma once

#include "../library/GameEntry.h"

#include <QMainWindow>
#include <QStringList>
#include <QVector>

class QLabel;
class QListWidget;
class QPushButton;
class QStackedWidget;

class MainWindow final : public QMainWindow
{
    Q_OBJECT

public:
    explicit MainWindow(QWidget *parent = nullptr);

private:
    void buildInterface();
    void applyTheme();
    void setPage(int index);
    void addGameFolder();
    void rescanLibrary();
    void showSelectedGame();
    void importGameToSavedLibrary();
    void showDiscDrives();
    void manageMemoryCards();
    void rescanSavedGames();

    QStringList m_gameFolders;
    QVector<GameEntry> m_games;

    QListWidget *m_gameList = nullptr;
    QListWidget *m_savedGameList = nullptr;
    QVector<GameEntry> m_savedGames;
    QLabel *m_gameTitle = nullptr;
    QLabel *m_gamePath = nullptr;
    QLabel *m_status = nullptr;
    QLabel *m_pageTitle = nullptr;
    QStackedWidget *m_pages = nullptr;
    QPushButton *m_startButton = nullptr;
};
