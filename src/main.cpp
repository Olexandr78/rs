#include <QApplication>
#include <QAction>
#include <QCheckBox>
#include <QComboBox>
#include <QKeySequenceEdit>
#include <QDialog>
#include <QDialogButtonBox>
#include <QFormLayout>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QLineEdit>
#include <QPushButton>
#include <QResizeEvent>
#include <QStackedWidget>
#include <QPainterPath>
#include <QLinearGradient>
#include <QFrame>
#include <functional>
#include <utility>
#include <cmath>
#include <QAudioFormat>
#include <QAudioSink>
#include <QDir>
#include <QFile>
#include <QFileDialog>
#include <QImage>
#include <QKeyEvent>
#include <QLabel>
#include <QMainWindow>
#include <QMessageBox>
#include <QPainter>
#include <QStandardPaths>
#include <QTimer>
#include <QToolBar>
#include <QVBoxLayout>
#include <QWidget>
#include <QLibrary>
#include <QSettings>
#include <QSet>
#include <QDateTime>
#include <QElapsedTimer>
#include <QFileInfo>
#include <QMenuBar>
#include <QStatusBar>
#include <QAudioDevice>
#include <QMediaDevices>
#include <QDockWidget>
#include <QListWidget>
#include <QDirIterator>
#include <QRegularExpression>
#include <QInputDialog>
#include <QDesktopServices>
#include <QUrl>
#include <QEvent>
#include <QHash>
#include <QSaveFile>
#include <QProcess>
#include <QProgressDialog>
#include <QTemporaryDir>
#include <memory>
#include <cstring>
#include <limits>
#ifdef Q_OS_WIN
#ifndef _AMD64_
#define _AMD64_
#endif
#define NOMINMAX
#include <Windows.h>
#include <ntddcdrm.h>
#include <Xinput.h>
#ifndef DIRECTINPUT_VERSION
#define DIRECTINPUT_VERSION 0x0800
#endif
#include <dinput.h>
#elif defined(Q_OS_LINUX)
#include <cerrno>
#include <fcntl.h>
#include <unistd.h>
#include <linux/joystick.h>
#endif

#include "libretro.h"

struct retro_vfs_file_handle {
    QString path;
    QString key;
    QByteArray pathUtf8;
    qint64 position = 0;
    QFile file;
    bool memoryBacked = false;
};
struct retro_vfs_dir_handle {
    QFileInfoList entries;
    int index = -1;
    QFileInfo current;
    QByteArray currentName;
    QStringList virtualNames;
    bool virtualDirectory = false;
};
static QHash<QString,QByteArray> *g_discRamFiles = nullptr;

static QString rsVfsKey(const QString &path) {
    QString key = QDir::cleanPath(QFileInfo(path).absoluteFilePath());
#ifdef Q_OS_WIN
    key = key.toCaseFolded();
#endif
    return key;
}
static struct retro_vfs_file_handle *RETRO_CALLCONV rsVfsOpen(const char *path, unsigned mode, unsigned) {
    if (!path || !(mode & (RETRO_VFS_FILE_ACCESS_READ | RETRO_VFS_FILE_ACCESS_WRITE))) return nullptr;
    auto *handle = new retro_vfs_file_handle;
    handle->path = QDir::fromNativeSeparators(QString::fromUtf8(path));
    handle->key = rsVfsKey(handle->path);
    handle->pathUtf8 = QString::fromUtf8(path).toUtf8();
    const bool readOnly = (mode & RETRO_VFS_FILE_ACCESS_READ) &&
                          !(mode & RETRO_VFS_FILE_ACCESS_WRITE);
    if (readOnly && g_discRamFiles) {
        auto it = g_discRamFiles->constFind(handle->key);
        if (it == g_discRamFiles->cend() || handle->path.startsWith("ram://", Qt::CaseInsensitive)) {
            const QString wantedName = QFileInfo(handle->path).fileName();
            for (auto candidate = g_discRamFiles->cbegin(); candidate != g_discRamFiles->cend(); ++candidate) {
                if (QFileInfo(candidate.key()).fileName().compare(wantedName, Qt::CaseInsensitive) == 0) {
                    handle->key = candidate.key();
                    it = candidate;
                    break;
                }
            }
        }
        if (it != g_discRamFiles->cend()) {
            handle->memoryBacked = true;
            return handle;
        }
    }
    handle->file.setFileName(handle->path);
    QIODevice::OpenMode flags = QIODevice::NotOpen;
    if ((mode & RETRO_VFS_FILE_ACCESS_READ) && (mode & RETRO_VFS_FILE_ACCESS_WRITE))
        flags = QIODevice::ReadWrite;
    else if (mode & RETRO_VFS_FILE_ACCESS_READ)
        flags = QIODevice::ReadOnly;
    else
        flags = QIODevice::WriteOnly;
    if ((mode & RETRO_VFS_FILE_ACCESS_WRITE) && !(mode & RETRO_VFS_FILE_ACCESS_UPDATE_EXISTING))
        flags |= QIODevice::Truncate;
    if (!handle->file.open(flags)) {
        delete handle;
        return nullptr;
    }
    return handle;
}
static const char *RETRO_CALLCONV rsVfsGetPath(struct retro_vfs_file_handle *stream) {
    return stream ? stream->pathUtf8.constData() : nullptr;
}
static int RETRO_CALLCONV rsVfsClose(struct retro_vfs_file_handle *stream) {
    if (!stream) return -1;
    if (stream->file.isOpen()) stream->file.close();
    delete stream;
    return 0;
}
static int64_t RETRO_CALLCONV rsVfsSize(struct retro_vfs_file_handle *stream) {
    if (!stream) return -1;
    if (stream->memoryBacked && g_discRamFiles) {
        const auto it = g_discRamFiles->constFind(stream->key);
        return it == g_discRamFiles->cend() ? -1 : int64_t(it.value().size());
    }
    return stream->file.size();
}
static int64_t RETRO_CALLCONV rsVfsTell(struct retro_vfs_file_handle *stream) {
    if (!stream) return -1;
    return stream->memoryBacked ? stream->position : stream->file.pos();
}
static int64_t RETRO_CALLCONV rsVfsSeek(struct retro_vfs_file_handle *stream, int64_t offset, int origin) {
    if (!stream) return -1;
    if (!stream->memoryBacked) {
        qint64 target = offset;
        if (origin == RETRO_VFS_SEEK_POSITION_CURRENT) target += stream->file.pos();
        else if (origin == RETRO_VFS_SEEK_POSITION_END) target += stream->file.size();
        else if (origin != RETRO_VFS_SEEK_POSITION_START) return -1;
        return stream->file.seek(target) ? stream->file.pos() : -1;
    }
    qint64 target = offset;
    if (origin == RETRO_VFS_SEEK_POSITION_CURRENT) target += stream->position;
    else if (origin == RETRO_VFS_SEEK_POSITION_END) target += rsVfsSize(stream);
    else if (origin != RETRO_VFS_SEEK_POSITION_START) return -1;
    if (target < 0) return -1;
    stream->position = target;
    return target;
}
static int64_t RETRO_CALLCONV rsVfsRead(struct retro_vfs_file_handle *stream, void *buffer, uint64_t length) {
    if (!stream || !buffer) return -1;
    const qint64 request = qint64(qMin<uint64_t>(length, uint64_t(std::numeric_limits<qint64>::max())));
    if (!stream->memoryBacked) return stream->file.read(static_cast<char *>(buffer), request);
    if (!g_discRamFiles) return -1;
    const auto it = g_discRamFiles->constFind(stream->key);
    if (it == g_discRamFiles->cend() || stream->position < 0) return -1;
    const QByteArray &bytes = it.value();
    if (stream->position >= bytes.size()) return 0;
    const qint64 count = qMin<qint64>(request, bytes.size() - stream->position);
    std::memcpy(buffer, bytes.constData() + stream->position, size_t(count));
    stream->position += count;
    return count;
}
static int64_t RETRO_CALLCONV rsVfsWrite(struct retro_vfs_file_handle *stream, const void *buffer, uint64_t length) {
    if (!stream || stream->memoryBacked || !buffer) return -1;
    return stream->file.write(static_cast<const char *>(buffer),
        qint64(qMin<uint64_t>(length, uint64_t(std::numeric_limits<qint64>::max()))));
}
static int64_t RETRO_CALLCONV rsVfsTruncate(struct retro_vfs_file_handle *stream, int64_t length) {
    if (!stream || stream->memoryBacked || length < 0) return -1;
    return stream->file.resize(length) ? length : -1;
}
static int RETRO_CALLCONV rsVfsFlush(struct retro_vfs_file_handle *stream) {
    if (!stream) return -1;
    return stream->memoryBacked || stream->file.flush() ? 0 : -1;
}
static int RETRO_CALLCONV rsVfsRemove(const char *path) {
    return path && QFile::remove(QString::fromUtf8(path)) ? 0 : -1;
}
static int RETRO_CALLCONV rsVfsRename(const char *oldPath, const char *newPath) {
    return oldPath && newPath && QFile::rename(QString::fromUtf8(oldPath), QString::fromUtf8(newPath)) ? 0 : -1;
}
static int RETRO_CALLCONV rsVfsStat(const char *path, int32_t *size) {
    if (!path) return 0;
    const QString value = QString::fromUtf8(path);
    const QString key = rsVfsKey(value);
    if (g_discRamFiles) {
        auto it = g_discRamFiles->constFind(key);
        if (it == g_discRamFiles->cend() || value.startsWith("ram://", Qt::CaseInsensitive)) {
            const QString wantedName = QFileInfo(value).fileName();
            for (auto candidate = g_discRamFiles->cbegin(); candidate != g_discRamFiles->cend(); ++candidate) {
                if (QFileInfo(candidate.key()).fileName().compare(wantedName, Qt::CaseInsensitive) == 0) {
                    it = candidate;
                    break;
                }
            }
        }
        if (it != g_discRamFiles->cend()) {
            if (size) *size = int32_t(qMin<qint64>(it.value().size(), std::numeric_limits<int32_t>::max()));
            return RETRO_VFS_STAT_IS_VALID;
        }
    }
    const QFileInfo info(value);
    if (!info.exists()) return 0;
    if (size) *size = int32_t(qMin<qint64>(info.size(), std::numeric_limits<int32_t>::max()));
    return RETRO_VFS_STAT_IS_VALID | (info.isDir() ? RETRO_VFS_STAT_IS_DIRECTORY : 0);
}
static int RETRO_CALLCONV rsVfsMkdir(const char *path) {
    if (!path) return -1;
    const QString value = QString::fromUtf8(path);
    if (QFileInfo(value).isDir()) return -2;
    return QDir().mkpath(value) ? 0 : -1;
}
static struct retro_vfs_dir_handle *RETRO_CALLCONV rsVfsOpenDir(const char *path, bool includeHidden) {
    if (!path) return nullptr;
    const QString directory = QString::fromUtf8(path);
    auto *handle = new retro_vfs_dir_handle;
    if (directory.startsWith("ram://", Qt::CaseInsensitive) && g_discRamFiles) {
        handle->virtualDirectory = true;
        for (auto it = g_discRamFiles->cbegin(); it != g_discRamFiles->cend(); ++it) {
            const QString name = QFileInfo(it.key()).fileName();
            if (includeHidden || !name.startsWith('.')) handle->virtualNames.append(name);
        }
        handle->virtualNames.removeDuplicates();
        handle->virtualNames.sort(Qt::CaseInsensitive);
        return handle;
    }
    if (!QFileInfo(directory).isDir()) {
        delete handle;
        return nullptr;
    }
    QDir::Filters filters = QDir::AllEntries | QDir::NoDotAndDotDot | QDir::System;
    if (includeHidden) filters |= QDir::Hidden;
    handle->entries = QDir(directory).entryInfoList(filters, QDir::Name);
    return handle;
}
static bool RETRO_CALLCONV rsVfsReadDir(struct retro_vfs_dir_handle *stream) {
    if (!stream) return false;
    if (stream->virtualDirectory) {
        if (stream->index + 1 >= stream->virtualNames.size()) return false;
        stream->currentName = stream->virtualNames.at(++stream->index).toUtf8();
        return true;
    }
    if (stream->index + 1 >= stream->entries.size()) return false;
    stream->current = stream->entries.at(++stream->index);
    stream->currentName = stream->current.fileName().toUtf8();
    return true;
}
static const char *RETRO_CALLCONV rsVfsDirName(struct retro_vfs_dir_handle *stream) {
    return stream ? stream->currentName.constData() : nullptr;
}
static bool RETRO_CALLCONV rsVfsDirIsDir(struct retro_vfs_dir_handle *stream) {
    return stream && !stream->virtualDirectory && stream->current.isDir();
}
static int RETRO_CALLCONV rsVfsCloseDir(struct retro_vfs_dir_handle *stream) {
    if (!stream) return -1;
    delete stream;
    return 0;
}
static retro_vfs_interface g_retroVfs{};
static void rsInitVfs() {
    static bool initialized = false;
    if (initialized) return;
    g_retroVfs.get_path = rsVfsGetPath;
    g_retroVfs.open = rsVfsOpen;
    g_retroVfs.close = rsVfsClose;
    g_retroVfs.size = rsVfsSize;
    g_retroVfs.tell = rsVfsTell;
    g_retroVfs.seek = rsVfsSeek;
    g_retroVfs.truncate = rsVfsTruncate;
    g_retroVfs.read = rsVfsRead;
    g_retroVfs.write = rsVfsWrite;
    g_retroVfs.flush = rsVfsFlush;
    g_retroVfs.remove = rsVfsRemove;
    g_retroVfs.rename = rsVfsRename;
    g_retroVfs.stat = rsVfsStat;
    g_retroVfs.mkdir = rsVfsMkdir;
    g_retroVfs.opendir = rsVfsOpenDir;
    g_retroVfs.readdir = rsVfsReadDir;
    g_retroVfs.dirent_get_name = rsVfsDirName;
    g_retroVfs.dirent_is_dir = rsVfsDirIsDir;
    g_retroVfs.closedir = rsVfsCloseDir;
    initialized = true;
}

class RetroStationWindow;
namespace {
RetroStationWindow *g_window = nullptr;
QSet<int> g_keys;
QHash<QString,QByteArray> g_coreVariables;
QByteArray g_systemPath;
QByteArray g_savePath;
retro_pixel_format g_pixelFormat = RETRO_PIXEL_FORMAT_XRGB8888;

bool RETRO_CALLCONV environmentCallback(unsigned command, void *data);
void RETRO_CALLCONV videoCallback(const void *data, unsigned width, unsigned height, size_t pitch);
void RETRO_CALLCONV audioCallback(int16_t left, int16_t right);
size_t RETRO_CALLCONV audioBatchCallback(const int16_t *data, size_t frames);
void RETRO_CALLCONV inputPollCallback();
int16_t RETRO_CALLCONV inputStateCallback(unsigned port, unsigned device, unsigned index, unsigned id);
}

class VideoSurface final : public QWidget {
public:
    explicit VideoSurface(QWidget *parent = nullptr) : QWidget(parent) {
        setMinimumSize(640, 480);
        setFocusPolicy(Qt::StrongFocus);
        setStyleSheet("background:#080a10;");
        returnButton_ = new QPushButton("↩ В меню", this);
        returnButton_->setStyleSheet("QPushButton{background:rgba(8,35,76,220);color:white;border:1px solid #8ecbff;border-radius:6px;padding:8px 14px;font-weight:bold;}QPushButton:hover{background:#27649b;}");
        returnButton_->hide();
        connect(returnButton_, &QPushButton::clicked, this, [this] { if (returnHandler_) returnHandler_(); });
    }

    void present(const QImage &frame) {
        frame_ = frame;
        ++fpsFrames_;
        if (!fpsClock_.isValid()) fpsClock_.start();
        if (fpsClock_.elapsed() >= 500) {
            displayedFps_ = fpsFrames_ * 1000.0 / qMax<qint64>(1, fpsClock_.elapsed());
            fpsFrames_ = 0;
            fpsClock_.restart();
        }
        update();
    }

    QImage currentFrame() const { return frame_; }
    void setReturnHandler(std::function<void()> handler) { returnHandler_ = std::move(handler); }
    void setGameActive(bool active) { returnButton_->setVisible(active); }
    void setGameTitle(const QString &title) { gameTitle_ = title; update(); }
    void setHudVisible(bool visible) { hudVisible_ = visible; update(); }
    void toggleHud() { setHudVisible(!hudVisible_); }
    void setAspectRatio(qreal ratio) { if (ratio > 0.5 && ratio < 3.0) aspectRatio_ = ratio; update(); }
    void setScaleMode(int mode) { scaleMode_ = qBound(0, mode, 2); update(); }

protected:
    void resizeEvent(QResizeEvent *event) override { QWidget::resizeEvent(event); returnButton_->move(16, 16); }
    void paintEvent(QPaintEvent *) override {
        QPainter painter(this);
        painter.fillRect(rect(), QColor("#080a10"));
        if (frame_.isNull()) {
            painter.setPen(QColor("#aab3c5"));
            painter.drawText(rect(), Qt::AlignCenter,
                "RETROSTATION\n\nSelect a Libretro PS1 core, then open a game image.");
            return;
        }
        QSizeF logical(frame_.width(), frame_.height());
        if (scaleMode_ != 0) logical.setWidth(logical.height() * aspectRatio_);
        QSizeF scaled = logical;
        if (scaleMode_ == 0) {
            scaled = QSizeF(frame_.size());
        } else if (scaleMode_ == 1) {
            const qreal factor = qMin(width() / scaled.width(), height() / scaled.height());
            scaled *= factor;
        } else {
            scaled = QSizeF(size());
        }
        const QRectF target((width() - scaled.width()) / 2.0,
                            (height() - scaled.height()) / 2.0, scaled.width(), scaled.height());
        painter.setRenderHint(QPainter::SmoothPixmapTransform, false);
        painter.drawImage(target, frame_);
        if (hudVisible_ && !gameTitle_.isEmpty()) {
            const QRect hudRect(18, height() - 76, qMin(width() - 36, 390), 56);
            painter.setRenderHint(QPainter::Antialiasing, true);
            painter.setPen(QPen(QColor(150, 205, 255, 150), 1));
            painter.setBrush(QColor(5, 16, 34, 205));
            painter.drawRoundedRect(hudRect, 9, 9);
            painter.setPen(QColor("#f3f8ff"));
            QFont titleFont = painter.font();
            titleFont.setBold(true);
            titleFont.setPointSize(10);
            painter.setFont(titleFont);
            painter.drawText(hudRect.adjusted(12, 7, -10, -27), Qt::AlignLeft | Qt::AlignVCenter, gameTitle_);
            painter.setPen(QColor("#9fcfff"));
            painter.drawText(hudRect.adjusted(12, 29, -10, -5), Qt::AlignLeft | Qt::AlignVCenter,
                             QString("VIDEO  %1 × %2     FPS  %3").arg(frame_.width()).arg(frame_.height()).arg(displayedFps_, 0, 'f', 1));
        }
    }

private:
    QImage frame_;
    QPushButton *returnButton_ = nullptr;
    std::function<void()> returnHandler_;
    QElapsedTimer fpsClock_;
    int fpsFrames_ = 0;
    double displayedFps_ = 0.0;
    QString gameTitle_;
    bool hudVisible_ = true;
    qreal aspectRatio_ = 4.0 / 3.0;
    int scaleMode_ = 1;
};


