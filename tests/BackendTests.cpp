#include <QtTest/QTest>
#include <QFile>
#include <QDir>
#include <QFileInfo>
#include <QtEndian>
#include <QTemporaryDir>
#include <QCoreApplication>
#include "core/MMArchBackend.h"
using namespace mmqt;
namespace {
bool writeFile(const QString &path, const QByteArray &bytes) {
    QFile file(path); return file.open(QIODevice::WriteOnly) && file.write(bytes) == bytes.size();
}
QByteArray readFile(const QString &path) {
    QFile file(path); if (!file.open(QIODevice::ReadOnly)) return {}; return file.readAll();
}
}
class BackendTests : public QObject {
    Q_OBJECT
private slots:
    void backendDiscovery() {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
#ifdef Q_OS_WIN
        const auto name = QStringLiteral("mmarch.exe");
#else
        const auto name = QStringLiteral("mmarch");
#endif
        const auto bundled = dir.filePath(name);
        const auto custom = dir.filePath("custom-" + name);
        for (const auto &path : {bundled, custom}) {
            QVERIFY(writeFile(path, "test"));
            QVERIFY(QFile::setPermissions(path, QFileDevice::ReadOwner | QFileDevice::ExeOwner));
        }
        QCOMPARE(MMArchBackend::resolveExecutable({}, dir.path()), bundled);
        QCOMPARE(MMArchBackend::resolveExecutable(dir.filePath("missing"), dir.path()), bundled);
        QCOMPARE(MMArchBackend::resolveExecutable(custom, dir.path()), custom);
    }
    void listing() {
        QCOMPARE(MMArchBackend::parseListing("items.txt\r\nNPCData.txt\r\n"), (QStringList{"items.txt", "NPCData.txt"}));
        QVERIFY(MMArchBackend::parseListing("").isEmpty());
        QCOMPARE(MMArchBackend::parseListing("two words.txt\nlast.evt"), (QStringList{"two words.txt", "last.evt"}));
    }
    void names() {
        QVERIFY(MMArchBackend::safeName("items.txt"));
        QVERIFY(MMArchBackend::safeName("name with spaces.txt"));
        for (const auto &name : QStringList{"", "../x", "*", "x?.txt", "a\\b", "--ec", ".", "..", "x\ny"}) QVERIFY(!MMArchBackend::safeName(name));
    }
    void repairDirectoryOrder() {
#ifdef Q_OS_WIN
        QSKIP("POSIX mmarch list fixture");
#else
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const auto path = dir.filePath("loc.ICONS.LOD");
        const auto cli = dir.filePath("mmarch");
        QVERIFY(writeFile(cli, "#!/bin/sh\n[ \"$1\" = list ]\n"));
        QVERIFY(QFile::setPermissions(cli, QFile::ReadOwner | QFile::WriteOwner | QFile::ExeOwner));
        constexpr int table = 304, count = 5, stride = 32;
        QByteArray header(table, '\0');
        header.replace(0, 4, QByteArray("LOD\0", 4));
        header.replace(4, 4, "MMVI");
        header.replace(256, 5, "icons");
        qToLittleEndian<quint32>(1, header.data() + 172);
        qToLittleEndian<quint32>(table, header.data() + 272);
        qToLittleEndian<quint32>(count * stride + count, header.data() + 276);
        qToLittleEndian<quint16>(count, header.data() + 284);
        const QList<QByteArray> names{"Beta", "Zoo", QByteArray(1, char(0xe0)), QByteArray(1, char(0xc0)), "Arrus.FNT"};
        QList<QByteArray> records;
        for (int i = 0; i < count; ++i) {
            QByteArray row(stride, char(40 + i)); // Nonzero name padding and opaque fields.
            row.replace(0, names[i].size(), names[i]);
            row[names[i].size()] = '\0';
            qToLittleEndian<quint32>(count * stride + i, row.data() + 16);
            qToLittleEndian<quint32>(1, row.data() + 20);
            records << row;
        }
        const auto original = header + records.join("") + "12345trailing bytes";
        auto findsArrus = [&](const QByteArray &bytes) {
            int lo = 0, hi = count;
            while (lo < hi) {
                const int mid = (lo + hi) / 2;
                const auto field = bytes.mid(table + stride * mid, 16);
                const auto name = field.left(field.indexOf('\0')).toLower();
                if (name == "arrus.fnt") return true;
                if (name < "arrus.fnt") lo = mid + 1;
                else hi = mid;
            }
            return false;
        };
        QVERIFY(!findsArrus(original));
        QVERIFY(writeFile(path, original));
        const MMArchBackend backend(cli);
        const Request request{Operation::RepairDirectoryOrder, path};
        auto result = backend.execute(request);
        QVERIFY2(result.ok, qPrintable(result.error));
        const auto repaired = readFile(path);
        QVERIFY(findsArrus(repaired));
        QCOMPARE(repaired, header + records[4] + records[0] + records[1] + records[3] + records[2] + "12345trailing bytes");
        const auto backups = MMArchBackend::backupFiles(path, {});
        QCOMPARE(backups.size(), 1);
        QCOMPARE(readFile(backups.first()), original);
        QFile file(path);
        QVERIFY(file.open(QIODevice::ReadWrite));
        QVERIFY(file.setFileTime(QDateTime::fromSecsSinceEpoch(1234567890), QFileDevice::FileModificationTime));
        file.close();
        const auto stamp = QFileInfo(path).lastModified();
        result = backend.execute(request);
        QVERIFY2(result.ok, qPrintable(result.error));
        QVERIFY(result.message.contains("already sorted"));
        QCOMPARE(QFileInfo(path).lastModified(), stamp);
        QCOMPARE(readFile(path), repaired);

        for (int invalid = 0; invalid < 5; ++invalid) {
            auto bad = original;
            switch (invalid) {
            case 0: bad.replace(table + stride, 5, QByteArray("bETA\0", 5)); break;
            case 1: bad.replace(table, 16, QByteArray(16, 'x')); break;
            case 2: qToLittleEndian<quint32>(0, bad.data() + table + 16); break;
            case 3: bad.replace(4, 6, "MMVIII"); break;
            case 4: qToLittleEndian<quint32>(1, bad.data() + 276); break;
            }
            QVERIFY(writeFile(path, bad));
            result = backend.execute(request);
            QVERIFY(!result.ok);
            if (invalid == 0) QVERIFY(result.error.contains("Duplicate"));
            QCOMPARE(readFile(path), bad);
        }
        QCOMPARE(MMArchBackend::backupFiles(path, {}), backups);

        // Simulate an importer that leaves the staged directory unsorted.
        QVERIFY(writeFile(cli, R"SH(#!/bin/sh
case "$1" in
list) exit 0 ;;
add) cp "$3" "$2" ;;
*) exit 1 ;;
esac
)SH"));
        const auto input = dir.filePath("replacement.bin");
        QVERIFY(writeFile(input, original));
        QVERIFY(writeFile(path, repaired));
        Request add{Operation::Add, path, {input}, {}, false};
        result = backend.execute(add);
        QVERIFY2(result.ok, qPrintable(result.error));
        QCOMPARE(readFile(path), repaired);

        add.autoSortDirectory = false;
        result = backend.execute(add);
        QVERIFY2(result.ok, qPrintable(result.error));
        QCOMPARE(readFile(path), original);

        add.autoSortDirectory = true;
        auto invalid = original;
        invalid.replace(table + stride, 5, QByteArray("bETA\0", 5));
        QVERIFY(writeFile(input, invalid));
        result = backend.execute(add);
        QVERIFY(!result.ok);
        QVERIFY(result.error.contains("Duplicate"));
        QCOMPARE(readFile(path), original);
        QCOMPARE(MMArchBackend::backupFiles(path, {}), backups);
