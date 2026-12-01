#include "DiscDriveManager.h"

#ifdef Q_OS_WIN
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#endif

QVector<QStorageInfo> DiscDriveManager::opticalDrives() const {
    QVector<QStorageInfo> result;
    for (const QStorageInfo &volume : QStorageInfo::mountedVolumes()) {
        if (!volume.isValid() || !volume.isReady()) continue;
        const QString root = volume.rootPath();
#ifdef Q_OS_WIN
        const QString driveRoot = root.left(3);
        if (driveRoot.size() == 3
            && GetDriveTypeW(reinterpret_cast<LPCWSTR>(driveRoot.utf16())) == DRIVE_CDROM)
            result.push_back(volume);
#else
        if (root.startsWith("/media/") || root.startsWith("/run/media/")
            || root == "/mnt/cdrom" || root == "/cdrom" || root == "/media/cdrom")
            result.push_back(volume);
#endif
    }
    return result;
}