class XmbHomeWidget final : public QWidget {
public:
    using ActionHandler = std::function<void(const QString &)>;
    explicit XmbHomeWidget(QWidget *parent = nullptr) : QWidget(parent) {
        setMinimumSize(900, 600);
        auto *root = new QVBoxLayout(this);
        root->setContentsMargins(54, 34, 54, 28);
        root->setSpacing(18);
        auto *heading = new QHBoxLayout;
        auto *brand = new QLabel("RetroStation", this);
        brand->setStyleSheet("color:white;font-size:30px;font-weight:300;letter-spacing:2px;background:transparent;");
        auto *edition = new QLabel("PLAYSTATION 1 + 2  •  XMB HOME", this);
        edition->setStyleSheet("color:#c9e6ff;font-size:11px;letter-spacing:2px;background:transparent;");
        heading->addWidget(brand); heading->addStretch(); heading->addWidget(edition, 0, Qt::AlignVCenter);
        root->addLayout(heading);
        auto *categoryRow = new QHBoxLayout;
        categoryRow->setSpacing(10);
        categories_ = {
            {"Пользователь", "♙", {"Открыть папку RetroStation", "Показать карту папок", "О программе"}, {"open-root", "settings", "about"}},
            {"Настройки", "⚙", {"Все настройки и пути", "Выбрать ядро PS1", "Выбрать папку BIOS", "Папка игр", "Карта памяти (.mc)", "Создать карту памяти", "Полноэкранный режим"}, {"settings", "core", "bios", "games-folder", "memory-card", "create-card", "fullscreen"}},
            {"Фото", "▧", {"Открыть скриншоты", "Сделать снимок экрана"}, {"screenshots", "screenshot"}},
            {"Музыка", "♫", {"Устройство вывода звука"}, {"audio-info"}},
            {"Видео", "▣", {"Полноэкранный режим", "Показать / скрыть HUD (F3)", "Вернуться в меню (не закрывая игру)"}, {"fullscreen", "hud", "home"}},
            {"Игра", "◈", {"Запустить образ PS1", "Библиотека игр", "Сохранённые игры", "Загрузить физический диск PS1 в RAM (E:)", "Вернуться в игру", "Настройка клавиатуры и геймпада", "Запустить игру PS2", "Запустить диск PS2 (E:)", "АвтоНастройка PS2", "АвтоНастройка PS1 (ядро + BIOS)", "Папка игр PS2", "Быстрое сохранение (F5)", "Быстрая загрузка (F8)", "Сохранить состояние в файл", "Загрузить состояние из файла", "Пауза / продолжить", "Скопировать игру в Saved Games"}, {"launch", "library-dialog", "saved", "physical", "resume", "input-settings", "launch-ps2", "launch-ps2-disc", "auto-setup", "ps1-auto-setup", "ps2-folder", "quick-save", "quick-load", "save-state", "load-state", "pause", "copy-game"}},
            {"Недавние", "◷", {"Открыть недавно запущенную игру", "Библиотека игр"}, {"recent-game", "library-dialog"}},
            {"Сеть", "◎", {"Открыть папку RetroStation", "Показать карту папок"}, {"open-root", "settings"}}
        };
        for (int i = 0; i < categories_.size(); ++i) {
            auto *button = new QPushButton(categories_[i].icon + "\n" + categories_[i].title, this);
            button->setMinimumHeight(70); button->setCheckable(true); button->setCursor(Qt::PointingHandCursor);
            button->setStyleSheet("QPushButton{color:#eaf6ff;background:rgba(8,35,76,115);border:1px solid rgba(190,225,255,55);border-radius:8px;padding:8px 14px;font-size:13px;}QPushButton:checked{background:rgba(115,185,245,100);border:1px solid rgba(225,245,255,210);color:white;font-weight:bold;}QPushButton:hover{background:rgba(115,185,245,75);}");
            categoryButtons_.append(button); categoryRow->addWidget(button, 1);
            connect(button, &QPushButton::clicked, this, [this, i] { selectCategory(i); });
        }
        root->addLayout(categoryRow);
        auto *separator = new QFrame(this);
        separator->setFrameShape(QFrame::HLine);
        separator->setStyleSheet("color:rgba(210,235,255,70);background:rgba(210,235,255,70);max-height:1px;");
        root->addWidget(separator);
        auto *content = new QHBoxLayout; content->setSpacing(34);
        list_ = new QListWidget(this); list_->setMinimumWidth(430); list_->setMaximumWidth(620);
        list_->setStyleSheet("QListWidget{background:rgba(4,22,52,100);border:0;color:#f2f8ff;font-size:19px;outline:0;padding:12px;}QListWidget::item{padding:13px 18px;border-bottom:1px solid rgba(200,230,255,28);}QListWidget::item:selected{background:rgba(145,205,255,90);border-left:4px solid #eaf7ff;color:white;}QListWidget::item:hover{background:rgba(145,205,255,45);}");
        content->addWidget(list_, 3);
        auto *side = new QVBoxLayout; side->addStretch();
        auto *hintTitle = new QLabel("XROSS MEDIA BAR", this);
        hintTitle->setStyleSheet("color:#eaf6ff;font-size:21px;letter-spacing:3px;background:transparent;");
        side->addWidget(hintTitle);
        description_ = new QLabel("Выберите раздел сверху, затем пункт меню.\n\nEnter / двойное нажатие — открыть.\nF11 — полноэкранный режим.", this);
        description_->setWordWrap(true);
        description_->setStyleSheet("color:#d3e8ff;font-size:14px;background:transparent;");
        side->addWidget(description_); side->addStretch(); content->addLayout(side, 2);
        root->addLayout(content, 1);
        auto *footer = new QLabel("RETROSTATION  •  PS1 EMULATION FRONTEND          ↑ ↓ ВЫБОР     ENTER ОТКРЫТЬ     F11 FULLSCREEN", this);
        footer->setStyleSheet("color:rgba(225,241,255,190);font-size:10px;letter-spacing:1px;background:transparent;");
        root->addWidget(footer);
        connect(list_, &QListWidget::itemActivated, this, [this](QListWidgetItem *item) { activate(item); });
        selectCategory(5);
    }
    void setActionHandler(ActionHandler handler) { handler_ = std::move(handler); }
protected:
    void paintEvent(QPaintEvent *) override {
        QPainter painter(this);
        QLinearGradient gradient(0, 0, width(), height());
        gradient.setColorAt(0.0, QColor("#173e70")); gradient.setColorAt(0.48, QColor("#0d2b57")); gradient.setColorAt(1.0, QColor("#07172f"));
        painter.fillRect(rect(), gradient); painter.setRenderHint(QPainter::Antialiasing, true);
        for (int layer = 0; layer < 3; ++layer) {
            QPainterPath wave; const qreal base = height() * (0.70 + layer * 0.055); wave.moveTo(0, base);
            for (int x = 0; x <= width(); x += 12) {
                const qreal y = base + std::sin((x * 0.006) + layer * 0.8) * (34 + layer * 9) + std::sin((x * 0.0025) + layer) * 20;
                wave.lineTo(x, y);
            }
            wave.lineTo(width(), height()); wave.lineTo(0, height()); wave.closeSubpath();
            painter.fillPath(wave, QColor(150, 210, 255, 18 - layer * 4));
        }
        painter.setPen(QPen(QColor(210, 235, 255, 24), 1));
        for (int i = 0; i < 32; ++i) painter.drawPoint((i * 137) % qMax(1, width()), (i * 83) % qMax(1, height()));
    }
private:
    struct Category { QString title; QString icon; QStringList labels; QStringList actions; };
    QList<Category> categories_; QList<QPushButton *> categoryButtons_; QListWidget *list_ = nullptr; QLabel *description_ = nullptr; ActionHandler handler_;
    void selectCategory(int index) {
        if (index < 0 || index >= categories_.size()) return;
        for (int i = 0; i < categoryButtons_.size(); ++i) categoryButtons_[i]->setChecked(i == index);
        list_->clear(); const auto &category = categories_[index];
        for (int i = 0; i < category.labels.size(); ++i) {
            auto *item = new QListWidgetItem("›   " + category.labels[i], list_);
            item->setData(Qt::UserRole, category.actions.value(i));
        }
        if (list_->count()) list_->setCurrentRow(0);
        description_->setText(category.title.toUpper() + "\n\nВыберите пункт. Меню и папки RetroStation находятся в домашней папке пользователя.");
    }
    void activate(QListWidgetItem *item) { if (item && handler_) handler_(item->data(Qt::UserRole).toString()); }
};

class RetroStationWindow final : public QMainWindow {
public:
    RetroStationWindow() {
        g_window = this;
        setWindowTitle("RetroStation");
        resize(1120, 760);
        setStyleSheet("QMainWindow{background:#07172f;color:#eaf6ff;}QMenuBar,QMenu,QToolBar{background:#12345e;color:#eaf6ff;}QPushButton{color:#fff;padding:8px;border:0;border-radius:5px;}QLabel{color:#eaf6ff;}");
        stack_ = new QStackedWidget(this);
        home_ = new XmbHomeWidget(stack_);
        home_->setActionHandler([this](const QString &action) { handleHomeAction(action); });
        surface_ = new VideoSurface(stack_);
        surface_->installEventFilter(this);
        surface_->setReturnHandler([this] { showHomeWithoutStopping(); });
        stack_->addWidget(home_); stack_->addWidget(surface_); setCentralWidget(stack_);
        buildMenus(); menuBar()->hide();
        resizePromptTimer_.setSingleShot(true);
        resizePromptTimer_.setInterval(650);
        connect(&resizePromptTimer_, &QTimer::timeout, this, [this] {
            if (!gameLoaded_ || !stack_ || stack_->currentWidget() != surface_) return;
            QMessageBox prompt(QMessageBox::Question,
                "Режим изображения после изменения размера",
                "Окно изменило размер. Как теперь показывать игру?\n"
                "Выбор сохранится в настройках RetroStation.",
                QMessageBox::NoButton, this);
            auto *fitButton = prompt.addButton("Сохранить пропорции", QMessageBox::AcceptRole);
            auto *stretchButton = prompt.addButton("Растянуть на всё окно", QMessageBox::ActionRole);
            auto *nativeButton = prompt.addButton("Реальный размер 1:1", QMessageBox::ActionRole);
            prompt.addButton("Не менять", QMessageBox::RejectRole);
            prompt.setDefaultButton(fitButton);
            prompt.exec();
            if (prompt.clickedButton() == fitButton) videoScaleMode_ = 1;
            else if (prompt.clickedButton() == stretchButton) videoScaleMode_ = 2;
            else if (prompt.clickedButton() == nativeButton) videoScaleMode_ = 0;
            else return;
            surface_->setScaleMode(videoScaleMode_);
            saveSettings();
        });
        buildLibraryDock(); buildSavedGamesDock();
        findChild<QDockWidget *>("GameLibraryDock")->hide();
        findChild<QDockWidget *>("SavedGamesDock")->hide();
        auto *fullscreenShortcut = new QAction(this);
        fullscreenShortcut->setShortcut(QKeySequence(Qt::Key_F11));
        fullscreenShortcut->setShortcutContext(Qt::ApplicationShortcut);
        addAction(fullscreenShortcut);
        connect(fullscreenShortcut, &QAction::triggered, this, [this] { toggleFullscreen(); });
        auto *hudShortcut = new QAction(this);
        hudShortcut->setShortcut(QKeySequence(Qt::Key_F3));
        hudShortcut->setShortcutContext(Qt::ApplicationShortcut);
        addAction(hudShortcut);
        connect(hudShortcut, &QAction::triggered, this, [this] { surface_->toggleHud(); });
        auto *quickSaveShortcut = new QAction(this);
        quickSaveShortcut->setShortcut(QKeySequence(Qt::Key_F5));
        quickSaveShortcut->setShortcutContext(Qt::ApplicationShortcut);
        addAction(quickSaveShortcut);
        connect(quickSaveShortcut, &QAction::triggered, this, [this] { quickSaveState(); });
        auto *quickLoadShortcut = new QAction(this);
        quickLoadShortcut->setShortcut(QKeySequence(Qt::Key_F8));
        quickLoadShortcut->setShortcutContext(Qt::ApplicationShortcut);
        addAction(quickLoadShortcut);
        connect(quickLoadShortcut, &QAction::triggered, this, [this] { quickLoadState(); });
        statusBar()->showMessage("No core loaded");
        connect(&frameTimer_, &QTimer::timeout, this, [this] {
            if(!gameLoaded_||!coreRun_||paused_||!frameClock_.isValid()) return;
            const qint64 now=frameClock_.nsecsElapsed();
            if(now<nextFrameNs_) return;
            coreRun_();
            nextFrameNs_+=framePeriodNs_;
            if(now-nextFrameNs_>framePeriodNs_*3) nextFrameNs_=now+framePeriodNs_;
        });
        loadSettings(); scanLibrary(); scanSavedGames();
        QTimer::singleShot(0, this, [this] {
            QSettings settings(configFilePath(), QSettings::IniFormat);
            if (!settings.value("folderGuideShown", false).toBool()) {
                settings.setValue("folderGuideShown", true);
                showSettingsDialog();
            }
        });
    }

    bool startFullscreen() const { return startFullscreen_; }
    bool smokeTestReady() const { return stack_ && home_ && surface_ && centralWidget() == stack_; }

    ~RetroStationWindow() override {
#ifdef Q_OS_WIN
        if(directJoystick_) { directJoystick_->Unacquire(); directJoystick_->Release(); }
        if(directInput_) directInput_->Release();
#endif
#ifdef Q_OS_LINUX
        if (joystickFd_ >= 0) ::close(joystickFd_);
#endif
        stopGame();
        unloadCore();
        g_window = nullptr;
    }

    void presentFrame(const void *data, unsigned width, unsigned height, size_t pitch) {
        if (!data || width == 0 || height == 0 || width > 8192 || height > 8192)
            return;
        QImage frame;
        if (g_pixelFormat == RETRO_PIXEL_FORMAT_XRGB8888) {
            frame = QImage(static_cast<const uchar *>(data), int(width), int(height),
                           qsizetype(pitch), QImage::Format_RGB32).copy();
        } else if (g_pixelFormat == RETRO_PIXEL_FORMAT_RGB565) {
            frame = QImage(static_cast<const uchar *>(data), int(width), int(height),
                           qsizetype(pitch), QImage::Format_RGB16).copy();
        } else {
            return;
        }
        surface_->present(frame);
    }

    void pushAudio(const int16_t *samples, size_t frames) {
        if (!audioDevice_ || !samples || frames == 0) return;
        const qint64 bytes = qint64(frames * 2 * sizeof(int16_t));
        audioDevice_->write(reinterpret_cast<const char *>(samples), bytes);
    }

#ifdef Q_OS_WIN
    static BOOL CALLBACK enumJoystick(const DIDEVICEINSTANCE *instance, VOID *context) {
        auto *self=static_cast<RetroStationWindow *>(context);
        if(FAILED(self->directInput_->CreateDevice(instance->guidInstance,&self->directJoystick_,nullptr)))
            return DIENUM_CONTINUE;
        if(FAILED(self->directJoystick_->SetDataFormat(&c_dfDIJoystick2)) ||
           FAILED(self->directJoystick_->SetCooperativeLevel(reinterpret_cast<HWND>(self->surface_->winId()),
                                                              DISCL_BACKGROUND|DISCL_NONEXCLUSIVE))) {
            self->directJoystick_->Release(); self->directJoystick_=nullptr;
            return DIENUM_CONTINUE;
        }
        self->directJoystick_->Acquire();
        return DIENUM_STOP;
    }

#endif

    static int16_t applyAnalogDeadzone(int value, int deadzone = 5000) {
        const int magnitude = qAbs(value);
        if (magnitude <= deadzone) return 0;
        const double normalized = double(magnitude - deadzone) * 32767.0 / double(32767 - deadzone);
        return int16_t(qBound(-32767, (value < 0 ? -1 : 1) * int(normalized), 32767));
    }

