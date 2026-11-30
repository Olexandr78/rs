#pragma once

#include "GameEntry.h"

#include <QStringList>
#include <QVector>

class GameScanner
{
public:
    QVector<GameEntry> scan(const QStringList &roots) const;

    static bool isSupportedImage(const QString &filePath);
    static QString displayName(const QString &filePath);
};
