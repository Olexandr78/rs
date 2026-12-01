#include "DiscDriveManager.h"

#include <QDir>
#include <string>

#ifdef Q_OS_WIN
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#endif

QStringList DiscDriveManager::opticalDriveDevices() const
{
    QStringList result;
#ifdef Q_OS_WIN
    const DWORD mask = GetLogicalDrives();
    if (mask == 0)
        return result;

    for (int i = 0; i < 26; ++i) {
        if ((mask & (1u << i)) == 0)
            continue;
        const QString root = QString("%1:/").arg(QChar(static_cast<ushort>('A' + i)));
        const std::wstring nativePath = root.toStdWString();
        if (GetDriveTypeW(nativePath.c_str()) == DRIVE_CDROM)
            result.append(root);
    }
#else
    // Enumerate device nodes rather than mounted volumes: an empty drive
    // is still a real optical drive and must be visible in the UI.
    const QStringList devices = QDir("/dev").entryList(
        {"sr*"}, QDir::System | QDir::NoDotAndDotDot, QDir::Name);
    for (const QString &device : devices)
        result.append("/dev/" + device);
#endif
    return result;
}