    void pollGamepad() {
#ifdef Q_OS_WIN
        gamepadButtons_.clear();
        analogLeftX_=analogLeftY_=analogRightX_=analogRightY_=0;
        XINPUT_STATE state{};
        if (XInputGetState(0,&state)!=ERROR_SUCCESS) {
            if(!directInput_) {
                if(SUCCEEDED(DirectInput8Create(GetModuleHandle(nullptr),DIRECTINPUT_VERSION,
                   IID_IDirectInput8,reinterpret_cast<void **>(&directInput_),nullptr)))
                    directInput_->EnumDevices(DI8DEVCLASS_GAMECTRL,enumJoystick,this,DIEDFL_ATTACHEDONLY);
            }
            if(directJoystick_) {
                HRESULT hr=directJoystick_->Poll();
                if(FAILED(hr)) { directJoystick_->Acquire(); directJoystick_->Poll(); }
                DIJOYSTATE2 js{};
                if(SUCCEEDED(directJoystick_->GetDeviceState(sizeof(js),&js))) {
                    analogLeftX_=applyAnalogDeadzone(qBound(-32767,int(js.lX)-32767,32767));
                    analogLeftY_=applyAnalogDeadzone(qBound(-32767,int(js.lY)-32767,32767));
                    analogRightX_=applyAnalogDeadzone(qBound(-32767,int(js.lRx)-32767,32767));
                    analogRightY_=applyAnalogDeadzone(qBound(-32767,int(js.lRy)-32767,32767));
                    const BYTE map[]={RETRO_DEVICE_ID_JOYPAD_B,RETRO_DEVICE_ID_JOYPAD_A,
                        RETRO_DEVICE_ID_JOYPAD_Y,RETRO_DEVICE_ID_JOYPAD_X,RETRO_DEVICE_ID_JOYPAD_L,
                        RETRO_DEVICE_ID_JOYPAD_R,RETRO_DEVICE_ID_JOYPAD_SELECT,RETRO_DEVICE_ID_JOYPAD_START,
                        RETRO_DEVICE_ID_JOYPAD_L3,RETRO_DEVICE_ID_JOYPAD_R3};
                    for(unsigned i=0;i<sizeof(map);++i) if(js.rgbButtons[i]&0x80) gamepadButtons_.insert(map[i]);
                    if(js.lX<22000) gamepadButtons_.insert(RETRO_DEVICE_ID_JOYPAD_LEFT);
                    if(js.lX>42000) gamepadButtons_.insert(RETRO_DEVICE_ID_JOYPAD_RIGHT);
                    if(js.lY<22000) gamepadButtons_.insert(RETRO_DEVICE_ID_JOYPAD_UP);
                    if(js.lY>42000) gamepadButtons_.insert(RETRO_DEVICE_ID_JOYPAD_DOWN);
                    if(js.lZ<22000) gamepadButtons_.insert(RETRO_DEVICE_ID_JOYPAD_L2);
                    if(js.lZ>42000) gamepadButtons_.insert(RETRO_DEVICE_ID_JOYPAD_R2);
                    if(js.rgdwPOV[0]!=0xffffffff) {
                        const DWORD pov=js.rgdwPOV[0];
                        if(pov>=31500||pov<=4500) gamepadButtons_.insert(RETRO_DEVICE_ID_JOYPAD_UP);
                        if(pov>=4500&&pov<=13500) gamepadButtons_.insert(RETRO_DEVICE_ID_JOYPAD_RIGHT);
                        if(pov>=13500&&pov<=22500) gamepadButtons_.insert(RETRO_DEVICE_ID_JOYPAD_DOWN);
                        if(pov>=22500&&pov<=31500) gamepadButtons_.insert(RETRO_DEVICE_ID_JOYPAD_LEFT);
                    }
                }
            }
            return;
        }
        analogLeftX_=applyAnalogDeadzone(state.Gamepad.sThumbLX, XINPUT_GAMEPAD_LEFT_THUMB_DEADZONE);
        analogLeftY_=applyAnalogDeadzone(-int(state.Gamepad.sThumbLY), XINPUT_GAMEPAD_LEFT_THUMB_DEADZONE);
        analogRightX_=applyAnalogDeadzone(state.Gamepad.sThumbRX, XINPUT_GAMEPAD_RIGHT_THUMB_DEADZONE);
        analogRightY_=applyAnalogDeadzone(-int(state.Gamepad.sThumbRY), XINPUT_GAMEPAD_RIGHT_THUMB_DEADZONE);
        const WORD b=state.Gamepad.wButtons;
        const std::pair<WORD,unsigned> map[]={{XINPUT_GAMEPAD_DPAD_UP,RETRO_DEVICE_ID_JOYPAD_UP},{XINPUT_GAMEPAD_DPAD_DOWN,RETRO_DEVICE_ID_JOYPAD_DOWN},{XINPUT_GAMEPAD_DPAD_LEFT,RETRO_DEVICE_ID_JOYPAD_LEFT},{XINPUT_GAMEPAD_DPAD_RIGHT,RETRO_DEVICE_ID_JOYPAD_RIGHT},{XINPUT_GAMEPAD_A,RETRO_DEVICE_ID_JOYPAD_B},{XINPUT_GAMEPAD_B,RETRO_DEVICE_ID_JOYPAD_A},{XINPUT_GAMEPAD_X,RETRO_DEVICE_ID_JOYPAD_Y},{XINPUT_GAMEPAD_Y,RETRO_DEVICE_ID_JOYPAD_X},{XINPUT_GAMEPAD_START,RETRO_DEVICE_ID_JOYPAD_START},{XINPUT_GAMEPAD_BACK,RETRO_DEVICE_ID_JOYPAD_SELECT},{XINPUT_GAMEPAD_LEFT_SHOULDER,RETRO_DEVICE_ID_JOYPAD_L},{XINPUT_GAMEPAD_RIGHT_SHOULDER,RETRO_DEVICE_ID_JOYPAD_R},{XINPUT_GAMEPAD_LEFT_THUMB,RETRO_DEVICE_ID_JOYPAD_L3},{XINPUT_GAMEPAD_RIGHT_THUMB,RETRO_DEVICE_ID_JOYPAD_R3}};
        for(const auto &m:map) if(b&m.first) gamepadButtons_.insert(m.second);
        if(state.Gamepad.bLeftTrigger>80) gamepadButtons_.insert(RETRO_DEVICE_ID_JOYPAD_L2);
        if(state.Gamepad.bRightTrigger>80) gamepadButtons_.insert(RETRO_DEVICE_ID_JOYPAD_R2);
        if(state.Gamepad.sThumbLX<-10000) gamepadButtons_.insert(RETRO_DEVICE_ID_JOYPAD_LEFT);
        if(state.Gamepad.sThumbLX>10000) gamepadButtons_.insert(RETRO_DEVICE_ID_JOYPAD_RIGHT);
        if(state.Gamepad.sThumbLY<-10000) gamepadButtons_.insert(RETRO_DEVICE_ID_JOYPAD_DOWN);
        if(state.Gamepad.sThumbLY>10000) gamepadButtons_.insert(RETRO_DEVICE_ID_JOYPAD_UP);
#elif defined(Q_OS_LINUX)
        if(joystickFd_<0) { joystickFd_=::open("/dev/input/js0",O_RDONLY|O_NONBLOCK); if(joystickFd_<0) return; }
        js_event e{};
        ssize_t bytes = 0;
        while((bytes=::read(joystickFd_,&e,sizeof(e)))==ssize_t(sizeof(e))) {
            const unsigned type=e.type & ~JS_EVENT_INIT;
            if(type==JS_EVENT_BUTTON) {
                const unsigned map[]={RETRO_DEVICE_ID_JOYPAD_B,RETRO_DEVICE_ID_JOYPAD_A,RETRO_DEVICE_ID_JOYPAD_Y,RETRO_DEVICE_ID_JOYPAD_X,RETRO_DEVICE_ID_JOYPAD_L,RETRO_DEVICE_ID_JOYPAD_R,RETRO_DEVICE_ID_JOYPAD_SELECT,RETRO_DEVICE_ID_JOYPAD_START,RETRO_DEVICE_ID_JOYPAD_L3,RETRO_DEVICE_ID_JOYPAD_R3};
                if(e.number<sizeof(map)/sizeof(map[0])) { if(e.value) gamepadButtons_.insert(map[e.number]); else gamepadButtons_.remove(map[e.number]); }
            } else if(type==JS_EVENT_AXIS) {
                if(e.number==0) analogLeftX_=applyAnalogDeadzone(e.value);
                else if(e.number==1) analogLeftY_=applyAnalogDeadzone(e.value);
                else if(e.number==2) analogRightX_=applyAnalogDeadzone(e.value);
                else if(e.number==3) analogRightY_=applyAnalogDeadzone(e.value);
                else if(e.number==4) { if(e.value>16000) gamepadButtons_.insert(RETRO_DEVICE_ID_JOYPAD_L2); else gamepadButtons_.remove(RETRO_DEVICE_ID_JOYPAD_L2); }
                else if(e.number==5) { if(e.value>16000) gamepadButtons_.insert(RETRO_DEVICE_ID_JOYPAD_R2); else gamepadButtons_.remove(RETRO_DEVICE_ID_JOYPAD_R2); }
                const unsigned negative=(e.number==0)?RETRO_DEVICE_ID_JOYPAD_LEFT:(e.number==1?RETRO_DEVICE_ID_JOYPAD_UP:RETRO_DEVICE_ID_JOYPAD_LEFT);
                const unsigned positive=(e.number==0)?RETRO_DEVICE_ID_JOYPAD_RIGHT:(e.number==1?RETRO_DEVICE_ID_JOYPAD_DOWN:RETRO_DEVICE_ID_JOYPAD_RIGHT);
                if(e.number<2) { if(e.value < -16000) gamepadButtons_.insert(negative); else gamepadButtons_.remove(negative); if(e.value>16000) gamepadButtons_.insert(positive); else gamepadButtons_.remove(positive); }
                if(e.number==6) {
                    if(e.value < -16000) gamepadButtons_.insert(RETRO_DEVICE_ID_JOYPAD_LEFT); else gamepadButtons_.remove(RETRO_DEVICE_ID_JOYPAD_LEFT);
                    if(e.value > 16000) gamepadButtons_.insert(RETRO_DEVICE_ID_JOYPAD_RIGHT); else gamepadButtons_.remove(RETRO_DEVICE_ID_JOYPAD_RIGHT);
                }
                if(e.number==7) {
                    if(e.value < -16000) gamepadButtons_.insert(RETRO_DEVICE_ID_JOYPAD_UP); else gamepadButtons_.remove(RETRO_DEVICE_ID_JOYPAD_UP);
                    if(e.value > 16000) gamepadButtons_.insert(RETRO_DEVICE_ID_JOYPAD_DOWN); else gamepadButtons_.remove(RETRO_DEVICE_ID_JOYPAD_DOWN);
                }
            }
        }
        if(bytes==0 || (bytes<0 && errno!=EAGAIN && errno!=EWOULDBLOCK && errno!=EINTR)) {
            ::close(joystickFd_);
            joystickFd_=-1;
            gamepadButtons_.clear();
            analogLeftX_=analogLeftY_=analogRightX_=analogRightY_=0;
        }
#endif
    }

    int16_t readInput(unsigned device, unsigned index, unsigned id) const {
        if(device==RETRO_DEVICE_ANALOG) {
            if(index==RETRO_DEVICE_INDEX_ANALOG_LEFT) {
                if(id==RETRO_DEVICE_ID_ANALOG_X) return analogLeftX_;
                if(id==RETRO_DEVICE_ID_ANALOG_Y) return analogLeftY_;
            } else if(index==RETRO_DEVICE_INDEX_ANALOG_RIGHT) {
                if(id==RETRO_DEVICE_ID_ANALOG_X) return analogRightX_;
                if(id==RETRO_DEVICE_ID_ANALOG_Y) return analogRightY_;
            }
            return 0;
        }
        if (device != RETRO_DEVICE_JOYPAD) return 0;
        int key = 0;
        key = keyboardMap_.value(id, defaultKeyboardKey(id));
        const unsigned physicalButton = gamepadMap_.value(id, id);
        return (key && g_keys.contains(key)) || gamepadButtons_.contains(physicalButton) ? 1 : 0;
    }

    bool environment(unsigned command, void *data) {
        switch (command) {
        case RETRO_ENVIRONMENT_GET_VFS_INTERFACE: {
            if (!data) return false;
            auto *info = static_cast<retro_vfs_interface_info *>(data);
            if (info->required_interface_version > 3) return false;
            rsInitVfs();
            info->iface = &g_retroVfs;
            return true;
        }
        case RETRO_ENVIRONMENT_GET_SYSTEM_DIRECTORY:
            if (!data) return false;
            *static_cast<const char **>(data) = g_systemPath.constData();
            return true;
        case RETRO_ENVIRONMENT_GET_SAVE_DIRECTORY:
            if (!data) return false;
            *static_cast<const char **>(data) = g_savePath.constData();
            return true;
        case RETRO_ENVIRONMENT_SET_PIXEL_FORMAT:
            if (!data) return false;
            g_pixelFormat = *static_cast<retro_pixel_format *>(data);
            return g_pixelFormat == RETRO_PIXEL_FORMAT_XRGB8888 ||
                   g_pixelFormat == RETRO_PIXEL_FORMAT_RGB565;
        case RETRO_ENVIRONMENT_GET_CAN_DUPE:
            if (data) *static_cast<bool *>(data) = true;
            return data != nullptr;
        case RETRO_ENVIRONMENT_SET_SUPPORT_NO_GAME:
            return true;
        case RETRO_ENVIRONMENT_SET_DISK_CONTROL_INTERFACE: {
            if(!data) return false;
            diskControl_=*static_cast<const retro_disk_control_callback *>(data);
            diskControlAvailable_=diskControl_.set_eject_state&&diskControl_.get_eject_state&&
                diskControl_.get_image_index&&diskControl_.set_image_index&&diskControl_.get_num_images;
            return diskControlAvailable_;
        }
        case RETRO_ENVIRONMENT_SET_DISK_CONTROL_EXT_INTERFACE: {
            if(!data) return false;
            const auto *ext=static_cast<const retro_disk_control_ext_callback *>(data);
            diskControl_.set_eject_state=ext->set_eject_state;
            diskControl_.get_eject_state=ext->get_eject_state;
            diskControl_.get_image_index=ext->get_image_index;
            diskControl_.set_image_index=ext->set_image_index;
            diskControl_.get_num_images=ext->get_num_images;
            diskControl_.replace_image_index=ext->replace_image_index;
            diskControl_.add_image_index=ext->add_image_index;
            diskControlAvailable_=diskControl_.set_eject_state&&diskControl_.get_eject_state&&
                diskControl_.get_image_index&&diskControl_.set_image_index&&diskControl_.get_num_images;
            return diskControlAvailable_;
        }
        case RETRO_ENVIRONMENT_SET_VARIABLES: {
            if(!data) return false;
            const auto *vars=static_cast<const retro_variable *>(data);
            for(;vars->key&&vars->value;++vars) {
                const QString key=QString::fromUtf8(vars->key);
                const QString spec=QString::fromUtf8(vars->value);
                const int sep=spec.indexOf(';');
                const QString options=sep>=0?spec.mid(sep+1).trimmed():spec;
                const QString first=options.section('|',0,0).trimmed();
                g_coreVariables.insert(key,first.toUtf8());
            }
            return true;
        }
        case RETRO_ENVIRONMENT_GET_VARIABLE: {
            if(!data) return false;
            auto *variable=static_cast<retro_variable *>(data);
            if(!variable->key) return false;
            const auto it=g_coreVariables.constFind(QString::fromUtf8(variable->key));
            variable->value=it==g_coreVariables.cend()?nullptr:it.value().constData();
            return variable->value!=nullptr;
        }
        case RETRO_ENVIRONMENT_GET_VARIABLE_UPDATE:
            if(!data) return false;
            *static_cast<bool *>(data)=false;
            return true;
        case RETRO_ENVIRONMENT_GET_CORE_OPTIONS_VERSION:
            if(!data) return false;
            *static_cast<unsigned *>(data)=0;
            return true;
        default:
            return false;
        }
    }

private:
    using SetEnvironment = decltype(&retro_set_environment);
    using SetVideo = decltype(&retro_set_video_refresh);
    using SetAudio = decltype(&retro_set_audio_sample);
    using SetAudioBatch = decltype(&retro_set_audio_sample_batch);
    using SetInputPoll = decltype(&retro_set_input_poll);
    using SetInputState = decltype(&retro_set_input_state);

    VideoSurface *surface_ = nullptr;
    XmbHomeWidget *home_ = nullptr;
    QStackedWidget *stack_ = nullptr;
    QLibrary core_;
    QTimer frameTimer_;
    QTimer resizePromptTimer_;
    QElapsedTimer frameClock_;
    qint64 framePeriodNs_ = 16666667;
    qint64 nextFrameNs_ = 0;
    QAudioSink *audioSink_ = nullptr;
    QIODevice *audioDevice_ = nullptr;
    bool coreInitialized_ = false;
    bool gameLoaded_ = false;
    bool paused_ = false;
    QString corePath_;
    QString gamePath_;
    QString cardPath_;
    QString saveRamPath_;
    std::unique_ptr<QTemporaryDir> discRamWorkspace_;
    QHash<QString,QByteArray> discRamCache_;
    bool discRamUsesPhysicalRamDisk_ = false;
    bool preserveDiscRamWorkspaceOnStop_ = false;
    qint64 discRamBytes_ = 0;
    QString libraryRoot_;
    QListWidget *libraryList_ = nullptr;
    QListWidget *savedList_ = nullptr;
    QString savedGamesRoot_;
    bool startFullscreen_ = false;
    QProcess *discDumpProcess_ = nullptr;
    QProcess *setupProcess_ = nullptr;
    QProcess *ps1SetupProcess_ = nullptr;
    QSet<unsigned> gamepadButtons_;
    QHash<unsigned, int> keyboardMap_;
    QHash<unsigned, unsigned> gamepadMap_;
    int videoScaleMode_ = 1;
    int16_t analogLeftX_=0, analogLeftY_=0, analogRightX_=0, analogRightY_=0;
#ifdef Q_OS_WIN
    LPDIRECTINPUT8 directInput_ = nullptr;
    LPDIRECTINPUTDEVICE8 directJoystick_ = nullptr;
#endif
#ifdef Q_OS_LINUX
    int joystickFd_ = -1;
#endif
    retro_system_av_info avInfo_{};
    retro_disk_control_callback diskControl_{};
    bool diskControlAvailable_ = false;

    decltype(&retro_api_version) coreApiVersion_ = nullptr;
    decltype(&retro_get_system_info) coreGetSystemInfo_ = nullptr;
    decltype(&retro_init) coreInit_ = nullptr;
    decltype(&retro_deinit) coreDeinit_ = nullptr;
    decltype(&retro_load_game) coreLoadGame_ = nullptr;
    decltype(&retro_unload_game) coreUnloadGame_ = nullptr;
    decltype(&retro_run) coreRun_ = nullptr;
    decltype(&retro_get_system_av_info) coreGetAvInfo_ = nullptr;
    decltype(&retro_set_controller_port_device) coreSetController_ = nullptr;
    decltype(&retro_reset) coreReset_ = nullptr;
    decltype(&retro_serialize_size) coreSerializeSize_ = nullptr;
    decltype(&retro_serialize) coreSerialize_ = nullptr;
    decltype(&retro_unserialize) coreUnserialize_ = nullptr;