#endif
    }
    void sortLodFormats_data() {
        QTest::addColumn<QString>("type");
        for (const auto *type : {"mmiconslod", "mmbitmapslod", "mmspriteslod", "mm6gameslod",
                                 "mm78gameslod", "mm8loclod", "h3lod", "mm6save", "mm78save"})
            QTest::newRow(type) << QString::fromLatin1(type);
    }
    void sortLodFormats() {
        QFETCH(QString, type);
        const auto cli = MMArchBackend::resolveExecutable({}, QCoreApplication::applicationDirPath());
        if (cli.isEmpty()) QSKIP("Requires mmarch");
        MMArchBackend backend(cli);
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const auto path = dir.filePath(type + ".lod");
        const auto z = dir.filePath("z.txt"), a = dir.filePath("a.txt"), b = dir.filePath("b.txt");
        QVERIFY(writeFile(z, "last"));
        QVERIFY(writeFile(a, "first"));
        QVERIFY(writeFile(b, "middle"));
        auto result = backend.execute({Operation::Create, path, {}, {}, false, type});
        QVERIFY2(result.ok, qPrintable(result.error));
        Request add{Operation::Add, path, {z, a}, {}, false};
        add.autoSortDirectory = false;
        result = backend.execute(add);
        QVERIFY2(result.ok, qPrintable(result.error));
        const int table = type == "h3lod" ? 92 : 288;
        const int stride = type == "mm8loclod" ? 76 : 32;
        auto expected = readFile(path);
        if (expected.mid(table, 5) == "z.txt")
            expected.replace(table, 2 * stride, expected.mid(table + stride, stride) + expected.mid(table, stride));
        result = backend.execute({Operation::RepairDirectoryOrder, path, {}, {}, false});
        QVERIFY2(result.ok, qPrintable(result.error));
        QCOMPARE(readFile(path), expected);
        result = backend.execute({Operation::Add, path, {b}, {}, false});
        QVERIFY2(result.ok, qPrintable(result.error));
        QCOMPARE(result.entries, (QStringList{"a.txt", "b.txt", "z.txt"}));
        result = backend.execute({Operation::Remove, path, {"b.txt"}, {}, false});
        QVERIFY2(result.ok, qPrintable(result.error));
        QCOMPARE(result.entries, (QStringList{"a.txt", "z.txt"}));
    }
    void backupAndRestore() {
#ifdef Q_OS_WIN
        QSKIP("POSIX fixture");
#else
        QTemporaryDir dir;QVERIFY(dir.isValid());const auto cli=dir.filePath("mmarch"),archive=dir.filePath("events.lod");
        QVERIFY(writeFile(cli,R"SH(#!/bin/sh
case "$1" in
list) cat "$2";;
delete) grep -Fxv "$3" "$2" > "$2.tmp" || :; mv "$2.tmp" "$2";;
*) exit 1;;
esac
)SH"));QVERIFY(QFile::setPermissions(cli,QFile::ReadOwner|QFile::WriteOwner|QFile::ExeOwner));QVERIFY(writeFile(archive,"a.txt\nb.txt\nc.txt\n"));
        MMArchBackend backend(cli);Request req{Operation::Remove,archive,{"a.txt"},{},true};req.backupDirectory=dir.filePath("backups");req.backupLimit=1;auto result=backend.execute(req);QVERIFY2(result.ok,qPrintable(result.error));QCOMPARE(MMArchBackend::backupFiles(archive,req.backupDirectory).size(),1);
        req.files={"b.txt"};result=backend.execute(req);QVERIFY2(result.ok,qPrintable(result.error));const auto backups=MMArchBackend::backupFiles(archive,req.backupDirectory);QCOMPARE(backups.size(),1);QCOMPARE(readFile(backups.first()),QByteArray("b.txt\nc.txt\n"));
        Request restore{Operation::Restore,archive,{backups.first()},{},true};restore.backupDirectory=req.backupDirectory;result=backend.execute(restore);QVERIFY2(result.ok,qPrintable(result.error));QCOMPARE(readFile(archive),QByteArray("b.txt\nc.txt\n"));
        auto cancel=std::make_shared<std::atomic_bool>(true);QVERIFY(!MMArchBackend(cli,cancel).execute(req).ok);QCOMPARE(readFile(archive),QByteArray("b.txt\nc.txt\n"));
