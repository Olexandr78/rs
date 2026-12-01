#pragma once
#include <QStringList>

class DiscDriveManager
{
public:
    // Returns physical optical-drive device paths, whether or not a disc is mounted.
    QStringList opticalDriveDevices() const;
};
