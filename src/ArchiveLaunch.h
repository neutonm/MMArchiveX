#pragma once

#include <QLocalServer>
#include <QLockFile>
#include <QStringList>
#include <memory>

class ArchiveLaunch final : public QObject {
    Q_OBJECT
public:
    static constexpr auto reuseSetting = "window/reuseForFiles";
    // Returns true when another window has accepted the paths.
    bool route(const QStringList &paths, bool reuse);
signals:
    void filesReceived(const QStringList &paths);
private:
    std::unique_ptr<QLockFile> registration_;
    QLocalServer server_;
};