#endif
    }
    void mergeTransaction() {
#ifdef Q_OS_WIN
        QSKIP("POSIX fixture");
#else
        QTemporaryDir d; QVERIFY(d.isValid());
        auto fixture=[](const QList<QByteArray> &names) {
            QByteArray out(288+32*names.size(),'\0');
            auto p32=[&](int i,quint32 v){qToLittleEndian<quint32>(v,out.data()+i);};
            out.replace(0,4,QByteArray("LOD\0",4)); out.replace(4,4,"MMVI"); out.replace(256,5,"icons");
            p32(172,1); p32(272,288); qToLittleEndian<quint16>(names.size(),out.data()+284);
            for(int i=0;i<names.size();++i) { out.replace(288+32*i,names[i].size(),names[i]); p32(304+32*i,32*names.size()+i); p32(308+32*i,1); }
            out.append(QByteArray(names.size(),'x')); p32(276, out.size()-288); return out;
        };
        const auto target=d.filePath("target.lod"), source=d.filePath("source.lod"), cli=d.filePath("fake-mmarch");
        const auto original=fixture({"a.txt"}), input=fixture({"b.txt"}), expected=fixture({"a.txt","b.txt"});
        QVERIFY(writeFile(target,original)); QVERIFY(writeFile(source,input)); QVERIFY(writeFile(d.filePath("expected"),expected));
        QVERIFY(writeFile(cli,R"SH(#!/bin/sh
base=$(dirname "$0")
case "$1" in
 list) size=$(wc -c < "$2"); if [ "$size" = 354 ]; then printf 'a.txt\nb.txt\n'; elif [ "${2##*/}" = source.lod ]; then printf 'b.txt\n'; else printf 'a.txt\n'; fi;;
 merge) cp "$base/expected" "$2";;
 *) exit 1;;
