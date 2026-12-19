#pragma once
#include <QString>
#include <QDateTime>
#include <QStringList>
#include <QHash>

namespace mmqt {
enum class Operation { Version, List, Add, Extract, Remove, Rename, BatchRename, Create, Compare, Merge, Restore, Optimize, Transfer, Duplicate, RepairDirectoryOrder };
struct Request {
    Operation operation = Operation::List;
    QString archive;
    QStringList files;
    QString destination;
    bool backup = true;
    QString archiveType;
    qint64 expectedSize = -1;
    QDateTime expectedModified;
    QString replacementName;
    int paletteId = -1;
    QString backupDirectory;
    int backupLimit = 0;
    QString sourceArchive;
    qint64 sourceSize = -1;
    QDateTime sourceModified;
    bool cut = false;
    bool preserveStored = false;
    bool autoSortDirectory = true;
};
struct ResourceStats { qint64 stored = -1; qint64 expanded = -1; };
struct Result {
    bool ok = false;
    QString error;
    QStringList entries;
    QString message;
    QHash<QString,QString> extensions;
    QHash<QString,ResourceStats> stats;
    bool sourceRemoved = false;
    QStringList sourceEntries;
    QHash<QString,QString> sourceExtensions;
    QHash<QString,ResourceStats> sourceStats;
};
class ArchiveBackend {
public:
    virtual ~ArchiveBackend() = default;
    // Blocking worker API: never call from the GUI thread.
    virtual Result execute(const Request &request) const = 0;
};
}