    void buildMenus() {
        auto *file = menuBar()->addMenu("&File");
        file->addAction("Select PS1 core…", this, [this] { selectCore(); });
        file->addAction("Open game image…", this, [this] { selectGame(); });
        file->addAction("Select memory card (.mc)…", this, [this] { selectCard(); });
        file->addAction("Create memory card…", this, [this] { createCard(); });
        file->addAction("Import game into library…", this, [this] { importGame(); });
        file->addAction("Add games folder…", this, [this] { addGamesFolder(); });
        file->addAction("Open physical disc…", this, [this] { openPhysicalDisc(); });
        file->addSeparator();
        file->addAction("Вернуться в игру", this, [this] { resumeGame(); });
        file->addAction("Вернуться в меню (игру не закрывать)", this, [this] { showHomeWithoutStopping(); });
        file->addAction("Настройка клавиатуры и геймпада…", this, [this] { showInputSettings(); });
        file->addAction("Eject game", this, [this] { stopGame(); });
        file->addSeparator();
        file->addAction("Quit", this, &QWidget::close);

        auto *library = menuBar()->addMenu("&Library");
        library->addAction("Open game browser…", this, [this] { openLibraryDialog(); });
        library->addAction("Open recent game…", this, [this] { openRecentGame(); });
        library->addAction("Rescan library", this, [this] { scanLibrary(); });
        library->addAction("Open library folder", this, [this] { QDesktopServices::openUrl(QUrl::fromLocalFile(libraryRoot_)); });
        library->addAction("Show save files", this, [this] { QDesktopServices::openUrl(QUrl::fromLocalFile(QString::fromUtf8(g_savePath))); });
        auto *states=menuBar()->addMenu("&Save States");
        states->addAction("Quick save (F5)",this,[this]{quickSaveState();});
        states->addAction("Quick load (F8)",this,[this]{quickLoadState();});
        states->addSeparator();
        states->addAction("Save state as…",this,[this]{saveState();});
        states->addAction("Load state from file…",this,[this]{loadState();});
        auto *disc = menuBar()->addMenu("&Disc");
        disc->addAction("Eject / insert disc",this,[this]{toggleDiscTray();});
        disc->addAction("Previous disc",this,[this]{changeDisc(-1);});
        disc->addAction("Next disc",this,[this]{changeDisc(1);});
        auto *ps2 = menuBar()->addMenu("&PlayStation 2");
        ps2->addAction("Запустить образ PS2…", this, [this] { selectPs2Game(); });
        ps2->addAction("Запустить диск PS2 (E:)…", this, [this] { launchPs2Disc(); });
        ps2->addAction("АвтоНастройка — скачать и настроить PCSX2", this, [this] { autoSetupPs2(); });
        ps2->addAction("Открыть папку PS2", this, [this] { openFolder(folderPath("PS2/Games")); });
        ps2->addAction("Открыть папку BIOS PS2", this, [this] { openFolder(ps2BiosPath()); });
        auto *saved = menuBar()->addMenu("&Saved Games");
        saved->addAction("Save current game to computer…", this, [this] { saveCurrentGameToComputer(); });
        saved->addAction("Refresh saved games", this, [this] { scanSavedGames(); });
        saved->addAction("Open saved games folder", this, [this] { QDesktopServices::openUrl(QUrl::fromLocalFile(savedGamesRoot_)); });
        auto *system = menuBar()->addMenu("&System");
        system->addAction("Настройка клавиатуры и геймпада…", this, [this] { showInputSettings(); });
        system->addAction("Select BIOS folder…", this, [this] { selectBios(); });
        system->addAction("Pause / Resume", this, [this] { togglePause(); });
        system->addAction("Screenshot…", this, [this] { takeScreenshot(); });
        system->addAction("Toggle performance HUD (F3)", this, [this] { surface_->toggleHud(); });
        system->addAction("Reset game", this, [this] {
            if (gameLoaded_ && coreReset_) coreReset_();
        });
    }

    QString appData() const {
        const QString path = QDir::home().filePath("RetroStation");
        const QStringList folders = {"Cores", "BIOS", "Games", "Saved Games", "Memory Cards", "Saves", "States", "Screenshots", "Config"};
        QDir().mkpath(path);
        for (const QString &folder : folders) QDir().mkpath(QDir(path).filePath(folder));
        return path;
    }
    QString folderPath(const QString &name) const { return QDir(appData()).filePath(name); }
    QString configFilePath() const { return QDir(folderPath("Config")).filePath("settings.ini"); }
    void openFolder(const QString &path) { QDir().mkpath(path); QDesktopServices::openUrl(QUrl::fromLocalFile(path)); }