esac
)SH"));
        QVERIFY(QFile::setPermissions(cli,QFile::ReadOwner|QFile::WriteOwner|QFile::ExeOwner));
        MMArchBackend backend(cli);
        QVERIFY(!backend.execute({Operation::Merge,target,{target}}).ok);
        const auto r=backend.execute({Operation::Merge,target,{source},{},false}); QVERIFY2(r.ok,qPrintable(r.error));
        QCOMPARE(readFile(target),expected); QCOMPARE(readFile(source),input);
        const auto backups=QDir(d.path()).entryList({"*.bak"},QDir::Files); QCOMPARE(backups.size(),1); QCOMPARE(readFile(d.filePath(backups.first())),original);
#endif
    }
    void safeOptimizeAndTransfer() {
#ifdef Q_OS_WIN
        QSKIP("POSIX mock backend");
#else
        QTemporaryDir d;QVERIFY(d.isValid());
        auto lod=[](const QList<QPair<QByteArray,QByteArray>> &entries,int gap=0){
            QByteArray out(288+32*entries.size()+gap,'\0');out.replace(0,4,QByteArray("LOD\0",4));out.replace(4,4,"MMVI");out.replace(256,5,"icons");
            auto p32=[&](int pos,quint32 v){qToLittleEndian<quint32>(v,out.data()+pos);};p32(172,1);p32(272,288);qToLittleEndian<quint16>(quint16(entries.size()),out.data()+284);
            for(int i=0;i<entries.size();++i){const auto &entry=entries[i];out.replace(288+i*32,entry.first.size(),entry.first);p32(304+i*32,out.size()-288);p32(308+i*32,entry.second.size());out+=entry.second;}
            p32(276, out.size()-288);
            return out;
        };
        const auto target=d.filePath("target.lod"), source=d.filePath("source.lod"), cli=d.filePath("mmarch");
        const auto compact=lod({{"a.txt","text"}}), padded=lod({{"a.txt","text"}},100), input=lod({{"b.txt","string"}}), merged=lod({{"a.txt","text"},{"b.txt","string"}}), empty=lod({});
        QVERIFY(writeFile(target,padded));QVERIFY(writeFile(source,input));QVERIFY(writeFile(d.filePath("compact"),compact));QVERIFY(writeFile(d.filePath("merged"),merged));QVERIFY(writeFile(d.filePath("empty"),empty));
        QVERIFY(writeFile(cli,R"SH(#!/bin/sh
base=$(dirname "$0")
case "$1" in
 list) case $(wc -c < "$2") in
  324|424) printf 'a.txt\n';; 326) printf 'b.txt\n';; 362) printf 'a.txt\nb.txt\n';; 288) :;; *) exit 1;; esac;;
 optimize) cp "$base/compact" "$2";;
 merge) cp "$base/merged" "$2";;
 delete) cp "$base/empty" "$2";;
 *) exit 1;;
