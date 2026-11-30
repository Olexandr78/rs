#pragma once

#include <QString>
#include <QStringList>

class IEmulatorCore
{
public:
    virtual ~IEmulatorCore() = default;

    virtual QString name() const = 0;
    virtual QStringList supportedExtensions() const = 0;
    virtual bool isAvailable() const = 0;

    // The concrete backend will own its emulation thread and render into
    // a host-provided viewport. No emulator window may be created.
    virtual bool loadGame(const QString &path) = 0;
    virtual void pause() = 0;
    virtual void resume() = 0;
    virtual void stop() = 0;
};