    void showSettingsDialog() {
        QDialog dialog(this); dialog.setWindowTitle("RetroStation — настройки и расположение файлов"); dialog.setMinimumWidth(760);
        auto *layout = new QVBoxLayout(&dialog);
        auto *intro = new QLabel("Все данные программы хранятся в одной папке пользователя.\nНа Windows: %USERPROFILE%\\RetroStation. На Linux: ~/RetroStation.\nAppData не используется.", &dialog);
        intro->setWordWrap(true); layout->addWidget(intro);
        auto *grid = new QGridLayout; grid->setColumnStretch(1, 1);
        const QStringList names = {"Корневая папка", "Ядра PS1", "BIOS", "Игры", "Saved Games", "Карты памяти", "Сохранения игр", "Состояния", "Скриншоты", "Настройки"};
        const QStringList paths = {appData(), folderPath("Cores"), folderPath("BIOS"), libraryRoot_, savedGamesRoot_, folderPath("Memory Cards"), folderPath("Saves"), folderPath("States"), folderPath("Screenshots"), folderPath("Config")};
        for (int i = 0; i < names.size(); ++i) {
            grid->addWidget(new QLabel(names[i] + ":", &dialog), i, 0);
            auto *path = new QLineEdit(paths[i], &dialog); path->setReadOnly(true); grid->addWidget(path, i, 1);
            auto *open = new QPushButton("Открыть", &dialog); const QString directory = paths[i];
            connect(open, &QPushButton::clicked, &dialog, [this, directory] { openFolder(directory); }); grid->addWidget(open, i, 2);
        }
        layout->addLayout(grid);
        auto *actions = new QHBoxLayout;
        auto *core = new QPushButton("Выбрать ядро PS1…", &dialog);
        auto *bios = new QPushButton("Выбрать BIOS…", &dialog);
        auto *games = new QPushButton("Изменить папку игр…", &dialog);
        auto *card = new QPushButton("Выбрать карту памяти…", &dialog);
        actions->addWidget(core); actions->addWidget(bios); actions->addWidget(games); actions->addWidget(card); layout->addLayout(actions);
        connect(core, &QPushButton::clicked, &dialog, [this] { selectCore(); });
        connect(bios, &QPushButton::clicked, &dialog, [this] { selectBios(); });
        connect(games, &QPushButton::clicked, &dialog, [this] { addGamesFolder(); });
        connect(card, &QPushButton::clicked, &dialog, [this] { selectCard(); });
        auto *input = new QPushButton("Настроить клавиатуру и геймпад…", &dialog);
        layout->addWidget(input);
        connect(input, &QPushButton::clicked, &dialog, [this] { showInputSettings(); });
        auto *scaleLabel = new QLabel("Масштаб изображения:", &dialog);
        auto *scale = new QComboBox(&dialog);
        scale->addItem("Оригинальные пиксели (1:1)", 0);
        scale->addItem("Вписать, сохраняя пропорции (рекомендуется)", 1);
        scale->addItem("Растянуть на весь экран", 2);
        scale->setCurrentIndex(videoScaleMode_);
        auto *scaleRow = new QHBoxLayout; scaleRow->addWidget(scaleLabel); scaleRow->addWidget(scale, 1); layout->addLayout(scaleRow);
        connect(scale, qOverload<int>(&QComboBox::currentIndexChanged), &dialog, [this, scale](int index) { videoScaleMode_ = scale->itemData(index).toInt(); surface_->setScaleMode(videoScaleMode_); saveSettings(); });
        auto *fullscreen = new QCheckBox("Запускать RetroStation в полноэкранном режиме", &dialog);
        fullscreen->setChecked(startFullscreen_);
        connect(fullscreen, &QCheckBox::toggled, &dialog, [this](bool checked) { startFullscreen_ = checked; saveSettings(); });
        layout->addWidget(fullscreen);
        auto *buttons = new QDialogButtonBox(QDialogButtonBox::Close, &dialog);
        connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject); layout->addWidget(buttons);
        dialog.exec();
    }

    void handleHomeAction(const QString &action) {
        if (action == "launch") selectGame();
        else if (action == "library") openLibraryDialog();
        else if (action == "library-dialog") openLibraryDialog();
        else if (action == "recent-game") openRecentGame();
        else if (action == "saved") selectGameFromFolder(savedGamesRoot_, "Сохранённые игры");
        else if (action == "physical") openPhysicalDisc();
        else if (action == "resume") resumeGame();
        else if (action == "input-settings") showInputSettings();
        else if (action == "launch-ps2") selectPs2Game();
        else if (action == "launch-ps2-disc") launchPs2Disc();
        else if (action == "auto-setup") autoSetupPs2();
        else if (action == "ps1-auto-setup") autoSetupPs1();
        else if (action == "ps2-folder") openFolder(folderPath("PS2/Games"));
        else if (action == "core") selectCore();
        else if (action == "bios") selectBios();
        else if (action == "games-folder") addGamesFolder();
        else if (action == "memory-card") selectCard();
        else if (action == "create-card") createCard();
        else if (action == "quick-save") quickSaveState();
        else if (action == "quick-load") quickLoadState();
        else if (action == "save-state") saveState();
        else if (action == "load-state") loadState();
        else if (action == "pause") togglePause();
        else if (action == "copy-game") saveCurrentGameToComputer();
        else if (action == "fullscreen") toggleFullscreen();
        else if (action == "hud") surface_->toggleHud();
        else if (action == "settings") showSettingsDialog();
        else if (action == "open-root") openFolder(appData());
        else if (action == "screenshots") openFolder(folderPath("Screenshots"));
        else if (action == "screenshot") takeScreenshot();
        else if (action == "audio-info") {
            const auto device = QMediaDevices::defaultAudioOutput();
            QMessageBox::information(this, "Звук", device.isNull() ? "Системное устройство вывода звука не найдено." : "Устройство вывода звука:\n" + device.description());
        } else if (action == "home") { showHomeWithoutStopping(); }
        else if (action == "about") QMessageBox::about(this, "О RetroStation", "RetroStation — интерфейс эмулятора PlayStation 1 на Qt 6 и Libretro/Beetle PSX.\nНавигация вдохновлена PS3 XrossMediaBar.");
    }

    void openRecentGame() {
        QSettings settings(configFilePath(), QSettings::IniFormat);
        const QStringList recent = settings.value("recentGames").toStringList();
        QStringList available, labels;
        for (const QString &path : recent) {
            if (!QFileInfo(path).isFile()) continue;
            available << path;
            labels << QFileInfo(path).completeBaseName() + "  —  " + QFileInfo(path).absolutePath();
        }
        if (available.isEmpty()) {
            QMessageBox::information(this, "Недавние игры", "История пока пуста. Запусти игру — она появится здесь.");
            return;
        }
        bool accepted = false;
        const QString selected = QInputDialog::getItem(this, "Недавние игры", "Выбери игру для быстрого запуска:", labels, 0, false, &accepted);
        if (!accepted) return;
        const int index = labels.indexOf(selected);
        if (index < 0) return;
        if (!core_.isLoaded()) selectCore();
        if (core_.isLoaded()) startGame(available[index]);
    }

    void openLibraryDialog() {
        scanLibrary();
        QDialog dialog(this);
        dialog.setWindowTitle("RetroStation — библиотека игр");
        dialog.resize(900, 620);
        auto *layout = new QVBoxLayout(&dialog);
        auto *search = new QLineEdit(&dialog);
        search->setPlaceholderText("Поиск по названию игры или пути…");
        auto *list = new QListWidget(&dialog);
        list->setStyleSheet("QListWidget{background:#091a31;color:#eef6ff;border:1px solid #34577e;font-size:14px;}QListWidget::item{padding:9px;border-bottom:1px solid #1d3a5c;}QListWidget::item:selected{background:#285987;}");
        for (int i = 0; i < libraryList_->count(); ++i) {
            const auto *source = libraryList_->item(i);
            auto *item = new QListWidgetItem(source->text(), list);
            const QString path = source->data(Qt::UserRole).toString();
            item->setData(Qt::UserRole, path);
            item->setToolTip(path);
        }
        auto *buttons = new QDialogButtonBox(QDialogButtonBox::Open | QDialogButtonBox::Close, &dialog);
        buttons->button(QDialogButtonBox::Open)->setEnabled(list->count() > 0);
        layout->addWidget(search);
        layout->addWidget(list, 1);
        layout->addWidget(buttons);
        connect(search, &QLineEdit::textChanged, &dialog, [list, buttons](const QString &query) {
            int visible = 0;
            for (int i = 0; i < list->count(); ++i) {
                auto *item = list->item(i);
                const bool match = item->text().contains(query, Qt::CaseInsensitive) || item->toolTip().contains(query, Qt::CaseInsensitive);
                item->setHidden(!match);
                if (match) ++visible;
            }
            buttons->button(QDialogButtonBox::Open)->setEnabled(visible > 0);
        });
        connect(list, &QListWidget::itemDoubleClicked, &dialog, &QDialog::accept);
        connect(buttons, &QDialogButtonBox::accepted, &dialog, &QDialog::accept);
        connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
        if (list->count()) list->setCurrentRow(0);
        if (dialog.exec() != QDialog::Accepted || !list->currentItem() || list->currentItem()->isHidden()) return;
        const QString path = list->currentItem()->data(Qt::UserRole).toString();
        if (!core_.isLoaded()) selectCore();
        if (core_.isLoaded()) startGame(path);
    }

    void selectGameFromFolder(const QString &folder, const QString &title) {
        const QString path = QFileDialog::getOpenFileName(this, title, folder, "PlayStation images (*.cue *.bin *.iso *.chd *.pbp *.ccd *.toc *.m3u);;All files (*)");
        if (path.isEmpty()) return;
        if (!core_.isLoaded()) selectCore();
        if (!core_.isLoaded()) return;
        QString launchPath = path;
        if (QFileInfo(path).suffix().compare("bin", Qt::CaseInsensitive) == 0) {
            const QString cue = QFileInfo(path).dir().filePath(QFileInfo(path).completeBaseName() + ".cue");
            if (QFileInfo::exists(cue)) launchPath = cue;
        }
        startGame(launchPath);
    }

    QString ps2RootPath() const { return folderPath("PS2"); }
    QString ps2EmulatorPath() const {
#ifdef Q_OS_WIN
        QDirIterator it(QDir(ps2RootPath()+"/PCSX2").absolutePath(), {"pcsx2-qt.exe"}, QDir::Files, QDirIterator::Subdirectories);
        if (it.hasNext()) return it.next();
#else
        const QString candidate = QDir(ps2RootPath()+"/PCSX2").filePath("pcsx2.AppImage");
        if (QFileInfo::exists(candidate)) return candidate;
#endif
        return {};
    }
    QString ps2BiosPath() const {
        const QString emulator = ps2EmulatorPath();
        const QString base = emulator.isEmpty() ? QDir(ps2RootPath()+"/PCSX2").absolutePath() : QFileInfo(emulator).absolutePath();
        return QDir(base).filePath("bios");
    }

    void selectPs2Game() {
        const QString path = QFileDialog::getOpenFileName(this, "Выбрать игру PlayStation 2",
            folderPath("PS2/Games"),
            "Образы PlayStation 2 (*.iso *.chd *.cso *.zso *.elf);;Все файлы (*)");
        if (path.isEmpty()) return;
        const QString emulator = ps2EmulatorPath();
        if (emulator.isEmpty()) {
            const auto answer = QMessageBox::question(this, "PCSX2 не установлен",
                "Эмулятор PS2 ещё не установлен. Запустить «АвтоНастройку», чтобы скачать PCSX2?",
                QMessageBox::Yes | QMessageBox::No);
            if (answer == QMessageBox::Yes) autoSetupPs2();
            return;
        }
        QDir().mkpath(ps2BiosPath());
        bool biosFound = false;
        QDirIterator it(ps2BiosPath(), {"*.bin", "*.BIN"}, QDir::Files, QDirIterator::Subdirectories);
        while (it.hasNext()) { it.next(); biosFound = true; break; }
        if (!biosFound) {
            QMessageBox::warning(this, "Нужен BIOS PS2",
                "PCSX2 скачан, но для запуска нужен BIOS, снятый с твоей собственной PlayStation 2.\n\n"
                "Положи BIOS-файл .bin в:\n" + QDir::toNativeSeparators(ps2BiosPath()) +
                "\n\nЗатем запусти игру ещё раз. АвтоНастройка не скачивает чужой BIOS.");
            openFolder(ps2BiosPath());
            return;
        }
        QStringList args;
        args << "-portable" << "-fullscreen" << "--" << path;
        if (!QProcess::startDetached(emulator, args, QFileInfo(emulator).absolutePath())) {
            QMessageBox::critical(this, "PCSX2", "Не удалось запустить PCSX2. Проверь установку и Visual C++ Runtime.");
            return;
        }
        statusBar()->showMessage("Запущен PCSX2: " + QFileInfo(path).fileName(), 5000);
    }

    void launchPs2Disc() {
        const QString emulator = ps2EmulatorPath();
        if (emulator.isEmpty()) {
            const auto answer = QMessageBox::question(this, "PCSX2 не установлен",
                "Для запуска DVD PS2 нужно сначала установить PCSX2. Запустить АвтоНастройку?",
                QMessageBox::Yes | QMessageBox::No);
            if (answer == QMessageBox::Yes) autoSetupPs2();
            return;
        }
        bool biosFound = false;
        QDirIterator it(ps2BiosPath(), {"*.bin", "*.BIN"}, QDir::Files, QDirIterator::Subdirectories);
        while (it.hasNext()) { it.next(); biosFound = true; break; }
        if (!biosFound) {
            QMessageBox::warning(this, "Нужен BIOS PS2",
                "Положи собственный BIOS PS2 (.bin) в папку:\n" + QDir::toNativeSeparators(ps2BiosPath()));
            openFolder(ps2BiosPath());
            return;
        }
#ifdef Q_OS_WIN
        const QString drive = "E:";
#else
        const QString drive = "/dev/sr0";
#endif
        const QStringList args = {"-portable", "-fullscreen", "-disc", drive};
        if (!QProcess::startDetached(emulator, args, QFileInfo(emulator).absolutePath())) {
            QMessageBox::critical(this, "PCSX2", "Не удалось запустить PCSX2 с физическим диском.");
            return;
        }
        statusBar()->showMessage("Запуск физического диска PS2 из " + drive, 5000);
    }

    void autoSetupPs2() {
        if (setupProcess_ && setupProcess_->state() != QProcess::NotRunning) {
            QMessageBox::information(this, "АвтоНастройка", "Настройка PCSX2 уже выполняется.");
            return;
        }
        const QString toolsDir = QDir(QCoreApplication::applicationDirPath()).filePath("tools");
#ifdef Q_OS_WIN
        const QString script = QDir(toolsDir).filePath("setup-pcsx2.ps1");
        const QString program = "powershell.exe";
        QStringList args = {"-NoProfile", "-ExecutionPolicy", "Bypass", "-File", script,
                            "-InstallDir", QDir(ps2RootPath()).filePath("PCSX2"),
                            "-GamesDir", folderPath("PS2/Games")};
#else
        const QString script = QDir(toolsDir).filePath("setup-pcsx2.sh");
        const QString program = "bash";
        QStringList args = {script, QDir(ps2RootPath()).filePath("PCSX2"), folderPath("PS2/Games")};
#endif
        if (!QFileInfo::exists(script)) {
            QMessageBox::critical(this, "АвтоНастройка", "Не найден установочный сценарий:\n" + script +
                "\nПереустанови/распакуй RetroStation вместе с папкой tools.");
            return;
        }
        QDir().mkpath(ps2RootPath()+"/Games");
        QDir().mkpath(ps2BiosPath());
        setupProcess_ = new QProcess(this);
        setupProcess_->setProcessChannelMode(QProcess::MergedChannels);
        connect(setupProcess_, &QProcess::readyRead, this, [this] {
            const QString output = QString::fromLocal8Bit(setupProcess_->readAll()).trimmed();
            if (!output.isEmpty()) statusBar()->showMessage("АвтоНастройка: " + output.left(180), 10000);
        });
        connect(setupProcess_, qOverload<int,QProcess::ExitStatus>(&QProcess::finished), this,
            [this](int code, QProcess::ExitStatus exitStatus) {
                const QString log = QString::fromLocal8Bit(setupProcess_->readAll()).trimmed();
                setupProcess_->deleteLater(); setupProcess_ = nullptr;
                if (code == 0 && exitStatus == QProcess::NormalExit && !ps2EmulatorPath().isEmpty()) {
                    const QString installedEmulator = ps2EmulatorPath();
                    const bool launched = QProcess::startDetached(
                        installedEmulator, {"-portable"},
                        QFileInfo(installedEmulator).absolutePath());
                    const QString setupMessage =
                        QString("PCSX2 скачан, распакован и подготовлен в portable-режиме.\n"
                                "Папки BIOS, карт памяти, состояний и скриншотов созданы.\n\n"
                                "%1\n\n"
                                "Осталось добавить собственный BIOS PS2 (.bin) сюда:\n%2"
                                "\n\nИгры PS2 храни в:\n%3")
                            .arg(launched ? "PCSX2 запущен для первичной настройки." :
                                           "Не удалось автоматически открыть — запусти его вручную.")
                            .arg(QDir::toNativeSeparators(ps2BiosPath()))
                            .arg(QDir::toNativeSeparators(folderPath("PS2/Games")));
                    QMessageBox::information(this, "АвтоНастройка завершена", setupMessage);
                    statusBar()->showMessage("PCSX2 установлен; ожидается собственный BIOS PS2", 8000);
                } else {
                    QMessageBox::critical(this, "Ошибка АвтоНастройки",
                        "Не удалось завершить установку PCSX2.\n\n" + log.left(5000));
                }
            });
        setupProcess_->start(program, args);
        if (!setupProcess_->waitForStarted(5000)) {
            setupProcess_->deleteLater(); setupProcess_ = nullptr;
            QMessageBox::critical(this, "АвтоНастройка", "Не удалось запустить установочный сценарий.");
            return;
        }
        statusBar()->showMessage("АвтоНастройка: скачивание PCSX2…");
    }

    void autoSetupPs1() {
        if (ps1SetupProcess_ && ps1SetupProcess_->state() != QProcess::NotRunning) {
            QMessageBox::information(this, "АвтоНастройка PS1", "Загрузка ядра и BIOS PS1 уже выполняется.");
            return;
        }
        const QString toolsDir = QDir(QCoreApplication::applicationDirPath()).filePath("tools");
#ifdef Q_OS_WIN
        const QString script = QDir(toolsDir).filePath("setup-ps1.ps1");
        const QString program = "powershell.exe";
        const QStringList args = {"-NoProfile", "-ExecutionPolicy", "Bypass", "-File", script,
            "-CoreDir", folderPath("Cores"), "-BiosDir", folderPath("BIOS")};
#else
        const QString script = QDir(toolsDir).filePath("setup-ps1.sh");
        const QString program = "bash";
        const QStringList args = {script, folderPath("Cores"), folderPath("BIOS")};
#endif
        if (!QFileInfo::exists(script)) {
            QMessageBox::critical(this, "АвтоНастройка PS1", "Не найден сценарий загрузки:\n" + script);
            return;
        }
        ps1SetupProcess_ = new QProcess(this);
        ps1SetupProcess_->setProcessChannelMode(QProcess::MergedChannels);
        connect(ps1SetupProcess_, &QProcess::readyRead, this, [this] {
            const QString output = QString::fromLocal8Bit(ps1SetupProcess_->readAll()).trimmed();
            if (!output.isEmpty()) statusBar()->showMessage("PS1: " + output.left(180), 10000);
        });
        connect(ps1SetupProcess_, qOverload<int,QProcess::ExitStatus>(&QProcess::finished), this,
            [this](int code, QProcess::ExitStatus exitStatus) {
                const QString log = QString::fromLocal8Bit(ps1SetupProcess_->readAll()).trimmed();
                ps1SetupProcess_->deleteLater();
                ps1SetupProcess_ = nullptr;
#ifdef Q_OS_WIN
                const QString corePath = folderPath("Cores") + "/mednafen_psx_libretro.dll";
#elif defined(Q_OS_MACOS)
                const QString corePath = folderPath("Cores") + "/mednafen_psx_libretro.dylib";
#else
                const QString corePath = folderPath("Cores") + "/mednafen_psx_libretro.so";
#endif
                const QString biosPath = folderPath("BIOS") + "/SCPH1001.BIN";
                if (code == 0 && exitStatus == QProcess::NormalExit &&
                    QFileInfo::exists(corePath) && QFileInfo(biosPath).size() >= 128 * 1024) {
                    g_systemPath = folderPath("BIOS").toUtf8();
                    saveSettings();
                    if (core_.isLoaded()) unloadCore();
                    if (loadCore(corePath)) {
                        QMessageBox::information(this, "АвтоНастройка PS1 завершена",
                            "Ядро Mednafen PSX и BIOS SCPH1001.BIN установлены.\n"
                            "Ядро загружено в RetroStation.");
                        statusBar()->showMessage("PS1 core + BIOS установлены", 7000);
                    } else {
                        QMessageBox::critical(this, "Ошибка ядра PS1",
                            "Файлы скачаны, но RetroStation не смог загрузить ядро:\n" + corePath);
                    }
                } else {
                    QMessageBox::critical(this, "Ошибка АвтоНастройки PS1",
                        "Не удалось скачать или проверить ядро/BIOS.\n\n" + log.left(5000));
                }
            });
        ps1SetupProcess_->start(program, args);
        if (!ps1SetupProcess_->waitForStarted(5000)) {
            ps1SetupProcess_->deleteLater();
            ps1SetupProcess_ = nullptr;
            QMessageBox::critical(this, "АвтоНастройка PS1", "Не удалось запустить сценарий загрузки.");
            return;
        }
        statusBar()->showMessage("PS1: скачивание ядра и BIOS…");
    }

    void toggleFullscreen() { if (isFullScreen()) showNormal(); else showFullScreen(); }

    void loadSettings() {
        QSettings settings(configFilePath(), QSettings::IniFormat);
        corePath_ = settings.value("corePath").toString();
        cardPath_ = settings.value("memoryCard", folderPath("Memory Cards") + "/MemoryCard.mc").toString();
        g_systemPath = settings.value("biosPath", folderPath("BIOS")).toString().toUtf8();
        g_savePath = folderPath("Saves").toUtf8();
        libraryRoot_ = settings.value("libraryPath", folderPath("Games")).toString();
        savedGamesRoot_ = folderPath("Saved Games");
        startFullscreen_ = settings.value("startFullscreen", false).toBool();
        videoScaleMode_ = settings.value("videoScaleMode", 1).toInt();
        surface_->setScaleMode(videoScaleMode_);
        const auto ids = joypadIds();
        for (unsigned id : ids) {
            keyboardMap_[id] = settings.value(QString("input/keyboard/%1").arg(id), defaultKeyboardKey(id)).toInt();
            gamepadMap_[id] = settings.value(QString("input/gamepad/%1").arg(id), id).toUInt();
        }
        QDir().mkpath(libraryRoot_);
        QDir().mkpath(savedGamesRoot_);
        QDir().mkpath(QString::fromUtf8(g_systemPath));
        QDir().mkpath(QString::fromUtf8(g_savePath));
        if (!corePath_.isEmpty() && QFileInfo::exists(corePath_)) {
            loadCore(corePath_);
        } else {
            QStringList candidates;
#ifdef Q_OS_WIN
            candidates << folderPath("Cores") + "/mednafen_psx_libretro.dll"
                       << QCoreApplication::applicationDirPath()+"/cores/mednafen_psx_libretro.dll";
#elif defined(Q_OS_MACOS)
            candidates << folderPath("Cores") + "/mednafen_psx_libretro.dylib"
                       << QCoreApplication::applicationDirPath()+"/cores/mednafen_psx_libretro.dylib";
#else
            candidates << folderPath("Cores") + "/mednafen_psx_libretro.so"
                       << QCoreApplication::applicationDirPath()+"/cores/mednafen_psx_libretro.so"
                       << "/usr/lib/libretro/mednafen_psx_libretro.so"
                       << "/usr/lib/retrostation/mednafen_psx_libretro.so";
#endif
            for(const QString &candidate:candidates) if(QFileInfo::exists(candidate)) {
                if(loadCore(candidate)) break;
            }
        }
    }

    void saveSettings() {
        QSettings settings(configFilePath(), QSettings::IniFormat);
        settings.setValue("startFullscreen", startFullscreen_);
        settings.setValue("corePath", corePath_);
        settings.setValue("memoryCard", cardPath_);
        settings.setValue("biosPath", QString::fromUtf8(g_systemPath));
        settings.setValue("libraryPath", libraryRoot_);
        settings.setValue("videoScaleMode", videoScaleMode_);
        for (auto it = keyboardMap_.cbegin(); it != keyboardMap_.cend(); ++it) settings.setValue(QString("input/keyboard/%1").arg(it.key()), it.value());
        for (auto it = gamepadMap_.cbegin(); it != gamepadMap_.cend(); ++it) settings.setValue(QString("input/gamepad/%1").arg(it.key()), it.value());
    }

    void buildLibraryDock() {
        auto *dock = new QDockWidget("Game library", this);
        dock->setObjectName("GameLibraryDock");
        libraryList_ = new QListWidget(dock);
        libraryList_->setMinimumWidth(220);
        dock->setWidget(libraryList_);
        addDockWidget(Qt::LeftDockWidgetArea, dock);
        connect(libraryList_, &QListWidget::itemDoubleClicked, this, [this](QListWidgetItem *item) {
            if (!core_.isLoaded()) selectCore();
            if (core_.isLoaded()) startGame(item->data(Qt::UserRole).toString());
        });
    }

    void scanLibrary() {
        if (!libraryList_) return;
        libraryList_->clear();
        const QStringList exts{"cue","bin","iso","chd","pbp","ccd","toc","m3u"};
        QStringList files;
        QDirIterator it(libraryRoot_, QDir::Files, QDirIterator::Subdirectories);
        while (it.hasNext()) {
            const QString p=it.next();
            if (exts.contains(QFileInfo(p).suffix().toLower())) files<<p;
        }
        files.sort(Qt::CaseInsensitive);
        QSet<QString> cue;
        QSet<QString> referencedBins;
        for (const auto &p:files) {
            const QFileInfo info(p);
            if (info.suffix().compare("cue",Qt::CaseInsensitive)==0 ||
                info.suffix().compare("toc",Qt::CaseInsensitive)==0) {
                cue.insert(info.absolutePath()+"/"+info.completeBaseName().toLower());
                QFile descriptor(p);
                if(descriptor.open(QIODevice::ReadOnly|QIODevice::Text)) {
                    const QString body=QString::fromUtf8(descriptor.readAll());
                    const QRegularExpression rx(R"rx(^\s*FILE\s+(?:"([^"]+)"|(\S+))\s*(?:\S+.*)?$)rx",
                        QRegularExpression::MultilineOption|QRegularExpression::CaseInsensitiveOption);
                    auto matches=rx.globalMatch(body);
                    while(matches.hasNext()) {
                        const auto match=matches.next();
                        const QString name=match.captured(1).isEmpty()?match.captured(2):match.captured(1);
                        referencedBins.insert(QFileInfo(info.dir(),name).absoluteFilePath().toLower());
                    }
                }
            }
        }
        for (const auto &p:files) {
            QFileInfo i(p);
            if (i.suffix().compare("bin",Qt::CaseInsensitive)==0 &&
                (cue.contains(i.absolutePath()+"/"+i.completeBaseName().toLower()) ||
                 referencedBins.contains(i.absoluteFilePath().toLower()))) continue;
            auto *item=new QListWidgetItem(i.completeBaseName(),libraryList_);
            item->setToolTip(p); item->setData(Qt::UserRole,p);
        }
        statusBar()->showMessage(QString("Library: %1 titles").arg(libraryList_->count()),5000);
    }

    void buildSavedGamesDock() {
        auto *dock=new QDockWidget("Saved Games (local copies)",this);
        dock->setObjectName("SavedGamesDock");
        savedList_=new QListWidget(dock);
        savedList_->setMinimumWidth(220);
        dock->setWidget(savedList_);
        addDockWidget(Qt::RightDockWidgetArea,dock);
        connect(savedList_,&QListWidget::itemDoubleClicked,this,[this](QListWidgetItem *item) {
            if(!core_.isLoaded()) selectCore();
            if(core_.isLoaded()) startGame(item->data(Qt::UserRole).toString());
        });
    }

    void scanSavedGames() {
        if(!savedList_) return;
        savedList_->clear();
        const QStringList exts{"cue","bin","iso","chd","pbp","ccd","toc","m3u"};
        QStringList files;
        QDirIterator it(savedGamesRoot_,QDir::Files,QDirIterator::Subdirectories);
        while(it.hasNext()) {
            const QString p=it.next();
            if(exts.contains(QFileInfo(p).suffix().toLower())) files<<p;
        }
        files.sort(Qt::CaseInsensitive);
        QSet<QString> cue;
        QSet<QString> referencedBins;
        for(const auto &p:files) {
            const QFileInfo info(p);
            if(info.suffix().compare("cue",Qt::CaseInsensitive)==0 ||
               info.suffix().compare("toc",Qt::CaseInsensitive)==0) {
                cue.insert(info.absolutePath()+"/"+info.completeBaseName().toLower());
                QFile descriptor(p);
                if(descriptor.open(QIODevice::ReadOnly|QIODevice::Text)) {
                    const QString body=QString::fromUtf8(descriptor.readAll());
                    const QRegularExpression rx(R"rx(^\s*FILE\s+(?:"([^"]+)"|(\S+))\s*(?:\S+.*)?$)rx",
                        QRegularExpression::MultilineOption|QRegularExpression::CaseInsensitiveOption);
                    auto matches=rx.globalMatch(body);
                    while(matches.hasNext()) {
                        const auto match=matches.next();
                        const QString name=match.captured(1).isEmpty()?match.captured(2):match.captured(1);
                        referencedBins.insert(QFileInfo(info.dir(),name).absoluteFilePath().toLower());
                    }
                }
            }
        }
        for(const auto &p:files) {
            QFileInfo i(p);
            if(i.suffix().compare("bin",Qt::CaseInsensitive)==0 &&
               (cue.contains(i.absolutePath()+"/"+i.completeBaseName().toLower()) ||
                referencedBins.contains(i.absoluteFilePath().toLower()))) continue;
            auto *item=new QListWidgetItem(i.completeBaseName(),savedList_);
            item->setToolTip(p); item->setData(Qt::UserRole,p);
        }
    }

    bool importDiscSet(const QString &source,const QString &folder) {
        const QFileInfo targetInfo(folder);
        QDir parent(targetInfo.absolutePath());
        if(!parent.mkpath(".")) return false;
        const QString targetName=targetInfo.fileName();
        const QString stageName=targetName+".importing";
        const QString backupName=targetName+".previous";
        const QString stagePath=parent.filePath(stageName);
        QDir(stagePath).removeRecursively();
        if(!QDir().mkpath(stagePath)) return false;

        QStringList files;
        QStringList pending{source};
        QSet<QString> seen;
        while(!pending.isEmpty()) {
            const QString current=pending.takeFirst();
            const QString absolute=QFileInfo(current).absoluteFilePath();
            if(seen.contains(absolute)) continue;
            seen.insert(absolute);
            if(!QFileInfo::exists(absolute)) {
                QDir(stagePath).removeRecursively();
                return false;
            }
            files<<absolute;
            const QFileInfo info(absolute);
            const QString ext=info.suffix().toLower();
            if(ext=="ccd") {
                const QString image=info.dir().filePath(info.completeBaseName()+".img");
                if(!QFileInfo::exists(image)) {
                    QDir(stagePath).removeRecursively();
                    return false;
                }
                pending<<image;
                const QString sub=info.dir().filePath(info.completeBaseName()+".sub");
                if(QFileInfo::exists(sub)) pending<<sub;
            } else if(ext=="cue"||ext=="toc"||ext=="m3u") {
                QFile descriptor(absolute);
                if(!descriptor.open(QIODevice::ReadOnly|QIODevice::Text)) {
                    QDir(stagePath).removeRecursively();
                    return false;
                }
                const QString body=QString::fromUtf8(descriptor.readAll());
                if(ext=="cue"||ext=="toc") {
                    const QRegularExpression rx(R"rx(^\s*FILE\s+(?:"([^"]+)"|(\S+))\s*(?:\S+.*)?$)rx",
                        QRegularExpression::MultilineOption|QRegularExpression::CaseInsensitiveOption);
                    auto matches=rx.globalMatch(body);
                    bool found=false;
                    while(matches.hasNext()) {
                        const auto m=matches.next();
                        const QString name=m.captured(1).isEmpty()?m.captured(2):m.captured(1);
                        const QString dep=info.dir().filePath(name);
                        if(!QFileInfo::exists(dep)) {
                            QDir(stagePath).removeRecursively();
                            return false;
                        }
                        pending<<dep;
                        found=true;
                    }
                    if(!found) {
                        QDir(stagePath).removeRecursively();
                        return false;
                    }
                } else {
                    const QRegularExpression rx(R"rx(^\s*([^#\s][^\r\n]*)\s*$)rx",QRegularExpression::MultilineOption);
                    auto matches=rx.globalMatch(body);
                    bool found=false;
                    while(matches.hasNext()) {
                        const QString name=matches.next().captured(1).trimmed();
                        const QString dep=info.dir().filePath(name);
                        if(!QFileInfo::exists(dep)) {
                            QDir(stagePath).removeRecursively();
                            return false;
                        }
                        pending<<dep;
                        found=true;
                    }
                    if(!found) {
                        QDir(stagePath).removeRecursively();
                        return false;
                    }
                }
            }
        }

        const QDir sourceDir=QFileInfo(source).dir();
        for(const QString &src:files) {
            QString relative=sourceDir.relativeFilePath(src);
            if(relative=="."||relative.startsWith("../")) relative=QFileInfo(src).fileName();
            const QString dst=QDir(stagePath).filePath(relative);
            QDir().mkpath(QFileInfo(dst).absolutePath());
            if(!QFile::copy(src,dst)) {
                QDir(stagePath).removeRecursively();
                return false;
            }
        }

        if(parent.exists(backupName)) QDir(parent.filePath(backupName)).removeRecursively();
        const bool hadOriginal=parent.exists(targetName);
        if(hadOriginal&&!parent.rename(targetName,backupName)) {
            QDir(stagePath).removeRecursively();
            return false;
        }
        if(!parent.rename(stageName,targetName)) {
            if(hadOriginal) parent.rename(backupName,targetName);
            QDir(stagePath).removeRecursively();
            return false;
        }
        if(hadOriginal) QDir(parent.filePath(backupName)).removeRecursively();
        return true;
    }
    void importGame() {
        QString source=QFileDialog::getOpenFileName(this,"Import PlayStation game",{},
            "PlayStation images (*.cue *.bin *.iso *.chd *.pbp *.ccd *.toc *.m3u)");
        if(source.isEmpty()) return;
        if(QFileInfo(source).suffix().compare("bin",Qt::CaseInsensitive)==0) {
            const QString cue=QFileInfo(source).dir().filePath(QFileInfo(source).completeBaseName()+".cue");
            if(QFileInfo::exists(cue)) source=cue;
        }
        const QString folder=QDir(libraryRoot_).filePath(QFileInfo(source).completeBaseName());
        if(!importDiscSet(source,folder)) {
            QMessageBox::critical(this,"Import failed","Could not copy the image or one of its referenced tracks.");
            return;
        }
        scanLibrary();
    }

    void addGamesFolder() {
        const QString folder=QFileDialog::getExistingDirectory(this,"Choose games folder",libraryRoot_);
        if(folder.isEmpty()) return;
        libraryRoot_=folder;
        saveSettings();
        scanLibrary();
    }

    void openPhysicalDisc() {
        QStringList drives;
#ifdef Q_OS_WIN
        const DWORD mask=GetLogicalDrives();
        for(int i=0;i<26;++i) if(mask&(1u<<i)) {
            wchar_t root[]=L"A:\\"; root[0]=wchar_t(L'A'+i);
            if(GetDriveTypeW(root)==DRIVE_CDROM)
                drives<<QStringLiteral("\\\\.\\%1:").arg(QChar('A'+i));
        }
#else
        QDir dev("/dev");
        for(const QString &entry:dev.entryList({"sr*","cdrom","dvd"},QDir::System|QDir::Readable))
            drives<<"/dev/"+entry;
#endif
        if(drives.isEmpty()) {
            QMessageBox::information(this,"Optical drive",
                "No optical drive was detected.\n\nInsert a PlayStation CD and check that the drive appears in Windows Explorer or /dev/sr0 on Linux.");
            return;
        }
        bool accepted=false;
        const QString device=QInputDialog::getItem(this,"Read PlayStation CD",
            "Select the physical CD/DVD drive. RetroStation will read the disc into a CUE/BIN image before starting it:",
#ifdef Q_OS_WIN
            drives, qMax(0, drives.indexOf(QStringLiteral("\\\\.\\E:"))), false, &accepted);
#else
            drives, 0, false, &accepted);
