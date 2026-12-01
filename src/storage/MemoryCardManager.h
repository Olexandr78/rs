#pragma once
#include <QString>
#include <QStringList>
class MemoryCardManager {
public:
    static constexpr qint64 CardSize = 128 * 1024;
    QString cardsDirectory() const;
    QStringList cards() const;
    QString createCard(const QString &name);
    bool isValidCard(const QString &path) const;
};