esac
)SH"));QVERIFY(QFile::setPermissions(cli,QFile::ReadOwner|QFile::WriteOwner|QFile::ExeOwner));
        MMArchBackend backend(cli);auto r=backend.execute({Operation::Optimize,target,{},{},false});QVERIFY2(r.ok,qPrintable(r.error));QCOMPARE(readFile(target),compact);
        QVERIFY(MMArchBackend::backupFiles(target,{}).isEmpty());
        const auto duplicate=d.filePath("duplicate.lod");
        Request copy{Operation::Duplicate,target,{},duplicate,false};
        copy.expectedSize=QFileInfo(target).size();copy.expectedModified=QFileInfo(target).lastModified();
        r=backend.execute(copy);QVERIFY2(r.ok,qPrintable(r.error));QCOMPARE(readFile(duplicate),compact);QCOMPARE(readFile(target),compact);
        QVERIFY(!backend.execute(copy).ok);QCOMPARE(readFile(duplicate),compact);
        auto cancelled=std::make_shared<std::atomic_bool>(true);copy.destination=d.filePath("cancelled.lod");QVERIFY(!MMArchBackend(cli,cancelled).execute(copy).ok);QVERIFY(!QFileInfo::exists(copy.destination));
        QVERIFY(writeFile(target,padded));QVERIFY(writeFile(d.filePath("compact"),lod({{"a.txt","oops"}})));
        QVERIFY(!backend.execute({Operation::Optimize,target}).ok);QCOMPARE(readFile(target),padded);QVERIFY(writeFile(target,compact));
        Request transfer{Operation::Transfer,target,{"b.txt"},{},false};transfer.sourceArchive=source;transfer.sourceSize=QFileInfo(source).size();transfer.sourceModified=QFileInfo(source).lastModified();
        r=backend.execute(transfer);QVERIFY2(r.ok,qPrintable(r.error));QCOMPARE(readFile(target),merged);QCOMPARE(readFile(source),input);
        QVERIFY(writeFile(target,compact));transfer.cut=true;r=backend.execute(transfer);QVERIFY2(r.ok,qPrintable(r.error));QVERIFY(r.sourceRemoved);QCOMPARE(readFile(target),merged);QCOMPARE(readFile(source),empty);
        QVERIFY(MMArchBackend::backupFiles(target,{}).isEmpty());QVERIFY(MMArchBackend::backupFiles(source,{}).isEmpty());
#endif
    }
    void transactions() {
#ifdef Q_OS_WIN
        QSKIP("Shell fixture requires a POSIX environment.");
#else
        QTemporaryDir temp; QVERIFY(temp.isValid());
        const auto executable = temp.filePath("fake mmarch");
        const auto archive = temp.filePath("events copy.lod");
        const auto input = temp.filePath("new.txt");
        QVERIFY(writeFile(executable, R"SH(#!/bin/sh
case "$1" in
  --version) printf '7.0.1\n';;
  list) cat "$2";;
  compare) printf 'comparison report\n';;
  create) [ "$3" = mmiconslod ] || exit 2; : > "$4/$2";;
  add)
    if [ "${3##*/}" = fail.txt ]; then
      printf 'partial.txt\n' >> "$2"
      echo 'simulated per-file error' >&2
      exit 0
    fi
    shift 2
    # This fixture only exercises the error path for add.
    exit 1;;
  delete)
    grep -Fxv "$3" "$2" > "$2.tmp" || :
    mv "$2.tmp" "$2";;
  rename)
    awk -v old="$3" -v new="$4" '{if ($0 == old) print new; else print}' "$2" > "$2.tmp"
    mv "$2.tmp" "$2";;
  extract)
    mkdir -p "$3"
    if [ -n "$4" ]; then printf 'data' > "$3/$4"; else
      while IFS= read -r name; do printf 'data' > "$3/$name"; done < "$2"
    fi;;
  *) exit 2;;