#endif
        if(!accepted||device.isEmpty()) return;
        if(!core_.isLoaded()) selectCore();
        if(!core_.isLoaded()) return;
        dumpPhysicalDisc(device,true);
    }

    bool isPhysicalSource(const QString &path) const {
#ifdef Q_OS_WIN
        return path.startsWith("\\\\.\\");
#else
        return path.startsWith("/dev/");
#endif
    }

    QString createDiscRamWorkspace() {
        discRamCache_.clear();
        discRamWorkspace_.reset();
        discRamUsesPhysicalRamDisk_ = false;
        discRamBytes_ = 0;
        QString ramRoot;
#ifdef Q_OS_WIN
        const DWORD mask = GetLogicalDrives();
        for (int i = 0; i < 26; ++i) {
            if (!(mask & (1u << i))) continue;
            wchar_t root[] = L"A:\\";
            root[0] = wchar_t(L'A' + i);
            if (GetDriveTypeW(root) == DRIVE_RAMDISK) {
                ramRoot = QString::fromWCharArray(root);
                discRamUsesPhysicalRamDisk_ = true;
                break;
            }
        }
        if (ramRoot.isEmpty())
            ramRoot = QStandardPaths::writableLocation(QStandardPaths::TempLocation);
#else
        ramRoot = "/dev/shm";
        if (!QFileInfo(ramRoot).isDir() || !QFileInfo(ramRoot).isWritable())
            ramRoot = QStandardPaths::writableLocation(QStandardPaths::TempLocation);
        else
            discRamUsesPhysicalRamDisk_ = true; // Linux tmpfs is RAM-backed.
#endif
        if (ramRoot.isEmpty()) return {};
        discRamWorkspace_ = std::make_unique<QTemporaryDir>(
            QDir(ramRoot).filePath("RetroStation-Disc-XXXXXX"));
        if (!discRamWorkspace_->isValid()) {
            discRamWorkspace_.reset();
            return {};
        }
        return discRamWorkspace_->path();
    }

    bool retainDiscFilesInMemory(const QString &root, QString *error) {
        if (!discRamUsesPhysicalRamDisk_ && !discRamCache_.isEmpty()) {
            qint64 cachedBytes = 0;
            for (auto it = discRamCache_.cbegin(); it != discRamCache_.cend(); ++it) {
                if (cachedBytes > 2ll * 1024ll * 1024ll * 1024ll - it.value().size()) {
                    if (error) *error = "Disc image is larger than the 2 GiB RAM-cache safety limit.";
                    discRamCache_.clear();
                    return false;
                }
                cachedBytes += it.value().size();
            }
            discRamBytes_ = cachedBytes;
            g_discRamFiles = &discRamCache_;
            return cachedBytes > 0;
        }
        QDirIterator it(root, QDir::Files, QDirIterator::Subdirectories);
        qint64 totalBytes = 0;
        while (it.hasNext()) {
            const QString path = it.next();
            const qint64 size = QFileInfo(path).size();
            if (size < 0 || totalBytes > 2ll * 1024ll * 1024ll * 1024ll - size) {
                if (error) *error = "Disc image is larger than the 2 GiB RAM-cache safety limit.";
                discRamCache_.clear();
                return false;
            }
            totalBytes += size;
            // If no OS RAM-backed filesystem is available, keep every disc file
            // in the frontend's in-memory VFS and expose it through ram://.
            if (!discRamUsesPhysicalRamDisk_) {
                QFile file(path);
                if (!file.open(QIODevice::ReadOnly)) {
                    if (error) *error = "Could not preload a disc track into memory: " + path;
                    discRamCache_.clear();
                    return false;
                }
                QByteArray bytes = file.readAll();
                if (bytes.size() != size) {
                    if (error) *error = "Incomplete RAM preload for: " + path;
                    discRamCache_.clear();
                    return false;
                }
                discRamCache_.insert(rsVfsKey(path), std::move(bytes));
            }
        }
        if (!discRamUsesPhysicalRamDisk_) g_discRamFiles = &discRamCache_;
        discRamBytes_ = totalBytes;
        if (totalBytes == 0) {
            if (error) *error = "The disc reader produced no image files.";
            return false;
        }
        return true;
    }

    void releaseDiscRamWorkspace() {
        discRamCache_.clear();
        if (g_discRamFiles == &discRamCache_) g_discRamFiles = nullptr;
        discRamWorkspace_.reset();
        discRamUsesPhysicalRamDisk_ = false;
        discRamBytes_ = 0;
    }

    void dumpPhysicalDisc(const QString &selectedDevice, bool launchAfterDump) {
        if (launchAfterDump && gameLoaded_) stopGame();
        if(discDumpProcess_ && discDumpProcess_->state()!=QProcess::NotRunning) {
            QMessageBox::information(this,"Disc copy","A disc read is already running.");
            return;
        }
        QString device=selectedDevice;
#ifndef Q_OS_WIN
        const QString cdrdao=QStandardPaths::findExecutable("cdrdao");
        const QString toc2cue=QStandardPaths::findExecutable("toc2cue");
        if(cdrdao.isEmpty() || toc2cue.isEmpty()) {
            QMessageBox::warning(this,"CD reader tools are missing",
                "RetroStation needs cdrdao and toc2cue to preserve all PS1 CD tracks.\n\n"
                "Install them with:\nsudo apt install cdrdao\n\n"
                "Then make sure your user can access the optical drive (usually the cdrom group).");
            return;
        }
#endif
        QString defaultName="PlayStation Disc";
        if(!selectedDevice.isEmpty()) {
#ifdef Q_OS_WIN
            defaultName=QString("PlayStation Disc %1").arg(selectedDevice.mid(4,1));
#else
            defaultName=QString("PlayStation Disc %1").arg(QFileInfo(selectedDevice).fileName());
#endif
        }
        QString folder;
        QString base;
        if (launchAfterDump) {
            folder = createDiscRamWorkspace();
            if (folder.isEmpty()) {
                QMessageBox::critical(this,"Disc-to-RAM","Could not create a temporary RAM-backed workspace.");
                return;
            }
            base = "PlayStationDisc";
        } else {
            const QString tocPath=QFileDialog::getSaveFileName(this,"Save physical PlayStation CD",
                QDir(savedGamesRoot_).filePath(defaultName+".toc"),"Disc TOC (*.toc)");
            if(tocPath.isEmpty()) return;
            const QString normalized=tocPath.endsWith(".toc",Qt::CaseInsensitive)?tocPath:tocPath+".toc";
            const QFileInfo tocInfo(normalized);
            folder=tocInfo.absolutePath();
            base=tocInfo.completeBaseName();
            const QString relativeFolder=QDir(savedGamesRoot_).relativeFilePath(folder);
            if(relativeFolder==".."||relativeFolder.startsWith("../")||relativeFolder.startsWith("..\\")) {
                QMessageBox::warning(this,"Saved Games","Choose a destination inside the Saved Games folder.");
                return;
            }
        }
        const QString normalizedToc=QDir(folder).filePath(base+".toc");
        const QString binPath=QDir(folder).filePath(base+".bin");
        const QString cuePath=QDir(folder).filePath(base+".cue");
        QDir().mkpath(folder);
#ifdef Q_OS_WIN
        HANDLE drive=CreateFileW(reinterpret_cast<LPCWSTR>(device.utf16()),GENERIC_READ,
            FILE_SHARE_READ|FILE_SHARE_WRITE,nullptr,OPEN_EXISTING,FILE_ATTRIBUTE_NORMAL,nullptr);
        if(drive==INVALID_HANDLE_VALUE) {
            QMessageBox::critical(this,"Cannot open CD drive",
                "Windows refused access to "+device+".\nError code: "+QString::number(GetLastError())+
                "\nClose programs using the disc and check that the drive is ready.");
            return;
        }
        CDROM_TOC toc{};
        DWORD returned=0;
        if(!DeviceIoControl(drive,IOCTL_CDROM_READ_TOC,nullptr,0,&toc,sizeof(toc),&returned,nullptr)||
           toc.LastTrack<toc.FirstTrack||toc.LastTrack-toc.FirstTrack>98) {
            const DWORD error=GetLastError(); CloseHandle(drive);
            QMessageBox::critical(this,"Cannot read disc table",
                "Windows could not read the CD track table.\nError code: "+QString::number(error));
            return;
        }
        auto addressToLba=[](const UCHAR address[4])->qint64 {
            return qint64(address[1])*60*75+qint64(address[2])*75+address[3]-150;
        };
        const int trackCount=int(toc.LastTrack-toc.FirstTrack)+1;
        const qint64 leadOut=addressToLba(toc.TrackData[trackCount].Address);
        if(leadOut<=0) {
            CloseHandle(drive);
            QMessageBox::critical(this,"Invalid disc table","The CD drive returned an invalid lead-out position.");
            return;
        }
        QString cueText;
        QProgressDialog progress("Reading raw CD sectors…","Cancel",0,trackCount,this);
        progress.setWindowTitle("Reading PlayStation CD");
        progress.setWindowModality(Qt::WindowModal);
        progress.setMinimumDuration(0);
        progress.setValue(0);
        bool readOk=true;
        QString failure;
        QStringList createdTrackFiles;
        qint64 ramTrackBytes = 0;
        const bool memoryOnly = launchAfterDump && !discRamUsesPhysicalRamDisk_;
        for(int t=0;t<trackCount&&readOk;++t) {
            const TRACK_DATA &track=toc.TrackData[t];
            const qint64 first=addressToLba(track.Address);
            const qint64 next=(t+1<trackCount)?addressToLba(toc.TrackData[t+1].Address):leadOut;
            if(first<0||next<=first||next>leadOut) {
                readOk=false; failure="The drive returned invalid track boundaries."; break;
            }
            const bool isData=(track.Control&0x04)!=0;
            const QString trackName=QString("%1_track%2.bin").arg(base).arg(int(track.TrackNumber),2,10,QChar('0'));
            const QString trackPath=QDir(folder).filePath(trackName);
            QFile output;
            QByteArray trackData;
            const qint64 expectedTrackBytes = (next-first)*2352;
            if (memoryOnly) {
                if (expectedTrackBytes <= 0 ||
                    ramTrackBytes > 2ll*1024ll*1024ll*1024ll-expectedTrackBytes) {
                    readOk=false; failure="Disc is larger than the 2 GiB RAM-cache safety limit."; break;
                }
                ramTrackBytes += expectedTrackBytes;
                trackData.reserve(qsizetype(expectedTrackBytes));
            } else {
                createdTrackFiles<<trackPath;
                output.setFileName(trackPath);
                if(!output.open(QIODevice::WriteOnly|QIODevice::Truncate)) {
                    readOk=false; failure="Cannot create "+trackPath; break;
                }
            }
            cueText += QString("FILE \"%1\" BINARY\n  TRACK %2 %3\n    INDEX 01 00:00:00\n")
                .arg(trackName)
                .arg(int(track.TrackNumber),2,10,QChar('0'))
                .arg(isData?"MODE2/2352":"AUDIO");
            for(qint64 lba=first;lba<next;) {
                if(progress.wasCanceled()) { readOk=false; failure="Reading was cancelled."; break; }
                const ULONG count=ULONG(qMin<qint64>(16,next-lba));
                RAW_READ_INFO request{};
                request.DiskOffset.QuadPart=lba*2048;
                request.SectorCount=count;
                request.TrackMode=isData?YellowMode2:CDDA;
                QByteArray raw(int(count)*2352,char(0));
                DWORD bytes=0;
                if(!DeviceIoControl(drive,IOCTL_CDROM_RAW_READ,&request,sizeof(request),
                    raw.data(),DWORD(raw.size()),&bytes,nullptr)||bytes!=DWORD(raw.size())) {
                    readOk=false;
                    failure="Raw sector read failed at LBA "+QString::number(lba)+
                        ". Windows error: "+QString::number(GetLastError());
                    break;
                }
                if (memoryOnly) {
                    trackData.append(raw);
                } else if(output.write(raw)!=raw.size()) {
                    readOk=false; failure="Could not write track image "+trackName; break;
                }
                lba+=count;
            }
            if (output.isOpen()) output.close();
            if (memoryOnly && readOk) {
                if (trackData.size() != expectedTrackBytes) {
                    readOk=false;
                    failure="Incomplete in-memory track: "+trackName;
                } else {
                    discRamCache_.insert(rsVfsKey(trackPath),std::move(trackData));
                }
            }
            if(!readOk) for(const QString &partial:createdTrackFiles) QFile::remove(partial);
            progress.setValue(t+1);
            QCoreApplication::processEvents();
        }
        CloseHandle(drive);
        if(!readOk) {
            QFile::remove(cuePath);
            if (launchAfterDump) releaseDiscRamWorkspace();
            QMessageBox::critical(this,"CD read failed",failure+
                "\n\nThe drive may not support raw reads, or the disc may be damaged. No incomplete game was added to Saved Games.");
            return;
        }
        const QByteArray cueBytes=cueText.toUtf8();
        if (memoryOnly) {
            discRamCache_.insert(rsVfsKey(cuePath),cueBytes);
        } else {
            QFile cue(cuePath);
            if(!cue.open(QIODevice::WriteOnly|QIODevice::Text)||cue.write(cueBytes)!=cueBytes.size()) {
                for(const QString &partial:createdTrackFiles) QFile::remove(partial);
                if (launchAfterDump) releaseDiscRamWorkspace();
                QMessageBox::critical(this,"CUE creation failed","The tracks were read, but the CUE descriptor could not be written. Partial track files were removed.");
                return;
            }
            cue.close();
        }
        if(launchAfterDump) {
            QString cacheError;
            if(!retainDiscFilesInMemory(folder,&cacheError)) {
                releaseDiscRamWorkspace();
                QMessageBox::critical(this,"Disc-to-RAM","Could not preload the complete disc into RAM.\n\n"+cacheError);
                return;
            }
            const QString corePath = discRamUsesPhysicalRamDisk_
                ? cuePath : QStringLiteral("ram://retrostation/") + QFileInfo(cuePath).fileName();
            if(startGame(cuePath,corePath))
                statusBar()->showMessage(QString("Disc loaded into %1 (%2 MiB): %3")
                    .arg(discRamUsesPhysicalRamDisk_?"RAM disk":"RAM VFS")
                    .arg(discRamBytes_/1024/1024)
                    .arg(QFileInfo(cuePath).fileName()),8000);
            else
                releaseDiscRamWorkspace();
        } else {
            scanSavedGames();
            statusBar()->showMessage("Physical PlayStation CD copied to Saved Games: "+QFileInfo(cuePath).fileName(),8000);
        }
        return;
#else
        auto *process=new QProcess(this);
        discDumpProcess_=process;
        connect(process,&QProcess::readyReadStandardError,this,[this,process] {
            const QString output=QString::fromLocal8Bit(process->readAllStandardError()).trimmed();
            if(!output.isEmpty()) statusBar()->showMessage(output.right(220),5000);
        });
        connect(process,qOverload<int,QProcess::ExitStatus>(&QProcess::finished),this,
            [this,process,cdrdao,toc2cue,device,normalizedToc,binPath,cuePath,launchAfterDump](int code,QProcess::ExitStatus exitStatus) {
                const QString error=QString::fromLocal8Bit(process->readAllStandardError()).trimmed();
                const bool readOk=exitStatus==QProcess::NormalExit&&code==0&&QFileInfo::exists(normalizedToc)&&QFileInfo::exists(binPath)&&QFileInfo(binPath).size()>0;
                if(discDumpProcess_==process) discDumpProcess_=nullptr;
                process->deleteLater();
                if(!readOk) {
                    QMessageBox::critical(this,"CD read failed",
                        "cdrdao could not read the disc. Check that it is a PlayStation CD, the drive is not busy, and the current user has permission to access it.\\n\\n"
                        "Device: "+device+"\\n"+error);
                    return;
                }
                const int convertCode=QProcess::execute(toc2cue,{normalizedToc,cuePath});
                if(convertCode!=0||!QFileInfo::exists(cuePath)||QFileInfo(cuePath).size()==0) {
                    QMessageBox::critical(this,"CUE conversion failed",
                        "The CD was read, but toc2cue could not create a valid CUE descriptor. The original BIN and TOC files were kept in Saved Games.");
                    scanSavedGames();
                    return;
                }
                if(launchAfterDump) {
                    QString cacheError;
                    if(!retainDiscFilesInMemory(QFileInfo(cuePath).absolutePath(),&cacheError)) {
                        releaseDiscRamWorkspace();
                        QMessageBox::critical(this,"Disc-to-RAM","Could not preload the complete disc into RAM.\n\n"+cacheError);
                        return;
                    }
                    if(!core_.isLoaded()) selectCore();
                    if(!core_.isLoaded()) { releaseDiscRamWorkspace(); return; }
                    const QString corePath = discRamUsesPhysicalRamDisk_
                        ? cuePath : QStringLiteral("ram://retrostation/") + QFileInfo(cuePath).fileName();
                    if(startGame(cuePath,corePath))
                        statusBar()->showMessage(QString("Disc loaded into %1 (%2 MiB): %3")
                            .arg(discRamUsesPhysicalRamDisk_?"RAM disk":"RAM VFS")
                            .arg(discRamBytes_/1024/1024)
                            .arg(QFileInfo(cuePath).fileName()),8000);
                    else
                        releaseDiscRamWorkspace();
                } else {
                    scanSavedGames();
                    statusBar()->showMessage("Physical PlayStation CD copied to Saved Games: "+QFileInfo(cuePath).fileName(),8000);
                }
            });
        process->setWorkingDirectory(folder);
#ifdef Q_OS_WIN
        process->start(cdrdao,{"--driver","generic-mmc","read-cd","--device",device,"--read-raw","--datafile",QFileInfo(binPath).fileName(),QFileInfo(normalizedToc).fileName()});
#else
        process->start(cdrdao,{"--driver","generic-mmc","read-cd","--device",device,"--read-raw","--datafile",QFileInfo(binPath).fileName(),QFileInfo(normalizedToc).fileName()});
#endif
        if(!process->waitForStarted(5000)) {
            discDumpProcess_=nullptr;
            QMessageBox::critical(this,"CD read failed","Could not start cdrdao: "+process->errorString());
            process->deleteLater();
            return;
        }
        statusBar()->showMessage("Reading the complete PlayStation CD (all tracks) into BIN/TOC…",15000);
#endif
    }

    void saveCurrentGameToComputer() {
        if(!gameLoaded_) {
            QMessageBox::information(this,"Save game to computer","Start a game first.");
            return;
        }
        if(isPhysicalSource(gamePath_)) {
            dumpPhysicalDisc(gamePath_,false);
            return;
        }
        if (discRamWorkspace_ && !discRamCache_.isEmpty() &&
            QFileInfo(gamePath_).absolutePath() == QFileInfo(discRamWorkspace_->path()).absoluteFilePath()) {
            const QString folder=QDir(savedGamesRoot_).filePath(QFileInfo(gamePath_).completeBaseName());
            if (!QDir().mkpath(folder)) {
                QMessageBox::critical(this,"Save game to computer","Could not create the Saved Games destination.");
                return;
            }
            for (auto it=discRamCache_.cbegin(); it!=discRamCache_.cend(); ++it) {
                const QString destination=QDir(folder).filePath(QFileInfo(it.key()).fileName());
                QSaveFile output(destination);
                if (!output.open(QIODevice::WriteOnly) ||
                    output.write(it.value()) != it.value().size() || !output.commit()) {
                    QMessageBox::critical(this,"Save game to computer",
                        "Could not write a RAM-cached disc file:\n"+destination);
                    return;
                }
            }
            scanSavedGames();
            statusBar()->showMessage("RAM disc copied into Saved Games: "+QFileInfo(gamePath_).completeBaseName(),6000);
            return;
        }
        if(!QFileInfo::exists(gamePath_)) {
            QMessageBox::warning(this,"Save game to computer","The original game image is no longer available.");
            return;
        }
        QString source=gamePath_;
        if(QFileInfo(source).suffix().compare("bin",Qt::CaseInsensitive)==0) {
            const QString cue=QFileInfo(source).dir().filePath(QFileInfo(source).completeBaseName()+".cue");
            if(QFileInfo::exists(cue)) source=cue;
        }
        const QString folder=QDir(savedGamesRoot_).filePath(QFileInfo(source).completeBaseName());
        if(!importDiscSet(source,folder)) {
            QMessageBox::critical(this,"Copy failed","Could not copy the game image and its referenced tracks.");
            return;
        }
        scanSavedGames();
        statusBar()->showMessage("Game copied into Saved Games: "+QFileInfo(source).completeBaseName(),6000);
    }

    bool coreReady() const { return coreInitialized_ && core_.isLoaded(); }

    static QList<unsigned> joypadIds() {
        return {RETRO_DEVICE_ID_JOYPAD_B, RETRO_DEVICE_ID_JOYPAD_A, RETRO_DEVICE_ID_JOYPAD_Y,
            RETRO_DEVICE_ID_JOYPAD_X, RETRO_DEVICE_ID_JOYPAD_START, RETRO_DEVICE_ID_JOYPAD_SELECT,
            RETRO_DEVICE_ID_JOYPAD_UP, RETRO_DEVICE_ID_JOYPAD_DOWN, RETRO_DEVICE_ID_JOYPAD_LEFT,
            RETRO_DEVICE_ID_JOYPAD_RIGHT, RETRO_DEVICE_ID_JOYPAD_L, RETRO_DEVICE_ID_JOYPAD_R,
            RETRO_DEVICE_ID_JOYPAD_L2, RETRO_DEVICE_ID_JOYPAD_R2, RETRO_DEVICE_ID_JOYPAD_L3,
            RETRO_DEVICE_ID_JOYPAD_R3};
    }
    static QString joypadName(unsigned id) {
        switch(id) {
        case RETRO_DEVICE_ID_JOYPAD_B: return "Крест (B)";
        case RETRO_DEVICE_ID_JOYPAD_A: return "Круг (A)";
        case RETRO_DEVICE_ID_JOYPAD_Y: return "Квадрат (Y)";
        case RETRO_DEVICE_ID_JOYPAD_X: return "Треугольник (X)";
        case RETRO_DEVICE_ID_JOYPAD_START: return "Start";
        case RETRO_DEVICE_ID_JOYPAD_SELECT: return "Select";
        case RETRO_DEVICE_ID_JOYPAD_UP: return "Вверх";
        case RETRO_DEVICE_ID_JOYPAD_DOWN: return "Вниз";
        case RETRO_DEVICE_ID_JOYPAD_LEFT: return "Влево";
        case RETRO_DEVICE_ID_JOYPAD_RIGHT: return "Вправо";
        case RETRO_DEVICE_ID_JOYPAD_L: return "L1";
        case RETRO_DEVICE_ID_JOYPAD_R: return "R1";
        case RETRO_DEVICE_ID_JOYPAD_L2: return "L2";
        case RETRO_DEVICE_ID_JOYPAD_R2: return "R2";
        case RETRO_DEVICE_ID_JOYPAD_L3: return "Нажатие L3";
        case RETRO_DEVICE_ID_JOYPAD_R3: return "Нажатие R3";
        default: return QString("Кнопка %1").arg(id);
        }
    }
    static int defaultKeyboardKey(unsigned id) {
        switch(id) {
        case RETRO_DEVICE_ID_JOYPAD_B: return Qt::Key_Z;
        case RETRO_DEVICE_ID_JOYPAD_A: return Qt::Key_X;
        case RETRO_DEVICE_ID_JOYPAD_Y: return Qt::Key_A;
        case RETRO_DEVICE_ID_JOYPAD_X: return Qt::Key_S;
        case RETRO_DEVICE_ID_JOYPAD_START: return Qt::Key_Return;
        case RETRO_DEVICE_ID_JOYPAD_SELECT: return Qt::Key_Backspace;
        case RETRO_DEVICE_ID_JOYPAD_UP: return Qt::Key_Up;
        case RETRO_DEVICE_ID_JOYPAD_DOWN: return Qt::Key_Down;
        case RETRO_DEVICE_ID_JOYPAD_LEFT: return Qt::Key_Left;
        case RETRO_DEVICE_ID_JOYPAD_RIGHT: return Qt::Key_Right;
        case RETRO_DEVICE_ID_JOYPAD_L: return Qt::Key_Q;
        case RETRO_DEVICE_ID_JOYPAD_R: return Qt::Key_W;
        case RETRO_DEVICE_ID_JOYPAD_L2: return Qt::Key_1;
        case RETRO_DEVICE_ID_JOYPAD_R2: return Qt::Key_2;
        case RETRO_DEVICE_ID_JOYPAD_L3: return Qt::Key_3;
        case RETRO_DEVICE_ID_JOYPAD_R3: return Qt::Key_4;
        default: return 0;
        }
    }
    void showInputSettings() {
        QDialog dialog(this);
        dialog.setWindowTitle("RetroStation — управление");
        dialog.setMinimumSize(760, 680);
        auto *root = new QVBoxLayout(&dialog);
        auto *hint = new QLabel("Назначай клавиши и физические кнопки геймпада для каждой команды PS1. Настройки сохраняются в Config/settings.ini.", &dialog);
        hint->setWordWrap(true); root->addWidget(hint);
        auto *grid = new QGridLayout;
        grid->addWidget(new QLabel("Кнопка PS1", &dialog), 0, 0);
        grid->addWidget(new QLabel("Клавиатура", &dialog), 0, 1);
        grid->addWidget(new QLabel("Кнопка геймпада", &dialog), 0, 2);
        QHash<unsigned, QKeySequenceEdit *> keyEditors;
        QHash<unsigned, QComboBox *> padEditors;
        const auto ids = joypadIds();
        for (int row = 0; row < ids.size(); ++row) {
            const unsigned id = ids[row];
            grid->addWidget(new QLabel(joypadName(id), &dialog), row + 1, 0);
            auto *key = new QKeySequenceEdit(QKeySequence(keyboardMap_.value(id, defaultKeyboardKey(id))), &dialog);
            key->setMaximumSequenceLength(1);
            keyEditors.insert(id, key);
            grid->addWidget(key, row + 1, 1);
            auto *pad = new QComboBox(&dialog);
            for (unsigned source : ids) pad->addItem(joypadName(source), source);
            int selected = pad->findData(gamepadMap_.value(id, id));
            pad->setCurrentIndex(selected >= 0 ? selected : pad->findData(id));
            padEditors.insert(id, pad);
            grid->addWidget(pad, row + 1, 2);
        }
        root->addLayout(grid, 1);
        auto *buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, &dialog);
        auto *reset = buttons->addButton("По умолчанию", QDialogButtonBox::ResetRole);
        connect(reset, &QPushButton::clicked, &dialog, [&] {
            for (unsigned id : ids) {
                keyEditors[id]->clear();
                keyEditors[id]->setKeySequence(QKeySequence(defaultKeyboardKey(id)));
                padEditors[id]->setCurrentIndex(padEditors[id]->findData(id));
            }
        });
        connect(buttons, &QDialogButtonBox::accepted, &dialog, &QDialog::accept);
        connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
        root->addWidget(buttons);
        if (dialog.exec() != QDialog::Accepted) return;
        for (unsigned id : ids) {
            const QKeySequence seq = keyEditors[id]->keySequence();
            keyboardMap_[id] = seq.isEmpty() ? 0 : seq[0].key();
            gamepadMap_[id] = padEditors[id]->currentData().toUInt();
        }
        saveSettings();
        statusBar()->showMessage("Раскладки клавиатуры и геймпада сохранены.", 5000);
    }

    void selectCore() {
#ifdef Q_OS_WIN
        const QString filter = "Libretro core (*.dll)";
#elif defined(Q_OS_MACOS)
        const QString filter = "Libretro core (*.dylib)";
#else
        const QString filter = "Libretro core (*.so)";
#endif
        const QString path = QFileDialog::getOpenFileName(this, "Select Libretro PS1 core", {}, filter);
        if (!path.isEmpty()) loadCore(path);
    }

    template<typename T>
    bool resolve(T &target, const char *name) {
        target = reinterpret_cast<T>(core_.resolve(name));
        return target != nullptr;
    }

    void unloadCore() {
        if (coreInitialized_ && coreDeinit_) coreDeinit_();
        g_coreVariables.clear();
        coreInitialized_ = false;
        core_.unload();
        coreApiVersion_ = nullptr;
        coreGetSystemInfo_ = nullptr;
        coreInit_ = nullptr;
        coreDeinit_ = nullptr;
        coreLoadGame_ = nullptr;
        coreUnloadGame_ = nullptr;
        coreRun_ = nullptr;
        coreGetAvInfo_ = nullptr;
        coreSetController_ = nullptr;
        coreReset_ = nullptr;
        coreSerializeSize_ = nullptr;
        coreSerialize_ = nullptr;
        coreUnserialize_ = nullptr;
        diskControl_ = {};
        diskControlAvailable_ = false;
    }

    bool loadCore(const QString &path) {
        stopGame();
        unloadCore();
        core_.setFileName(path);
        if (!core_.load()) {
            QMessageBox::critical(this, "Core load failed", core_.errorString());
            return false;
        }
        const bool ok =
            resolve(coreApiVersion_, "retro_api_version") &&
            resolve(coreGetSystemInfo_, "retro_get_system_info") &&
            resolve(coreInit_, "retro_init") &&
            resolve(coreDeinit_, "retro_deinit") &&
            resolve(coreLoadGame_, "retro_load_game") &&
            resolve(coreUnloadGame_, "retro_unload_game") &&
            resolve(coreRun_, "retro_run") &&
            resolve(coreGetAvInfo_, "retro_get_system_av_info") &&
            resolve(coreSetController_, "retro_set_controller_port_device") &&
            resolve(coreReset_, "retro_reset");
        resolve(coreSerializeSize_, "retro_serialize_size");
        resolve(coreSerialize_, "retro_serialize");
        resolve(coreUnserialize_, "retro_unserialize");
        SetEnvironment setEnvironment = nullptr;
        SetVideo setVideo = nullptr;
        SetAudio setAudio = nullptr;
        SetAudioBatch setAudioBatch = nullptr;
        SetInputPoll setInputPoll = nullptr;
        SetInputState setInputState = nullptr;
        const bool callbacks =
            resolve(setEnvironment, "retro_set_environment") &&
            resolve(setVideo, "retro_set_video_refresh") &&
            resolve(setAudio, "retro_set_audio_sample") &&
            resolve(setAudioBatch, "retro_set_audio_sample_batch") &&
            resolve(setInputPoll, "retro_set_input_poll") &&
            resolve(setInputState, "retro_set_input_state");
        if (!ok || !callbacks) {
            QMessageBox::critical(this, "Invalid core",
                                  "The selected library does not export the required Libretro API.");
            unloadCore();
            return false;
        }
        const unsigned apiVersion=coreApiVersion_();
        if(apiVersion!=RETRO_API_VERSION) {
            QMessageBox::critical(this,"Incompatible core",QString("Libretro API version %1 is not supported (expected %2).")
                                  .arg(apiVersion).arg(RETRO_API_VERSION));
            unloadCore();
            return false;
        }
        retro_system_info systemInfo{};
        coreGetSystemInfo_(&systemInfo);
        setEnvironment(environmentCallback);
        setVideo(videoCallback);
        setAudio(audioCallback);
        setAudioBatch(audioBatchCallback);
        setInputPoll(inputPollCallback);
        setInputState(inputStateCallback);
        coreInit_();
        coreInitialized_ = true;
        coreSetController_(0, RETRO_DEVICE_JOYPAD);
        corePath_ = path;
        saveSettings();
        const QString coreName=systemInfo.library_name?QString::fromUtf8(systemInfo.library_name):QFileInfo(path).fileName();
        const QString coreVersion=systemInfo.library_version?QString::fromUtf8(systemInfo.library_version):QString();
        statusBar()->showMessage("Core loaded: "+coreName+(coreVersion.isEmpty()?QString():" "+coreVersion));
        return true;
    }

    void selectBios() {
        const QString path = QFileDialog::getExistingDirectory(this, "Select BIOS/system directory",
                                                                QString::fromUtf8(g_systemPath));
        if (!path.isEmpty()) {
            g_systemPath = path.toUtf8();
            saveSettings();
            statusBar()->showMessage("System directory: " + path);
        }
    }

    void selectCard() {
        if(gameLoaded_) {
            QMessageBox::information(this,"Memory card","Eject the game before changing its memory card.");
            return;
        }
        const QString path = QFileDialog::getOpenFileName(this, "Select PlayStation memory card",
                                                          {}, "Memory card (*.mc *.mcr *.srm);;All files (*)");
        if (!path.isEmpty()) {
            cardPath_ = path;
            saveRamPath_.clear();
            saveSettings();
            statusBar()->showMessage("Memory card selected: " + QFileInfo(path).fileName());
        }
    }

    void createCard() {
        if(gameLoaded_) {
            QMessageBox::information(this,"Memory card","Eject the game before creating or changing its memory card.");
            return;
        }
        const QString path = QFileDialog::getSaveFileName(this, "Create PlayStation memory card",
                                                          folderPath("Memory Cards") + "/MemoryCard.mc", "Memory card (*.mc)");
        if (path.isEmpty()) return;
        QByteArray card(128 * 1024, char(0xff));
        auto setFrameChecksum=[](QByteArray &frame) {
            unsigned char checksum=0;
            for(int i=0;i<127;++i) checksum^=static_cast<unsigned char>(frame[i]);
            frame[127]=char(checksum);
        };
        QByteArray header(128,char(0));
        header[0]='M'; header[1]='C';
        setFrameChecksum(header);
        card.replace(0,128,header);
        card.replace(63*128,128,header);
        for(int block=1;block<=15;++block) {
            QByteArray directory(128,char(0));
            directory[0]=char(0xA0);
            setFrameChecksum(directory);
            card.replace(block*128,128,directory);
        }
        for(int sector=16;sector<=35;++sector) {
            QByteArray badSector(128,char(0));
            badSector[0]=badSector[1]=badSector[2]=badSector[3]=char(0xFF);
            setFrameChecksum(badSector);
            card.replace(sector*128,128,badSector);
        }
        QSaveFile file(path);
        if (!file.open(QIODevice::WriteOnly) || file.write(card) != card.size() || !file.commit()) {
            QMessageBox::critical(this, "Memory card error", "Could not create the 128 KiB memory card.");
            return;
        }
        cardPath_ = path;
        saveRamPath_.clear();
        saveSettings();
        statusBar()->showMessage("Created 128 KiB memory card: " + path);
    }

    void selectGame() {
        const QString path = QFileDialog::getOpenFileName(this, "Open PlayStation game image", {},
            "PlayStation images (*.cue *.bin *.iso *.chd *.pbp *.ccd *.toc *.m3u);;All files (*)");
        if (path.isEmpty()) return;
        QString launchPath=path;
        if(QFileInfo(path).suffix().compare("bin",Qt::CaseInsensitive)==0) {
            const QString cue=QFileInfo(path).dir().filePath(QFileInfo(path).completeBaseName()+".cue");
            if(QFileInfo::exists(cue)) launchPath=cue;
        }
        if (!core_.isLoaded()) {
            QMessageBox::information(this, "Select core first",
                                     "Select a compatible Libretro PlayStation core before opening a game.");
            return;
        }
        startGame(launchPath);
    }

    static bool isValidMemoryCard(const QByteArray &data) {
        if(data.size()!=128*1024||data[0]!='M'||data[1]!='C') return false;
        unsigned char checksum=0;
        for(int i=0;i<128;++i) checksum^=static_cast<unsigned char>(data[i]);
        return checksum==0;
    }

    bool prepareCardForGame(const QString &gamePath) {
        saveRamPath_.clear();
        if(cardPath_.isEmpty()||!QFileInfo::exists(cardPath_)) return true;
        QString base=QFileInfo(gamePath).completeBaseName();
        base.replace(QRegularExpression("[^A-Za-z0-9._-]"),"_");
        if(base.isEmpty()) base="game";
        saveRamPath_=QString::fromUtf8(g_savePath)+"/"+base+".srm";
        if(QFileInfo(cardPath_).absoluteFilePath()==QFileInfo(saveRamPath_).absoluteFilePath()) return true;
        QFile source(cardPath_);
        if(!source.open(QIODevice::ReadOnly)) {
            QMessageBox::warning(this,"Memory card","Could not read the selected memory card.");
            return false;
        }
        const QByteArray data=source.readAll();
        if(!isValidMemoryCard(data)) {
            QMessageBox::warning(this,"Memory card","The selected file is not a valid formatted 128 KiB PlayStation memory card.");
            return false;
        }
        QSaveFile target(saveRamPath_);
        if(!target.open(QIODevice::WriteOnly)||target.write(data)!=data.size()||!target.commit()) {
            QMessageBox::critical(this,"Memory card","Could not prepare the game's memory-card file.");
            return false;
        }
        return true;
    }

    void copyCardBack() {
        if(saveRamPath_.isEmpty()||cardPath_.isEmpty()) return;
        if(!QFileInfo::exists(saveRamPath_)) { saveRamPath_.clear(); return; }
        if(QFileInfo(cardPath_).absoluteFilePath()==QFileInfo(saveRamPath_).absoluteFilePath()) {
            saveRamPath_.clear();
            return;
        }
        QFile source(saveRamPath_);
        if(!source.open(QIODevice::ReadOnly)) return;
        const QByteArray data=source.readAll();
        if(!isValidMemoryCard(data)) {
            statusBar()->showMessage("Memory-card save is invalid; original card was preserved.",8000);
            saveRamPath_.clear();
            return;
        }
        QSaveFile target(cardPath_);
        if(!target.open(QIODevice::WriteOnly)||target.write(data)!=data.size()||!target.commit()) {
            statusBar()->showMessage("Could not update the selected memory card; original file was preserved.",8000);
            return;
        }
        saveRamPath_.clear();
    }

    bool startGame(const QString &path, const QString &corePath = QString()) {
        const bool keepDiscRam = discRamWorkspace_ &&
            QFileInfo(path).absolutePath() == QFileInfo(discRamWorkspace_->path()).absoluteFilePath();
        preserveDiscRamWorkspaceOnStop_ = keepDiscRam;
        stopGame();
        preserveDiscRamWorkspaceOnStop_ = false;
        if (!coreInitialized_ || !coreLoadGame_) return false;
        if(!prepareCardForGame(path)) return false;
        const QByteArray encodedPath = (corePath.isEmpty() ? path : corePath).toUtf8();
        retro_game_info info{};
        info.path = encodedPath.constData();
        info.data = nullptr;
        info.size = 0;
        info.meta = nullptr;
        if (!coreLoadGame_(&info)) {
            copyCardBack();
            QMessageBox::critical(this, "Game load failed",
                                  "The selected core could not load this image. Check the image format and BIOS.");
            return false;
        }
        gameLoaded_ = true;
        paused_ = false;
        gamePath_ = path;
        surface_->setGameTitle(QFileInfo(path).completeBaseName());
        QSettings recentSettings(configFilePath(), QSettings::IniFormat);
        QStringList recent = recentSettings.value("recentGames").toStringList();
        recent.removeAll(path);
        recent.prepend(path);
        while (recent.size() > 12) recent.removeLast();
        recentSettings.setValue("recentGames", recent);
        recentSettings.sync();
        if (stack_) stack_->setCurrentWidget(surface_);
        surface_->setGameActive(true);
        coreGetAvInfo_(&avInfo_);
        surface_->setAspectRatio(avInfo_.geometry.aspect_ratio > 0.5f ? avInfo_.geometry.aspect_ratio : 4.0 / 3.0);
        surface_->setScaleMode(videoScaleMode_);
        if (!(avInfo_.timing.fps > 1.0 && avInfo_.timing.fps < 1000.0))
            avInfo_.timing.fps = 60.0;
        startAudio(avInfo_.timing.sample_rate);
        framePeriodNs_=qMax<qint64>(1,qint64(1000000000.0/avInfo_.timing.fps));
        frameClock_.start();
        nextFrameNs_=framePeriodNs_;
        frameTimer_.setTimerType(Qt::PreciseTimer);
        frameTimer_.setInterval(1);
        frameTimer_.start();
        surface_->setFocus();
        statusBar()->showMessage("Running: " + QFileInfo(path).fileName());
        return true;
    }

    void startAudio(double sampleRate) {
        if (audioSink_) {
            audioSink_->stop();
            delete audioSink_;
            audioSink_ = nullptr;
            audioDevice_ = nullptr;
        }
        QAudioFormat format;
        format.setSampleRate(qBound(8000, int(sampleRate), 192000));
        format.setChannelCount(2);
        format.setSampleFormat(QAudioFormat::Int16);
        const QAudioDevice device = QMediaDevices::defaultAudioOutput();
        if (device.isNull()) {
            statusBar()->showMessage("Game running without an available audio output");
            return;
        }
        audioSink_ = new QAudioSink(device, format, this);
        audioSink_->setBufferSize(format.sampleRate() * 4 / 2);
        audioDevice_ = audioSink_->start();
    }

    QString defaultStatePath() const {
        const QString folder=folderPath("States");
        QDir().mkpath(folder);
        QString name=QFileInfo(gamePath_).completeBaseName();
        name.replace(QRegularExpression("[^A-Za-z0-9._-]"),"_");
        if(name.isEmpty()) name="game";
        return QDir(folder).filePath(name+".state");
    }

    void quickSaveState() {
        if (!gameLoaded_ || !coreSerializeSize_ || !coreSerialize_) {
            statusBar()->showMessage("Quick save unavailable: no running game or unsupported core.", 5000);
            return;
        }
        const size_t size = coreSerializeSize_();
        if (size == 0 || size > 256u * 1024u * 1024u) {
            QMessageBox::warning(this, "Quick save", "The core returned an invalid save-state size.");
            return;
        }
        QByteArray data(qsizetype(size), char(0));
        if (!coreSerialize_(data.data(), size)) {
            QMessageBox::critical(this, "Quick save", "The emulator could not serialize the current game.");
            return;
        }
        const QString path = defaultStatePath();
        QSaveFile file(path);
        if (!file.open(QIODevice::WriteOnly) || file.write(data) != data.size() || !file.commit()) {
            QMessageBox::critical(this, "Quick save", "Could not safely write the quick-save slot.");
            return;
        }
        statusBar()->showMessage("Quick save written: " + QFileInfo(path).fileName(), 5000);
    }

    void quickLoadState() {
        if (!gameLoaded_ || !coreUnserialize_) {
            statusBar()->showMessage("Quick load unavailable: no running game or unsupported core.", 5000);
            return;
        }
        const QString path = defaultStatePath();
        QFile file(path);
        if (!file.open(QIODevice::ReadOnly) || file.size() <= 0 || file.size() > 256ll * 1024ll * 1024ll) {
            QMessageBox::information(this, "Quick load", "No valid quick-save exists for this game yet.");
            return;
        }
        const QByteArray data = file.readAll();
        if (!coreUnserialize_(data.constData(), size_t(data.size()))) {
            QMessageBox::critical(this, "Quick load", "The core rejected this quick-save. It may belong to another core version.");
            return;
        }
        statusBar()->showMessage("Quick save loaded: " + QFileInfo(path).fileName(), 5000);
    }

    void saveState() {
        if(!gameLoaded_||!coreSerializeSize_||!coreSerialize_) { statusBar()->showMessage("No running game or save-state support",4000); return; }
        const size_t size=coreSerializeSize_();
        if(size==0||size>256u*1024u*1024u) { QMessageBox::warning(this,"Save state","The core returned an invalid state size."); return; }
        const QString path=QFileDialog::getSaveFileName(this,"Save emulator state",defaultStatePath(),"PlayStation save state (*.state)");
        if(path.isEmpty()) return;
        QByteArray data(qsizetype(size),char(0));
        if(!coreSerialize_(data.data(),size)) { QMessageBox::critical(this,"Save state","The core could not serialize the current state."); return; }
        QSaveFile file(path);
        if(!file.open(QIODevice::WriteOnly)||file.write(data)!=data.size()||!file.commit()) {
            QMessageBox::critical(this,"Save state","Could not write the state file."); return;
        }
        statusBar()->showMessage("State saved: "+QFileInfo(path).fileName(),5000);
    }

    void loadState() {
        if(!gameLoaded_||!coreUnserialize_) { statusBar()->showMessage("No running game or save-state support",4000); return; }
        const QString path=QFileDialog::getOpenFileName(this,"Load emulator state",QFileInfo(defaultStatePath()).absolutePath(),"PlayStation save state (*.state);;All files (*)");
        if(path.isEmpty()) return;
        QFile file(path);
        if(!file.open(QIODevice::ReadOnly)||file.size()<=0||file.size()>256ll*1024ll*1024ll) {
            QMessageBox::critical(this,"Load state","The state file is unreadable or too large."); return;
        }
        const QByteArray data=file.readAll();
        if(!coreUnserialize_(data.constData(),size_t(data.size()))) {
            QMessageBox::critical(this,"Load state","The loaded core rejected this state file. It may belong to another core or game."); return;
        }
        statusBar()->showMessage("State loaded: "+QFileInfo(path).fileName(),5000);
    }

    void toggleDiscTray() {
        if(!gameLoaded_||!diskControlAvailable_||!diskControl_.get_eject_state||!diskControl_.set_eject_state) {
            statusBar()->showMessage("The loaded core does not expose disc control",5000); return;
        }
        const bool eject=!diskControl_.get_eject_state();
        if(diskControl_.set_eject_state(eject)) statusBar()->showMessage(eject?"Disc ejected":"Disc inserted",4000);
    }

    void changeDisc(int delta) {
        if(!gameLoaded_||!diskControlAvailable_||!diskControl_.get_image_index||!diskControl_.get_num_images||!diskControl_.set_image_index||!diskControl_.set_eject_state) {
            statusBar()->showMessage("The loaded core does not expose multi-disc control",5000); return;
        }
        const unsigned count=diskControl_.get_num_images();
        const unsigned current=diskControl_.get_image_index();
        const int next=int(current)+delta;
        if(count<2||next<0||next>=int(count)) { statusBar()->showMessage("No disc at that index",3000); return; }
        if(!diskControl_.set_eject_state(true)) return;
        const bool changed=diskControl_.set_image_index(unsigned(next));
        const bool inserted=diskControl_.set_eject_state(false);
        if(changed&&inserted) statusBar()->showMessage(QString("Disc %1 of %2").arg(next+1).arg(count),5000);
    }

    void togglePause() {
        if(!gameLoaded_) return;
        paused_=!paused_;
        if(paused_) frameTimer_.stop(); else { nextFrameNs_=frameClock_.nsecsElapsed()+framePeriodNs_; frameTimer_.start(); }
        statusBar()->showMessage(paused_?"Emulation paused":"Emulation resumed",3000);
    }

    void takeScreenshot() {
        const QImage frame=surface_->currentFrame();
        if(frame.isNull()) { statusBar()->showMessage("No frame to capture",3000); return; }
        const QString path=QFileDialog::getSaveFileName(this,"Save screenshot",folderPath("Screenshots")+"/screenshot.png","PNG image (*.png)");
        if(path.isEmpty()) return;
        if(!frame.save(path,"PNG")) QMessageBox::critical(this,"Screenshot","Could not save the screenshot.");
        else statusBar()->showMessage("Screenshot saved: "+QFileInfo(path).fileName(),4000);
    }

    void showHomeWithoutStopping() {
        if (!gameLoaded_) { if (stack_ && home_) stack_->setCurrentWidget(home_); return; }
        paused_ = true;
        frameTimer_.stop();
        if (stack_ && home_) stack_->setCurrentWidget(home_);
        statusBar()->showMessage("Игра не закрыта. Нажми «Вернуться в игру», чтобы продолжить.", 6000);
    }

    void resumeGame() {
        if (!gameLoaded_) { statusBar()->showMessage("Сейчас нет запущенной игры.", 3000); return; }
        if (stack_ && surface_) stack_->setCurrentWidget(surface_);
        surface_->setGameActive(true);
        if (paused_) {
            paused_ = false;
            nextFrameNs_ = frameClock_.isValid() ? frameClock_.nsecsElapsed() + framePeriodNs_ : framePeriodNs_;
            frameTimer_.start();
        }
        surface_->setFocus();
        statusBar()->showMessage("Игра продолжена: " + QFileInfo(gamePath_).fileName(), 4000);
    }

    void stopGame() {
        frameTimer_.stop();
        paused_=false;
        if (gameLoaded_ && coreUnloadGame_) coreUnloadGame_();
        gameLoaded_ = false;
        if (surface_) surface_->setGameActive(false);
        if (audioSink_) {
            audioSink_->stop();
            delete audioSink_;
            audioSink_ = nullptr;
            audioDevice_ = nullptr;
        }
        copyCardBack();
        if (discRamWorkspace_ && !preserveDiscRamWorkspaceOnStop_) releaseDiscRamWorkspace();
        gamePath_.clear();
        if (surface_) surface_->setGameTitle(QString());
        if (stack_ && home_) stack_->setCurrentWidget(home_);
    }

