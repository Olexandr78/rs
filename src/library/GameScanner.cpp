#include "GameScanner.h"

#include <algorithm>

#include <QDir>
#include <QDirIterator>
#include <QFileInfo>
#include <QSet>

namespace
{
const QSet<QString> &supportedExtensions()
{
    static const QSet<QString> extensions = {
        "cue", "bin", "chd", "iso", "img", "pbp", "m3u",
        "cso", "elf", "mdf", "nrg"
    };
    return extensions;
}
}

bool GameScanner::isSupportedImage(const QString &filePath)
{
    return supportedExtensions().contains(
        QFileInfo(filePath).suffix().toLower());
}

QString GameScanner::displayName(const QString &filePath)
{
    QString name = QFileInfo(filePath).completeBaseName();
    name.replace('_', ' ');
    name.replace('-', ' ');
    return name.trimmed();
}

QVector<GameEntry> GameScanner::scan(const QStringList &roots) const
{
    QVector<GameEntry> games;
    QSet<QString> seen;

    for (const QString &root : roots) {
        const QFileInfo rootInfo(root);
        if (!rootInfo.exists() || !rootInfo.isDir())
            continue;

        QDirIterator it(root,
                        QDir::Files | QDir::Readable | QDir::NoDotAndDotDot,
                        QDirIterator::Subdirectories);

        while (it.hasNext()) {
            const QString path = it.next();
            if (!isSupportedImage(path))
                continue;

            // A BIN referenced by a same-named CUE is a track, not a second game.
            const QFileInfo candidate(path);
            if (candidate.suffix().compare("bin", Qt::CaseInsensitive) == 0) {
                const QString companionCue = candidate.dir().filePath(
                    candidate.completeBaseName() + ".cue");
                if (QFileInfo::exists(companionCue))
                    continue;
            }

            const QString normalized = QDir::cleanPath(
                QFileInfo(path).absoluteFilePath()).toCaseFolded();

            if (seen.contains(normalized))
                continue;

            seen.insert(normalized);

            const QFileInfo info(path);
            games.push_back({
                displayName(path),
                info.absoluteFilePath(),
                info.suffix().toLower(),
                info.size()
            });
        }
    }

    std::sort(games.begin(), games.end(),
              [](const GameEntry &a, const GameEntry &b) {
                  return a.title.toCaseFolded() < b.title.toCaseFolded();
              });

    return games;
}