esac
)SH"));
        QVERIFY(QFile::setPermissions(executable, QFile::ReadOwner | QFile::WriteOwner | QFile::ExeOwner));
        QVERIFY(writeFile(archive, "items.txt\nnpc.txt\n"));
        QVERIFY(writeFile(input, "new resource"));
        const auto fail = temp.filePath("fail.txt"); QVERIFY(writeFile(fail, "bad"));
        const MMArchBackend backend(executable);
        QCOMPARE(backend.execute({Operation::Version}).message, QString("7.0.1"));
        QCOMPARE(backend.execute({Operation::Compare, archive, {archive}}).message, QString("comparison report\n"));
        QVERIFY(!backend.execute({Operation::Compare, archive, {temp.filePath("missing.lod")}}).ok);
        Request create{Operation::Create, temp.filePath("new archive.lod")}; create.archiveType = "mmiconslod";
        auto created = backend.execute(create);
        QVERIFY2(created.ok, qPrintable(created.error)); QVERIFY(created.entries.isEmpty());
        QVERIFY(QFile::exists(create.archive)); QVERIFY(!backend.execute(create).ok);
        create.archive = temp.filePath("wrong.snd"); QVERIFY(!backend.execute(create).ok);
        Request stale{Operation::Rename, archive, {"items.txt", "wrong.txt"}}; stale.expectedSize = 999999;
        QVERIFY(!backend.execute(stale).ok); QCOMPARE(readFile(archive), QByteArray("items.txt\nnpc.txt\n"));
        auto r = backend.execute({Operation::Add, archive, {fail}});
        QVERIFY(!r.ok); QCOMPARE(readFile(archive), QByteArray("items.txt\nnpc.txt\n"));
        r = backend.execute({Operation::Rename, archive, {"items.txt", "renamed.txt"}});
        QVERIFY2(r.ok, qPrintable(r.error)); QVERIFY(r.entries.contains("renamed.txt"));
        const auto backups = QDir(temp.path()).entryList({"*.bak"}, QDir::Files);
        QCOMPARE(backups.size(), 1); QCOMPARE(readFile(temp.filePath(backups.first())), QByteArray("items.txt\nnpc.txt\n"));
        const auto snapshot=readFile(archive);
        QVERIFY(!backend.execute({Operation::BatchRename,archive,{"renamed.txt","npc.txt","npc.txt","other.txt"},{},false}).ok);
        QCOMPARE(readFile(archive),snapshot);
        auto batch=backend.execute({Operation::BatchRename,archive,{"renamed.txt","one.txt","npc.txt","two.txt"},{},false}); QVERIFY2(batch.ok,qPrintable(batch.error)); QVERIFY(batch.entries.contains("one.txt")); QVERIFY(batch.entries.contains("two.txt"));
        batch=backend.execute({Operation::BatchRename,archive,{"one.txt","renamed.txt","two.txt","npc.txt"},{},false}); QVERIFY2(batch.ok,qPrintable(batch.error));
        r = backend.execute({Operation::Remove, archive, {"npc.txt"}, {}, false});
        QVERIFY2(r.ok, qPrintable(r.error)); QCOMPARE(r.entries, (QStringList{"renamed.txt"}));
        const auto destination = temp.filePath("export"); QVERIFY(QDir().mkpath(destination));
        r = backend.execute({Operation::Extract, archive, {"renamed.txt"}, destination});
        QVERIFY2(r.ok, qPrintable(r.error)); QCOMPARE(readFile(destination + "/renamed.txt"), QByteArray("data"));
        QVERIFY(!backend.execute({Operation::Extract, archive, {"renamed.txt"}, destination}).ok);
#endif
    }
};
QTEST_GUILESS_MAIN(BackendTests)
#include "BackendTests.moc"