protected:
    void resizeEvent(QResizeEvent *event) override {
        QMainWindow::resizeEvent(event);
        if (gameLoaded_ && stack_ && stack_->currentWidget() == surface_)
            resizePromptTimer_.start();
    }

    void keyPressEvent(QKeyEvent *event) override {
        if (!event->isAutoRepeat()) g_keys.insert(event->key());
        if (event->key() == Qt::Key_Escape && gameLoaded_) showHomeWithoutStopping();
        else if (event->key() == Qt::Key_F11) toggleFullscreen();
        QMainWindow::keyPressEvent(event);
    }

    bool eventFilter(QObject *watched,QEvent *event) override {
        if(watched==surface_ && event->type()==QEvent::KeyPress) {
            auto *k=static_cast<QKeyEvent*>(event); if(!k->isAutoRepeat()) g_keys.insert(k->key());
            if(k->key()==Qt::Key_Escape&&gameLoaded_) showHomeWithoutStopping(); return true;
        }
        if(watched==surface_ && event->type()==QEvent::KeyRelease) {
            auto *k=static_cast<QKeyEvent*>(event); if(!k->isAutoRepeat()) g_keys.remove(k->key()); return true;
        }
        return QMainWindow::eventFilter(watched,event);
    }

    void keyReleaseEvent(QKeyEvent *event) override {
        if (!event->isAutoRepeat()) g_keys.remove(event->key());
        QMainWindow::keyReleaseEvent(event);
    }

