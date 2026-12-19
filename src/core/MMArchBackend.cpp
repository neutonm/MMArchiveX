#include "MMArchBackend.h"
#include "LodReader.h"
#include "SndReader.h"
#include "TextureTransfer.h"
#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QLockFile>
#include <QProcess>
#include <QStandardPaths>
#include <QSaveFile>
#include <QSet>
#include <QTemporaryDir>
#include <QUuid>
#include <utility>
#include <QStorageInfo>
#include <QCryptographicHash>
#include <QRegularExpression>
#include <algorithm>

namespace mmqt {
namespace {
Result failure(const QString &error) { return {false, error, {}, {}}; }
Result success(const QString &message = {}, const QStringList &entries = {}) { return {true, {}, entries, message}; }
QString backupBase(const QString &archive,const QString &directory) {
    if(directory.isEmpty())return archive;
    const auto key=QString::fromLatin1(QCryptographicHash::hash(QFileInfo(archive).absoluteFilePath().toUtf8(),QCryptographicHash::Sha256).toHex());
    return QDir(directory).filePath(key+"/"+QFileInfo(archive).fileName());
}
QString uniqueBackup(const QString &archive,const QString &directory) {
    return backupBase(archive,directory) + "." + QDateTime::currentDateTimeUtc().toString("yyyyMMdd-HHmmss-zzz") + "-" + QUuid::createUuid().toString(QUuid::WithoutBraces).left(8) + ".bak";
}
LodIndex storedIndex(const QString &path) {
    const auto ext=QFileInfo(path).suffix().toLower();
    return ext=="snd"?readSndIndex(path):ext=="vid"?readVidIndex(path):readLodIndex(path);
}
struct StoredSignature {
    QString name; qint64 size=0, expanded=0; QByteArray hash, directoryFields;
    bool operator==(const StoredSignature &b) const {return name==b.name&&size==b.size&&expanded==b.expanded&&hash==b.hash&&directoryFields==b.directoryFields;}
};
using StoredMap=QHash<QString,StoredSignature>;
bool signatures(const QString &path,StoredMap &out,const std::shared_ptr<std::atomic_bool> &cancel,QString &error) {
    const auto index=storedIndex(path);if(!index.error.isEmpty()){error=index.error;return false;}
    QFile file(path);if(!file.open(QIODevice::ReadOnly)){error=file.errorString();return false;}
    for(const auto &entry:index.entries){
        if(!file.seek(entry.offset)){error="Cannot seek resource: "+entry.name;return false;}
        QCryptographicHash hash(QCryptographicHash::Sha256);qint64 remaining=entry.size;
        while(remaining>0){if(cancel&&cancel->load()){error="Operation cancelled.";return false;}const auto chunk=file.read(qMin(remaining,qint64(1024*1024)));if(chunk.isEmpty()){error="Cannot read resource: "+entry.name;return false;}hash.addData(chunk);remaining-=chunk.size();}
        out.insert(entry.name.toCaseFolded(),{entry.name,entry.size,entry.unpackedSize,hash.result(),entry.directoryFields});
    }
    return true;
}
bool sameStored(const StoredMap &expected,const QString &path,const std::shared_ptr<std::atomic_bool> &cancel,QString &error){
    StoredMap actual;if(!signatures(path,actual,cancel,error))return false;
    if(expected!=actual){error="Stored resource bytes, names or compression sizes changed. Original archive preserved.";return false;}return true;
}
bool publish(const QString &source, const QString &destination, QString &error,
             const std::shared_ptr<std::atomic_bool> &cancel, qint64 expectedSize, const QDateTime &expectedModified) {
    QFile input(source);
    QSaveFile output(destination);
    output.setDirectWriteFallback(false);
    if (!input.open(QIODevice::ReadOnly)) { error = input.errorString(); return false; }
    if (!output.open(QIODevice::WriteOnly)) { error = output.errorString(); return false; }
    if (!output.setPermissions(input.permissions())) { error = output.errorString(); return false; }
    while (!input.atEnd()) {
        if(cancel && cancel->load()) {error="Operation cancelled before commit.";output.cancelWriting();return false;}
        const QByteArray data = input.read(1024 * 1024);
        if (data.isEmpty() || output.write(data) != data.size()) {
            error = data.isEmpty() ? input.errorString() : output.errorString();
            output.cancelWriting(); return false;
        }
    }
    // A large staged copy can take seconds on SD cards. Recheck both the
    // cancellation token and the live destination immediately before commit.
    const QFileInfo live(destination);
    if ((cancel && cancel->load()) || live.isSymLink() || live.size()!=expectedSize || live.lastModified()!=expectedModified) {
        error="Operation cancelled or archive changed during publication; original untouched.";output.cancelWriting();return false;
    }
    if (!output.commit()) { error = output.errorString(); return false; }
    return true;
}
}
MMArchBackend::MMArchBackend(QString executable,std::shared_ptr<std::atomic_bool> cancel) : executable_(std::move(executable)),cancel_(std::move(cancel)) {}
QString MMArchBackend::resolveExecutable(const QString &configured, const QString &applicationDir) {
    const QFileInfo custom(configured);
    if (!configured.isEmpty() && custom.isAbsolute() && custom.isFile() && custom.isExecutable())
        return configured;
    // Resolve the package location on every launch: AppImage mounts are temporary.
    const auto bundled = QStandardPaths::findExecutable("mmarch", {applicationDir});
    return bundled.isEmpty() ? QStandardPaths::findExecutable("mmarch") : bundled;
}

QStringList MMArchBackend::backupFiles(const QString &archive,const QString &directory){
    const QFileInfo base(backupBase(archive,directory));QStringList out;const QRegularExpression pattern("^"+QRegularExpression::escape(base.fileName())+R"(\.\d{8}-\d{6}-\d{3}-[0-9a-fA-F]{8}\.bak$)");
    for(const auto &file:QDir(base.absolutePath()).entryInfoList(QDir::Files|QDir::NoSymLinks,QDir::Name|QDir::Reversed))if(pattern.match(file.fileName()).hasMatch())out<<file.absoluteFilePath();return out;
}

MMArchBackend::CommandResult MMArchBackend::run(const QStringList &args) const {
    if(cancelled())return {false,{},"Operation cancelled."};
    if (executable_.isEmpty()) return {false, {}, "Choose the mmarch executable in Preferences to use this operation."};
    QProcess process;
    process.setProgram(executable_);
    process.setArguments(args);
    process.start();
    if (!process.waitForStarted(10000)) return {false, {}, process.errorString()};
    // This executes in a worker thread, not the UI thread. QProcess drains both channels.
    while(process.state()!=QProcess::NotRunning){if(cancelled()){process.kill();process.waitForFinished(3000);return {false,{},"Operation cancelled."};}process.waitForFinished(100);}

    const auto out = process.readAllStandardOutput();
    const auto err = QString::fromUtf8(process.readAllStandardError()).trimmed();
    if (process.exitStatus() != QProcess::NormalExit || process.exitCode() != 0 || !err.isEmpty()) {
        return {false, out, QString("mmarch %1 failed (exit %2).\n%3\n%4").arg(args.value(0)).arg(process.exitCode()).arg(err, QString::fromUtf8(out).left(4000)).trimmed()};
    }
    return {true, out, {}};
}
QStringList MMArchBackend::parseListing(const QByteArray &output) {
    QString text = QString::fromUtf8(output);
    text.replace("\r\n", "\n");
    return text.split('\n', Qt::SkipEmptyParts);
}
bool MMArchBackend::safeName(const QString &name) {
    if (name.isEmpty() || name == "." || name == ".." || name.startsWith('-') || name.contains('/') || name.contains('\\') || name.contains('*') || name.contains('?') || name.contains(':')) return false;
    for (QChar c : name) if (c.unicode() < 32 || c.unicode() == 127) return false;
    return true;
}
Result MMArchBackend::list(const QString &archive) const {
    if (isSpecialArchive(archive)) {
        const auto index=readLodIndex(archive);
        if (!index.error.isEmpty()) return failure(index.error);
        QStringList names; for (const auto &entry : index.entries) names << entry.name;
        return success({},names);
    }
    const auto r = run({"list", archive});
    if (!r.ok) return failure(r.error);
    return success({}, parseListing(r.output));
}
Result MMArchBackend::execute(const Request &r) const {
    if(cancelled())return failure("Operation cancelled.");
    if (r.operation == Operation::Version) {
        const auto cmd = run({"--version"});
        return cmd.ok ? success(QString::fromUtf8(cmd.output).trimmed()) : failure(cmd.error);
    }
    if (r.operation == Operation::Create) return create(r);
    const QFileInfo info(r.archive);
    if (!info.isFile() || !info.isReadable() || r.archive.contains('*')) return failure("Archive is not a readable regular file or contains a wildcard.");
    switch (r.operation) {
    case Operation::List: return list(r.archive);
    case Operation::RepairDirectoryOrder: return repairDirectoryOrder(r);
    case Operation::Duplicate: return duplicate(r);
    case Operation::Compare: {
        if (r.files.size() != 1 || !QFileInfo(r.files.first()).isFile() || r.files.first().contains('*')) return failure("Select a readable second archive.");
        if (isSpecialArchive(r.archive) || isSpecialArchive(r.files.first())) {
            StoredMap first, second;
            QString error;
            if (!signatures(r.archive, first, cancel_, error) || !signatures(r.files.first(), second, cancel_, error))
                return failure(error);
            QStringList differences;
            for (auto it = first.cbegin(); it != first.cend(); ++it) {
                const auto other = second.constFind(it.key());
                if (other == second.cend()) differences << "Only in first: " + it->name;
                else if (!(it.value() == other.value())) differences << "Changed: " + it->name;
            }
            for (auto it = second.cbegin(); it != second.cend(); ++it)
                if (!first.contains(it.key())) differences << "Only in second: " + it->name;
            differences.sort(Qt::CaseInsensitive);
            return success(differences.isEmpty() ? QString("Stored resources are identical.") : differences.join('\n'));
        }
        const auto cmd = run({"compare", r.archive, r.files.first()});
        return cmd.ok ? success(QString::fromUtf8(cmd.output)) : failure(cmd.error);
    }
    case Operation::Extract: return extract(r);
    case Operation::Restore: return restore(r);
    case Operation::Add: case Operation::Remove: case Operation::Rename: case Operation::BatchRename: case Operation::Merge: case Operation::Optimize: return modify(r);
    case Operation::Transfer: {
        // Commit the destination first. A failed source deletion leaves two copies,
        // never zero. Each archive change is individually atomic; backups follow the request.
        auto result=modify(r);if(!result.ok||!r.cut)return result;
        Request deletion{Operation::Remove,r.sourceArchive,r.files,{},r.backup};
        deletion.expectedSize=r.sourceSize;deletion.expectedModified=r.sourceModified;deletion.backupDirectory=r.backupDirectory;deletion.backupLimit=r.backupLimit;deletion.preserveStored=true;
        deletion.autoSortDirectory = r.autoSortDirectory;
        const auto removed=modify(deletion, isSpecialArchive(r.archive) || isSpecialArchive(r.sourceArchive));
        result.sourceRemoved=removed.ok;
        if(!removed.ok)result.message+="\nCopied successfully, but source was not deleted: "+removed.error;
        else {result.sourceEntries=removed.entries;result.sourceExtensions=resourceExtensions(r.sourceArchive);result.sourceStats=resourceStats(r.sourceArchive);result.message+="\nSource resources removed after successful copy. "+removed.message;}
        return result;
    }
    default: return failure("Unknown operation.");
    }
}
Result MMArchBackend::duplicate(const Request &r) const {
    const QFileInfo source(r.archive), target(r.destination);
    if(r.destination.isEmpty() || r.destination.contains('*') || !target.dir().exists() || target.exists() || target.isSymLink() ||
       target.suffix().compare(source.suffix(),Qt::CaseInsensitive)!=0)
        return failure("Choose a new archive filename with the original extension.");
    QLockFile lock(target.absoluteFilePath()+".mmarchiveqt.lock");
    if(!lock.tryLock(0))return failure("Cannot lock destination archive path.");
    const auto size=source.size();const auto modified=source.lastModified();
    if(r.expectedSize>=0&&(r.expectedSize!=size||r.expectedModified!=modified))return failure("Source archive changed before duplication.");
    const QStorageInfo storage(target.absolutePath());
    if(storage.isValid()&&storage.isReady()&&storage.bytesAvailable()>=0&&storage.bytesAvailable()<size)return failure("Insufficient disk space for duplicate.");
    QTemporaryDir stage(target.absolutePath()+"/.mmarchivex-duplicate-XXXXXX");
    if(!stage.isValid())return failure("Cannot create duplicate staging directory.");
    const auto staged=stage.filePath(target.fileName());
    QFile in(r.archive),out(staged);
    if(!in.open(QIODevice::ReadOnly)||!out.open(QIODevice::WriteOnly|QIODevice::NewOnly))return failure("Cannot open source or stage duplicate.");
    QCryptographicHash expected(QCryptographicHash::Sha256);
    while(!in.atEnd()){
        if(cancelled())return failure("Duplication cancelled.");
        const auto bytes=in.read(1024*1024);
        if(bytes.isEmpty()||out.write(bytes)!=bytes.size())return failure("Cannot copy archive bytes.");
        expected.addData(bytes);
    }
    if(!out.flush())return failure("Cannot flush duplicate.");out.close();in.close();
    QFile check(staged);QCryptographicHash actual(QCryptographicHash::Sha256);
    if(!check.open(QIODevice::ReadOnly))return failure("Cannot verify duplicate.");
    while(!check.atEnd()) {if(cancelled())return failure("Duplication cancelled.");const auto bytes=check.read(1024*1024);if(bytes.isEmpty())return failure("Cannot read duplicate.");actual.addData(bytes);}
    check.close();if(expected.result()!=actual.result()||QFileInfo(staged).size()!=size)return failure("Duplicate checksum mismatch.");
    const auto listing=list(staged);if(!listing.ok)return failure("Cannot validate duplicate: "+listing.error);
    const QFileInfo live(r.archive),dest(r.destination);
    if(cancelled()||live.size()!=size||live.lastModified()!=modified||dest.exists()||dest.isSymLink())return failure("Source changed, destination exists, or duplication cancelled.");
    if(!QFile::rename(staged,r.destination))return failure("Cannot publish duplicate (destination may already exist).");
    return success("Archive duplicated: "+r.destination,listing.entries);
}
Result MMArchBackend::create(const Request &r) const {
    const QFileInfo target(r.archive);
    const QString ext = target.suffix().toLower();
    const QString type = r.archiveType;
    const QSet<QString> lodTypes{"h3lod", "mmbitmapslod", "mmiconslod", "mmspriteslod", "mm8loclod", "mm78gameslod", "mm6gameslod", "mm78save", "mm6save"};
    const bool valid = (lodTypes.contains(type) && ext == "lod") ||
        (type == "h3lod" && ext == "pac") ||
        (type == "mm78save" && (ext == "mm7" || ext == "dod")) || (type == "mm6save" && ext == "mm6") ||
        ((type == "h3snd" || type == "mmsnd") && ext == "snd") ||
        ((type == "h3mm78vid" || type == "mm6vid") && ext == "vid");
    if (!valid || !safeName(target.fileName()) || r.archive.contains('*')) return failure("Invalid archive type or filename extension.");
    QLockFile lock(r.archive + ".mmarchiveqt.lock");
    if (!lock.tryLock(0)) return failure("Cannot lock new archive path.");
    if (target.exists() || target.isSymLink()) return failure("Destination already exists. Choose a new filename.");
    QTemporaryDir stage(target.absolutePath() + "/.mmarchivex-XXXXXX");
    if (!stage.isValid()) return failure("Cannot create archive staging directory.");
    const auto cmd = run({"create", target.fileName(), type, stage.path()});
    if (!cmd.ok) return failure(cmd.error);
    const auto work = stage.filePath(target.fileName());
    const auto check = list(work);
    if (!check.ok || !check.entries.isEmpty()) return failure("New empty archive could not be verified: " + check.error);
    // Same filesystem, no overwrite. QFile::rename refuses an existing target.
    if(cancelled())return failure("Operation cancelled; no archive created.");
    if (!QFile::rename(work, r.archive)) return failure("Cannot publish new archive (destination may already exist).");
    return success("Created " + r.archive, check.entries);
}
static QString writeSortedDirectory(const QString &work, const LodDirectoryOrder &order) {
    QFile file(work);
    if (!file.open(QIODevice::ReadWrite) || !file.seek(order.offset) || file.read(order.original.size()) != order.original)
        return "Cannot verify the staged directory.";
    if (!file.seek(order.offset) || file.write(order.sorted) != order.sorted.size() || !file.flush())
        return "Cannot write the sorted directory.";
    return {};
}

Result MMArchBackend::repairDirectoryOrder(const Request &r) const {
    QLockFile lock(r.archive + ".mmarchiveqt.lock");
    if (!lock.tryLock(0)) return failure("Cannot lock archive for directory repair.");
    const QFileInfo source(r.archive);
    if (source.isSymLink() || !source.isWritable() || source.suffix().compare("lod", Qt::CaseInsensitive) != 0)
        return failure("Directory repair requires a writable LOD.");
    const auto size = source.size();
    const auto modified = source.lastModified();
    if (r.expectedSize >= 0 && (r.expectedSize != size || r.expectedModified != modified))
        return failure("Archive changed before directory repair.");

    LodDirectoryOrder order;
    const auto index = readLodIndex(r.archive, &order);
    if (!index.error.isEmpty()) return failure(index.error);
    if (order.original == order.sorted) {
        auto result = list(r.archive);
        if (result.ok) result.message = "Directory already sorted.";
        return result;
    }

    QTemporaryDir stage(source.absolutePath() + "/.mmarchivex-XXXXXX");
    const auto work = stage.filePath(source.fileName());
    if (!stage.isValid() || !QFile::copy(r.archive, work)) return failure("Cannot stage archive for directory repair.");
    const auto error = writeSortedDirectory(work, order);
    if (!error.isEmpty()) return failure(error);
    auto result = list(work);
    if (!result.ok) return result;
    result.message = QString("Repaired directory order for %1 entries.").arg(index.entries.size());
    result = commitStaged(r, work, size, modified, result);
    if (result.ok) {
        const auto reloaded = list(r.archive);
        if (reloaded.ok) result.entries = reloaded.entries;
        else result.message += "\nCould not reload the repaired archive: " + reloaded.error;
    }
    return result;
}

Result MMArchBackend::modify(const Request &r, bool textureCut) const {
    const bool textureTransfer = r.operation == Operation::Transfer && (isSpecialArchive(r.archive) || isSpecialArchive(r.sourceArchive));
    const bool textureRemove = r.operation == Operation::Remove && (isSpecialArchive(r.archive) || textureCut);
    if (isSpecialArchive(r.archive) && !textureTransfer && !textureRemove)
        return failure("This archive supports resource transfers and deletion.");
    const QFileInfo original(r.archive);
    if (original.isSymLink() || !original.isWritable()) return failure("Archive is read-only or a symbolic link.");
    const auto originalSize = original.size();
    const auto originalModified = original.lastModified();
    if (r.expectedSize >= 0 && (originalSize != r.expectedSize || originalModified != r.expectedModified)) return failure("Archive changed since export.");
    QLockFile lock(r.archive + ".mmarchiveqt.lock");
    if (!lock.tryLock(0)) return failure("Cannot lock archive. Another editor may be using it, or the directory is not writable.");
    const QStorageInfo storage(original.absolutePath());
    qint64 minimum=originalSize*2; // staging copy + atomic publish (minimum estimate)
    if((r.backup||r.operation==Operation::Merge||r.operation==Operation::BatchRename)&&r.backupDirectory.isEmpty())minimum+=originalSize;
    if(r.operation==Operation::Add||r.operation==Operation::Merge)for(const auto &p:r.files)minimum+=QFileInfo(p).size()*2;
    if(r.operation==Operation::Transfer)minimum+=QFileInfo(r.sourceArchive).size()*2;
    if(storage.isValid()&&storage.isReady()&&storage.bytesAvailable()>=0&&storage.bytesAvailable()<minimum)return failure(QString("Insufficient disk space for staging and atomic publication. Estimated minimum: %1 MiB; available: %2 MiB.").arg(double(minimum)/1048576,0,'f',1).arg(double(storage.bytesAvailable())/1048576,0,'f',1));
    const auto before = list(r.archive);
    if (!before.ok) return before;
    QTemporaryDir stage(original.absolutePath() + "/.mmarchivex-XXXXXX");
    if (!stage.isValid()) return failure("Cannot create a temporary directory beside the archive.");
    // Keep the real extension and basename: mmarch chooses formats using extensions.
    const QString work = stage.filePath(original.fileName());
    if (!QFile::copy(r.archive, work)) return failure("Cannot copy archive to staging directory (check free disk space).");
    if (r.files.isEmpty()&&r.operation!=Operation::Optimize) return failure("No resources selected.");
    if (textureTransfer || textureRemove) {
        const QString source = textureTransfer ? r.sourceArchive : QString();
        QFileInfo input(source);
        if (textureTransfer && (!input.isFile() || !input.isReadable() || input.isSymLink() ||
            input.canonicalFilePath() == original.canonicalFilePath() || input.size() != r.sourceSize ||
            input.lastModified() != r.sourceModified)) return failure("Source changed or is the same archive. Copy again.");
        StoredMap expected, available;
        QString error;
        if (!signatures(r.archive, expected, cancel_, error) ||
            (textureTransfer && !signatures(source, available, cancel_, error))) return failure(error);
        for (const auto &name : r.files) {
            if (!safeName(name)) return failure("Unsafe resource name: " + name);
            const auto key = name.toCaseFolded();
            if (textureRemove) expected.remove(key);
            else if (available.contains(key)) expected.insert(key, available.value(key));
            else return failure("Resource missing from source: " + name);
        }
        QList<ConvertedTexture> converted;
        error = writeTextureTransfer(work, r.archive, source, r.files, converted, cancel_);
        if (!error.isEmpty()) return failure(error);
        for (const auto &texture : converted) {
            const auto &e = texture.entry;
            expected.insert(e.name.toCaseFolded(), {e.name, e.size, e.unpackedSize, texture.hash, e.directoryFields});
        }
        if (!sameStored(expected, work, cancel_, error)) return failure(error);
        const auto after = list(work);
        if (!after.ok) return after;
        if (textureTransfer) {
            input.refresh();
            if (input.size() != r.sourceSize || input.lastModified() != r.sourceModified)
                return failure("Source archive changed during transfer.");
        }
        return commitStaged(r, work, originalSize, originalModified, success("Archive updated.", after.entries));
    }
    QStringList args;
    QSet<QString> batchExpected;
    QStringList mergeEntries;
    QFileInfo mergeSource;
    qint64 mergeSize=-1; QDateTime mergeModified;
    StoredMap expectedStored; bool verifyStored=r.operation==Operation::Optimize||r.operation==Operation::Transfer||r.preserveStored; QString signatureError;
    if(verifyStored&&!signatures(r.archive,expectedStored,cancel_,signatureError))return failure("Cannot verify stored data: "+signatureError);
    if(r.operation==Operation::Optimize){args={"optimize",work};}
    else if(r.operation==Operation::Transfer){
        mergeSource=QFileInfo(r.sourceArchive);mergeSize=r.sourceSize;mergeModified=r.sourceModified;
        if(!mergeSource.isFile()||!mergeSource.isReadable()||mergeSource.isSymLink()||r.sourceArchive.contains('*')||mergeSource.canonicalFilePath()==original.canonicalFilePath()||isSpecialArchive(r.sourceArchive)||mergeSource.size()!=mergeSize||mergeSource.lastModified()!=mergeModified)return failure("Source archive changed, is unsupported, or is the same archive. Copy again.");
        const auto a=storedIndex(r.archive),b=storedIndex(r.sourceArchive);
        if(!a.error.isEmpty()||!b.error.isEmpty()||a.kind.isEmpty()||a.kind!=b.kind||a.nameSize!=b.nameSize||archiveTypeName(r.archive)!=archiveTypeName(r.sourceArchive))return failure("Archive layouts are incompatible for raw transfer. Export/import manually to convert formats.");
        // Compare file header versions for LODs whose raw wrapper differs by game.
        if((a.kind.startsWith("maps")||a.kind.startsWith("games"))&&archiveTypeName(r.archive).contains("layout"))return failure("Cannot distinguish MM6 from MM7/8 map wrappers safely. Export/import manually.");
        StoredMap sourceStored;if(!signatures(r.sourceArchive,sourceStored,cancel_,signatureError))return failure(signatureError);
        QSet<QString> selected;for(const auto &name:r.files){if(!safeName(name)||name.contains('[')||name.contains(']'))return failure("Unsafe transfer name: "+name);const auto key=name.toCaseFolded();if(!sourceStored.contains(key))return failure("Source resource no longer exists: "+name);selected.insert(key);expectedStored.insert(key,sourceStored.value(key));}
        if(!QDir(stage.path()).mkdir("transfer-source"))return failure("Cannot stage source.");
        const auto snapshot=stage.filePath("transfer-source/"+mergeSource.fileName());
        if(!QFile::copy(r.sourceArchive,snapshot))return failure("Cannot copy source archive; check disk space.");
        mergeSource.refresh();if(mergeSource.size()!=mergeSize||mergeSource.lastModified()!=mergeModified||!sameStored(sourceStored,snapshot,cancel_,signatureError))return failure("Source snapshot could not be verified: "+signatureError);
        QStringList unwanted;for(auto it=sourceStored.begin();it!=sourceStored.end();){if(!selected.contains(it.key())){if(!safeName(it.value().name)||it.value().name.contains('[')||it.value().name.contains(']'))return failure("Unsafe source entry name.");unwanted<<it.value().name;it=sourceStored.erase(it);}else ++it;}
        while(!unwanted.isEmpty()){QStringList batch{"delete",snapshot};const int n=qMin(100,int(unwanted.size()));batch<<unwanted.mid(0,n);unwanted=unwanted.mid(n);const auto cmd=run(batch);if(!cmd.ok)return failure(cmd.error);}
        if(!sameStored(sourceStored,snapshot,cancel_,signatureError))return failure("Selected source bytes changed while staging: "+signatureError);
        args={"merge",work,snapshot};
    } else if(r.operation==Operation::Merge) {
        if(r.files.size()!=1) return failure("Select exactly one merge source.");
        mergeSource=QFileInfo(r.files.first());
        if(!mergeSource.isFile() || !mergeSource.isReadable() || mergeSource.isSymLink() || r.files.first().contains('*') || mergeSource.canonicalFilePath()==original.canonicalFilePath() || isSpecialArchive(r.files.first()) || mergeSource.suffix().compare(original.suffix(),Qt::CaseInsensitive)!=0) return failure("Merge requires a separate readable archive of the same extension.");
        mergeSize=mergeSource.size(); mergeModified=mergeSource.lastModified();
        const auto source=list(mergeSource.absoluteFilePath()); if(!source.ok) return source; mergeEntries=source.entries;
        const auto ext=original.suffix().toLower();
        const auto readIndex=[&](const QString &path){return ext=="snd"?readSndIndex(path):ext=="vid"?readVidIndex(path):readLodIndex(path);};
        const auto a=readIndex(r.archive), b=readIndex(mergeSource.absoluteFilePath());
        if(!a.error.isEmpty() || !b.error.isEmpty() || a.kind!=b.kind || a.nameSize!=b.nameSize) return failure("Merge requires matching, recognized archive formats.");
        // Pass only a private source snapshot to mmarch, never the real source.
        if(!QDir(stage.path()).mkdir("merge-source")) return failure("Cannot stage merge source.");
        const auto snapshot=stage.filePath("merge-source/"+mergeSource.fileName());
        if(!QFile::copy(mergeSource.absoluteFilePath(),snapshot)) return failure("Cannot copy merge source (check free space).");
        mergeSource.refresh(); if(mergeSource.size()!=mergeSize || mergeSource.lastModified()!=mergeModified) return failure("Merge source changed while copying.");
        args={"merge",work,snapshot};
    } else if (r.operation == Operation::Add) {
        if(r.paletteId < -1 || r.paletteId > 32767) return failure("Invalid palette ID.");
        if(r.paletteId>=0) { const auto idx=readLodIndex(r.archive); if(!idx.error.isEmpty() || !(idx.kind.startsWith("sprites") || idx.kind.startsWith("bitmaps"))) return failure("Palette overrides require a bitmap or sprite archive."); }
        args = {"add", work};
        QSet<QString> basenames;
        for (const auto &path : r.files) {
            const QFileInfo info(path);
            const auto name = info.fileName();
            if (!info.isFile() || !info.isReadable() || !safeName(name) || path.contains('*') || path.contains('\\') || info.canonicalFilePath() == original.canonicalFilePath()) return failure("Invalid input file: " + path);
            if (basenames.contains(name.toCaseFolded())) return failure("Duplicate input basename: " + name);
            basenames.insert(name.toCaseFolded());
            args << info.absoluteFilePath();
            if(r.paletteId>=0) { if(info.suffix().compare("bmp",Qt::CaseInsensitive)!=0) return failure("Palette overrides require BMP input."); args << "/p" << QString::number(r.paletteId); }
        }
    } else {
        for (const auto &name : r.files) if (!safeName(name)) return failure("Unsafe or unsupported resource name: " + name);
        if (r.operation == Operation::BatchRename) {
            if(r.files.size()<2 || r.files.size()%2) return failure("Batch rename requires old/new name pairs.");
            QSet<QString> originalNames, oldNames, newNames;
            for(const auto &name:before.entries) originalNames.insert(name.toCaseFolded());
            batchExpected=originalNames;
            for(qsizetype i=0;i<r.files.size();i+=2) {
                const auto old=r.files[i].toCaseFolded(), next=r.files[i+1].toCaseFolded();
                if(!originalNames.contains(old) || oldNames.contains(old) || newNames.contains(next) || (old!=next && originalNames.contains(next))) return failure("Batch rename collision or missing resource: "+r.files[i+1]);
                oldNames.insert(old); newNames.insert(next); batchExpected.remove(old); batchExpected.insert(next);
            }
        } else if (r.operation == Operation::Rename) {
            if (r.files.size() != 2) return failure("Rename requires exactly two names.");
            if (!before.entries.contains(r.files[0], Qt::CaseInsensitive)) return failure("Resource no longer exists.");
            if (before.entries.contains(r.files[1], Qt::CaseInsensitive) && r.files[0].compare(r.files[1], Qt::CaseInsensitive) != 0) return failure("Target name already exists.");
            args = {"rename", work};
        } else {
            for (const auto &name : r.files) if (!before.entries.contains(name, Qt::CaseInsensitive)) return failure("Resource no longer exists: " + name);
            args = {"delete", work};
        }
        args << r.files;
    }
    // mmarch resolves sprite palettes relative to the staged archive. Make sibling
    // bitmaps archives visible without changing the real game directory.
    if (r.operation == Operation::Add) {
        bool hasBitmap = false;
        for (const auto &path : r.files) if (QFileInfo(path).suffix().compare("bmp", Qt::CaseInsensitive) == 0) hasBitmap = true;
        if (hasBitmap) {
            const auto peers = QDir(original.absolutePath()).entryInfoList(QDir::Files);
            for (const auto &peer : peers) {
                const auto name = peer.fileName().toLower();
                if (!(name == "bitmaps.lod" || name.endsWith(".bitmaps.lod")) || peer.fileName() == original.fileName()) continue;
#ifdef Q_OS_UNIX
                if (!QFile::link(peer.absoluteFilePath(), stage.filePath(peer.fileName())))
#else
                if (!QFile::copy(peer.absoluteFilePath(), stage.filePath(peer.fileName())))
#endif
                    return failure("Cannot make palette archive available: " + peer.fileName());
            }
        }
    }
    if(r.operation==Operation::Add && r.paletteId>=0) {
        // mmarch accepts an explicit ID even if missing. Check the real game
        // directory first, including the target bitmap archive.
        if(!availablePalettes(r.archive).contains(r.paletteId)) return failure(QString("Palette %1 was not found in a recognized sibling bitmap LOD. Import the palette first.").arg(r.paletteId));
    }
    if(r.operation==Operation::BatchRename) {
        for(qsizetype i=0;i<r.files.size();i+=2) {
            const auto changed=run({"rename",work,r.files[i],r.files[i+1]});
            if(!changed.ok) return failure(changed.error+"\nOriginal archive was not modified.");
        }
    } else {
        const auto changed = run(args);
        if (!changed.ok) return failure(changed.error + "\nOriginal archive was not modified.");
    }
    if(r.operation==Operation::Remove&&r.preserveStored)for(const auto &name:r.files)expectedStored.remove(name.toCaseFolded());
    if(verifyStored){
        const auto beforeLayout=storedIndex(r.archive),afterLayout=storedIndex(work);
        if(!afterLayout.error.isEmpty()||beforeLayout.kind!=afterLayout.kind||beforeLayout.nameSize!=afterLayout.nameSize||archiveTypeName(r.archive)!=archiveTypeName(work))return failure("Staged archive layout changed; original preserved.");
        if(!sameStored(expectedStored,work,cancel_,signatureError))return failure(signatureError);
    }
    if(r.operation==Operation::Transfer){mergeSource.refresh();if(mergeSource.size()!=mergeSize||mergeSource.lastModified()!=mergeModified)return failure("Source archive changed before commit.");}
    const auto after = list(work);
    if (!after.ok) return failure("Staged archive could not be reopened: " + after.error);
    if(r.operation==Operation::Optimize){auto old=before.entries,now=after.entries;old.sort();now.sort();if(old!=now)return failure("Optimized resource listing changed.");if(QFileInfo(work).size()>=originalSize)return success("Archive already compact; original unchanged.",before.entries);}
    if(r.operation==Operation::Merge) {
        QSet<QString> expected,actual;
        for(const auto &n:before.entries) expected.insert(n.toCaseFolded());
        for(const auto &n:mergeEntries) expected.insert(n.toCaseFolded());
        for(const auto &n:after.entries) actual.insert(n.toCaseFolded());
        if(expected!=actual || actual.size()!=after.entries.size()) return failure("Merged archive resource listing does not match expected union.");
        mergeSource.refresh(); if(mergeSource.size()!=mergeSize || mergeSource.lastModified()!=mergeModified) return failure("Merge source changed during operation.");
    }
    if(r.operation==Operation::Add) {
        // Palette editor writes a standard ACT. Validate the staged bytes when
        // the archive name participates in the game's sibling palette search.
        const auto filename=original.fileName().toLower();
        if(filename=="bitmaps.lod" || filename.endsWith(".bitmaps.lod")) {
            for(const auto &path:r.files) {
                const QFileInfo input(path); const auto stem=input.completeBaseName(); bool valid=false;
                const int id=stem.startsWith("pal",Qt::CaseInsensitive)?stem.mid(3).toInt(&valid):-1;
                if(input.suffix().compare("act",Qt::CaseInsensitive)!=0 || !valid || id<0 || id>32767 || input.size()!=768) continue;
                QFile f(path); if(!f.open(QIODevice::ReadOnly))return failure("Cannot verify imported palette.");
                const auto expected=f.readAll(); bool found=false;
                for(const auto &pal:paletteResources(work)) if(pal.archive==work && pal.id==id && pal.rgb==expected) {found=true;break;}
                if(!found) return failure("Imported palette could not be verified; original unchanged: "+stem);
            }
        }
    }
    if (!r.replacementName.isEmpty()) {
        auto beforeNames = before.entries, afterNames = after.entries;
        beforeNames.sort(Qt::CaseInsensitive); afterNames.sort(Qt::CaseInsensitive);
        if (!before.entries.contains(r.replacementName, Qt::CaseInsensitive) || beforeNames != afterNames)
            return failure("Reimport changed the resource listing; original archive was not modified.");
    }
    if (r.operation == Operation::Remove) {
        for (const auto &name : r.files) if (after.entries.contains(name, Qt::CaseInsensitive)) return failure("Deletion could not be verified: " + name);
        if (after.entries.size() != before.entries.size() - r.files.size()) return failure("Unexpected entry count after deletion.");
    }
    if(r.operation==Operation::BatchRename) {
        QSet<QString> actual; for(const auto &n:after.entries) actual.insert(n.toCaseFolded());
        if(actual!=batchExpected || after.entries.size()!=before.entries.size()) return failure("Batch rename verification failed (possibly truncated names). Original unchanged.");
        for(qsizetype i=1;i<r.files.size();i+=2) if(!after.entries.contains(r.files[i])) return failure("Batch rename spelling verification failed: "+r.files[i]);
    }
    if (r.operation == Operation::Rename) {
        if (!after.entries.contains(r.files[1]) || after.entries.size() != before.entries.size()) return failure("Rename could not be verified; check archive name limits.");
        if (r.files[0].compare(r.files[1], Qt::CaseInsensitive) != 0 && after.entries.contains(r.files[0], Qt::CaseInsensitive)) return failure("Old name still exists after rename.");
    }
    const auto message=r.operation==Operation::Optimize?QString("Archive optimized: %1 bytes reclaimed. Stored resources unchanged.").arg(originalSize-QFileInfo(work).size()):QString("Archive updated.");
    return commitStaged(r, work, originalSize, originalModified, success(message, after.entries));
}

Result MMArchBackend::commitStaged(const Request &r, const QString &work, qint64 originalSize,
                                   const QDateTime &originalModified, Result result) const {
    const QFileInfo now(r.archive);
    if (now.size() != originalSize || now.lastModified() != originalModified) return failure("Archive changed externally; original was not overwritten.");
    if(cancelled())return failure("Operation cancelled; original archive unchanged.");
    if (r.autoSortDirectory && r.operation != Operation::RepairDirectoryOrder && supportsDirectoryRepair(work)) {
        LodDirectoryOrder order;
        const auto index = readLodIndex(work, &order);
        if (!index.error.isEmpty()) return failure(index.error);
        if (order.original != order.sorted) {
            const auto error = writeSortedDirectory(work, order);
            if (!error.isEmpty()) return failure(error);
            const auto sorted = list(work);
            if (!sorted.ok) return sorted;
            result.entries = sorted.entries;
            result.message += " Directory order repaired.";
        }
    }
    QString backup;
    if (r.backup || r.operation==Operation::Merge || r.operation==Operation::BatchRename) {
        backup = uniqueBackup(r.archive,r.backupDirectory);
        if(!QDir().mkpath(QFileInfo(backup).absolutePath()))return failure("Cannot create backup directory.");
        if (!QFile::copy(r.archive, backup)) return failure("Backup could not be created. Original was not modified.");
    }
    if(cancelled())return failure("Operation cancelled; original archive unchanged.");
    const QFileInfo latest(r.archive);if(latest.size()!=originalSize||latest.lastModified()!=originalModified)return failure("Archive changed externally during backup; original was not overwritten.");
    QString error;
    if (!publish(work, r.archive, error, cancel_, originalSize, originalModified)) return failure("Could not commit archive: " + error + (backup.isEmpty() ? QString() : "\nBackup: " + backup));
    QString warning;
    if(!backup.isEmpty()&&r.backupLimit>0){auto files=backupFiles(r.archive,r.backupDirectory);files.removeAll(backup);while(files.size()>=r.backupLimit){const auto old=files.takeLast();if(!QFile::remove(old))warning+="\nCould not remove old backup: "+old;}}
    result.message += (backup.isEmpty() ? QString() : " Backup: " + backup) + warning;
    return result;
}
Result MMArchBackend::restore(const Request &r) const {
    const QFileInfo original(r.archive);if(original.isSymLink()||!original.isWritable())return failure("Archive is not writable.");
    if(r.files.size()!=1||!backupFiles(r.archive,r.backupDirectory).contains(r.files.first()))return failure("Choose a valid backup of this archive.");
    QLockFile lock(r.archive+".mmarchiveqt.lock");if(!lock.tryLock(0))return failure("Cannot lock archive.");
    const auto size=original.size();const auto modified=original.lastModified();if(r.expectedSize>=0&&(size!=r.expectedSize||modified!=r.expectedModified))return failure("Archive changed before restore.");
    QTemporaryDir stage(original.absolutePath()+"/.mmarchivex-restore-XXXXXX");if(!stage.isValid())return failure("Cannot create restore staging directory.");const auto path=stage.filePath(original.fileName());
    if(!QFile::copy(r.files.first(),path))return failure("Cannot stage backup; check storage space.");const auto listing=list(path);if(!listing.ok)return failure("Backup failed validation: "+listing.error);
    if(cancelled())return failure("Restore cancelled.");const auto safety=uniqueBackup(r.archive,r.backupDirectory);if(!QDir().mkpath(QFileInfo(safety).absolutePath())||!QFile::copy(r.archive,safety))return failure("Could not back up current archive; restore cancelled.");
    const QFileInfo now(r.archive);if(cancelled()||now.size()!=size||now.lastModified()!=modified)return failure("Restore cancelled or archive changed; original untouched.");QString error;if(!publish(path,r.archive,error,cancel_,size,modified))return failure("Restore failed: "+error);
    return success("Backup restored. Previous archive preserved at: "+safety,listing.entries);
}
Result MMArchBackend::extract(const Request &r) const {
    if (!QFileInfo(r.destination).isDir()) return failure("Extraction destination is not a directory.");
    const auto listing = list(r.archive);
    if (!listing.ok) return listing;
    const auto selected = r.files.isEmpty() ? listing.entries : r.files;
    for (const auto &name : selected) if (!safeName(name)) return failure("Unsafe or unsupported resource name: " + name);
    QTemporaryDir stage;
    if (!stage.isValid()) return failure("Cannot create extraction staging directory.");
    QStringList args{"extract", r.archive, stage.path()};
    const bool special = isSpecialArchive(r.archive);
    const auto index = special || r.archive.endsWith(".lod", Qt::CaseInsensitive) ? readLodIndex(r.archive) : LodIndex{};
    if (special || (index.error.isEmpty() && index.kind == "bitmaps")) {
        QStringList remaining;
        if (!index.error.isEmpty()) return failure(index.error);
        QHash<QString, int> rows;
        for (int i = 0; i < index.entries.size(); ++i) rows.insert(index.entries[i].name.toCaseFolded(), i);
        for (const auto &name : selected) {
            if (cancelled()) return failure("Extraction cancelled.");
            const int row = rows.value(name.toCaseFolded(), -1);
            if (row < 0) return failure("Resource not found: " + name);
            const auto &entry = index.entries[row];
            if (!safeName(entry.name) || entry.name.contains('[') || entry.name.contains(']')) return failure("Unsafe resource name: " + entry.name);
            const auto info = readPictureInfo(index, readLodBytes(r.archive, entry, 0, 96), entry.size);
            const bool hwl = index.kind == "hwl";
            if (hwl || info.fullColor) {
                QString error;
                const auto image = hwl ? decodeHwl(r.archive, entry, error) : decodeLwd(r.archive, index, entry, error);
                if (image.isNull()) return failure("Cannot extract " + name + ": " + error);
                const auto output = stage.filePath(entry.name + (hwl ? ".png" : ".bmp"));
                if (QFileInfo::exists(output) || !image.save(output)) return failure("Cannot write image: " + name);
            } else {
                remaining << entry.name;
            }
        }
        if (!remaining.isEmpty() && r.files.isEmpty() && remaining.size() == selected.size()) {
            const auto result = run(args);
            if (!result.ok) return failure(result.error);
        } else {
            for (qsizetype i = 0; i < remaining.size(); i += 100) {
                const auto result = run(args + remaining.mid(i, 100));
                if (!result.ok) return failure(result.error);
            }
        }
    } else {
        args << r.files;
        const auto extracted = run(args);
        if (!extracted.ok) return failure(extracted.error);
    }
    const QDir source(stage.path()), target(r.destination);
    const auto outputs = source.entryInfoList(QDir::AllEntries | QDir::NoDotAndDotDot | QDir::Hidden | QDir::System);
    if (outputs.size() != selected.size()) return failure("Unexpected number of extracted files; no files exported. Names may map to the same output filename.");
    for (const auto &file : outputs) {
        const QFileInfo dest(target.filePath(file.fileName()));
        if (!file.isFile() || file.isSymLink() || !safeName(file.fileName()) || dest.exists() || dest.isSymLink()) return failure("Cannot export " + file.fileName() + ": unsafe filename or destination already exists. Choose an empty folder.");
    }
    QStringList copied;
    for (const auto &file : outputs) {
        const auto destination = target.filePath(file.fileName());
        if (cancelled() || !QFile::copy(file.absoluteFilePath(), destination)) {
            QStringList remaining;for(const auto &path:copied)if(!QFile::remove(path))remaining<<path;
            return failure((cancelled()?QString("Extraction cancelled."):QString("Could not export %1.").arg(file.fileName()))+(remaining.isEmpty()?QString(" Newly exported files rolled back."):" Could not remove: "+remaining.join("; ")));
        }
        copied << destination;
    }
    return success(QString("Extracted %1 resource(s) to %2").arg(copied.size()).arg(r.destination));
}
}
