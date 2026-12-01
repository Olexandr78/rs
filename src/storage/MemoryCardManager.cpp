#include "MemoryCardManager.h"
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QRegularExpression>
#include <QStandardPaths>

QString MemoryCardManager::cardsDirectory() const {
    const QString path = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation) + "/memory-cards";
    QDir().mkpath(path);
    return path;
}
QStringList MemoryCardManager::cards() const {
    return QDir(cardsDirectory()).entryList({"*.mc"}, QDir::Files, QDir::Name);
}
QString MemoryCardManager::createCard(const QString &name) {
    QString safe = name.trimmed();
    safe.replace(QRegularExpression("[^A-Za-z0-9 _-]"), "_");
    if (safe.isEmpty()) safe = "Memory Card";
    QString path = cardsDirectory() + "/" + safe + ".mc";
    int suffix = 2;
    while (QFileInfo::exists(path))
        path = cardsDirectory() + "/" + safe + " (" + QString::number(suffix++) + ").mc";

    // Raw PS1 memory card image: 16 sectors x 8 KiB = 128 KiB.
    QByteArray image(static_cast<qsizetype>(CardSize), '\0');
    image[0] = 'M'; image[1] = 'C';
    image[8] = '1';
    image[127] = static_cast<char>(0x0e);
    QFile file(path);
    if (!file.open(QIODevice::WriteOnly)) return {};
    if (file.write(image) != image.size()) {
        file.close(); QFile::remove(path); return {};
    }
    return path;
}
bool MemoryCardManager::isValidCard(const QString &path) const {
    QFile file(path);
    return file.open(QIODevice::ReadOnly) && file.size() == CardSize && file.read(2) == "MC";
}