private:
    Q_DISABLE_COPY(RetroStationWindow)
};

namespace {
bool RETRO_CALLCONV environmentCallback(unsigned command, void *data) {
    return g_window ? g_window->environment(command, data) : false;
}
void RETRO_CALLCONV videoCallback(const void *data, unsigned width, unsigned height, size_t pitch) {
    if (g_window) g_window->presentFrame(data, width, height, pitch);
}
void RETRO_CALLCONV audioCallback(int16_t left, int16_t right) {
    const int16_t samples[2] = {left, right};
    if (g_window) g_window->pushAudio(samples, 1);
}
size_t RETRO_CALLCONV audioBatchCallback(const int16_t *data, size_t frames) {
    if (g_window) g_window->pushAudio(data, frames);
    return frames;
}
void RETRO_CALLCONV inputPollCallback() { if(g_window) g_window->pollGamepad(); }
int16_t RETRO_CALLCONV inputStateCallback(unsigned port, unsigned device, unsigned index, unsigned id) {
    Q_UNUSED(port);
    return g_window ? g_window->readInput(device, index, id) : 0;
}
}

int main(int argc, char *argv[]) {
    QApplication app(argc, argv);
    app.setStyleSheet(
        "QMessageBox{background-color:#0b1424;color:#edf4ff;}"
        "QMessageBox QLabel{color:#edf4ff;background:transparent;}"
        "QMessageBox QPushButton{color:#f5f8ff;background:#203d61;"
        "border:1px solid #547ba8;border-radius:5px;padding:7px 16px;min-width:90px;}"
        "QMessageBox QPushButton:hover{background:#315a86;}"
        "QMessageBox QPushButton:pressed{background:#142c49;}"
    );
    QCoreApplication::setApplicationName("RetroStation");
    RetroStationWindow window;
    if (QCoreApplication::arguments().contains("--smoke-test"))
        return window.smokeTestReady() ? 0 : 2;
    if(qEnvironmentVariableIsSet("RETROSTATION_LIVE") || window.startFullscreen()) window.showFullScreen();
    else window.show();
    return app.exec();
}
