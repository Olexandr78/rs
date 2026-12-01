#include "DiscDriveManager.h"
QVector<QStorageInfo> DiscDriveManager::opticalDrives() const {
    QVector<QStorageInfo> result;
    for (const QStorageInfo &volume : QStorageInfo::mountedVolumes()) {
        if (!volume.isValid() || !volume.isReady()) continue;
        const QString root = volume.rootPath();
#ifdef Q_OS_WIN
        // Drive roots are exposed by Qt, but Qt does not identify media type.
        // Keep removable roots visible as candidates; the OS/backend must verify CD-ROM type.
        if (root.size() >= 2 && root.at(1) == QLatin1Char(':') && volume.isReady())
            result.push_back(volume);
#else
        if (root.startsWith("/media/") || root.startsWith("/run/media/")
            || root == "/mnt/cdrom" || root == "/cdrom" || root == "/media/cdrom")
            result.push_back(volume);
#endif
    }
    return result;
}