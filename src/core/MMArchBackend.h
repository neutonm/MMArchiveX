#pragma once
#include "ArchiveBackend.h"
#include <QByteArray>
#include <atomic>
#include <memory>
namespace mmqt {
class MMArchBackend final : public ArchiveBackend {
public:
    explicit MMArchBackend(QString executable, std::shared_ptr<std::atomic_bool> cancel = {});
    static QString resolveExecutable(const QString &configured, const QString &applicationDir);
    static QStringList backupFiles(const QString &archive,const QString &directory);
    Result execute(const Request &request) const override;
    static QStringList parseListing(const QByteArray &output);
    static bool safeName(const QString &name);
private:
    struct CommandResult { bool ok; QByteArray output; QString error; };
    CommandResult run(const QStringList &arguments) const;
    Result duplicate(const Request &request) const;
    Result create(const Request &request) const;
    Result list(const QString &archive) const;
    Result repairDirectoryOrder(const Request &request) const;
    Result commitStaged(const Request &request, const QString &work, qint64 originalSize,
                        const QDateTime &originalModified, Result result) const;
    Result modify(const Request &request, bool textureCut = false) const;
    Result extract(const Request &request) const;
    Result restore(const Request &request) const;
    bool cancelled() const {return cancel_ && cancel_->load();}
    QString executable_;
    std::shared_ptr<std::atomic_bool> cancel_;
};
}
