#pragma once
#include <QStorageInfo>
#include <QVector>
class DiscDriveManager {
public:
    QVector<QStorageInfo> opticalDrives() const;
};