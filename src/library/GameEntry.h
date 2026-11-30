#pragma once

#include <QString>

struct GameEntry
{
    QString title;
    QString filePath;
    QString extension;
    qint64 fileSize = 0;
};
