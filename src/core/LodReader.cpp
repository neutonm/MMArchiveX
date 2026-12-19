#include "LodReader.h"
#include <QFile>
#include <QFileInfo>
#include <QDir>
#include <QRegularExpression>
#include <QtEndian>
#include <QSet>
#include <QColor>
#include <zlib.h>
#include <cstring>
#include <utility>
#include <algorithm>
namespace mmqt {
namespace {
quint32 u32(const QByteArray &b, int i) { return qFromLittleEndian<quint32>(b.constData()+i); }
quint16 u16(const QByteArray &b, int i) { return qFromLittleEndian<quint16>(b.constData()+i); }
QString fixed(const QByteArray &b, int start, int n) { auto s=b.mid(start,n); const auto end=s.indexOf('\0'); if(end>=0) s.truncate(end); return QString::fromLatin1(s); }
constexpr int hwlHeaderSize = 36;

QSize hwlDimensions(const QByteArray &header) {
    if (header.size() < hwlHeaderSize) return {};
    const auto width = u32(header, 20), height = u32(header, 24);
    if (!width || !height || width > 8192 || height > 8192 || quint64(width)*height > 16*1024*1024) return {};
    return QSize(width, height);
}

LodIndex readHwlDirectory(QFile &file, qint64 table) {
    auto invalid = [](const QString &message) { LodIndex index; index.error = message; return index; };
    if (table < 8 || table > file.size()-4 || !file.seek(table)) return invalid("Invalid HWL directory offset.");
    const auto countBytes = file.read(4);
    if (countBytes.size() != 4) return invalid("Incomplete HWL directory.");
    const qint64 count = u32(countBytes, 0);
    if (count > 200000 || count*24 > file.size()-table-4) return invalid("Invalid HWL directory length.");
    // The directory stores all 20-byte names first, then all absolute offsets.
    const auto directory = file.read(count*24);
    if (directory.size() != count*24) return invalid("Incomplete HWL directory.");
    LodIndex index;
    index.kind = "hwl";
    QSet<QString> names;
    for (int i = 0; i < count; ++i) {
        const auto name = fixed(directory, i*20, 20);
        const auto key = name.toCaseFolded();
        if (name.isEmpty() || names.contains(key)) return invalid("Invalid or repeated HWL name: " + name);
        names.insert(key);
        const qint64 offset = u32(directory, count*20 + i*4);
        if (offset < 8 || offset > table-hwlHeaderSize || !file.seek(offset)) return invalid("Invalid HWL offset: " + name);
        const auto header = file.read(hwlHeaderSize);
        const auto dimensions = hwlDimensions(header);
        if (!dimensions.isValid()) return invalid("Invalid HWL texture dimensions: " + name);
        const qint64 expanded = qint64(dimensions.width())*dimensions.height()*2;
        const qint64 packed = u32(header, 0);
        const auto size = hwlHeaderSize + (packed ? packed : expanded);
        if (size > table-offset) return invalid("Incomplete HWL texture: " + name);
        index.entries.append({name, offset, size, hwlHeaderSize+expanded, {}, directory.mid(i*20, 20)});
    }
    return index;
}

}
bool isSpecialArchive(const QString &path) { const auto ext=QFileInfo(path).suffix().toLower(); return ext=="lwd" || ext=="hwl"; }
bool supportsDirectoryRepair(const QString &path) {
    if (QFileInfo(path).suffix().compare("lod", Qt::CaseInsensitive) != 0) return false;
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly)) return false;
    return file.read(4) == QByteArray("LOD\0", 4);
}
LodIndex readLodIndex(const QString &path, LodDirectoryOrder *repair) {
    LodIndex out; QFile file(path);
    auto fail=[&](const QString &e){ out.entries.clear(); out.error=e; return out; };
    if(!file.open(QIODevice::ReadOnly)) return fail(file.errorString());
    const auto header=file.read(288);
    if (!repair && header.startsWith("D3DT") && header.size() >= 8 && QFileInfo(path).suffix().compare("hwl", Qt::CaseInsensitive) == 0)
        return readHwlDirectory(file, u32(header, 4));
    if(header.size()<92 || header.left(4)!=QByteArray("LOD\0",4)) return fail("Not a recognized LOD container.");
    qint64 base=0, table=0, count=0, stride=0;
    const auto version=fixed(header,4,80).toUpper();
    if(header.size()>=288 && (version.startsWith("MMVI") || version.startsWith("GAMEMMVI"))) {
        if(u32(header,172)!=1) return fail("Multi-directory LOD is not supported by the native reader.");
        out.kind=fixed(header,256,16).toLower(); out.nameSize=version.startsWith("MMVIII")?64:16;
        stride=out.nameSize==64?76:32; table=base=u32(header,272); count=u16(header,284);
        if(table<288) return fail("Invalid MM LOD directory offset.");
    } else if(u32(header,4)==200) { out.kind="heroes"; out.nameSize=16; table=92; stride=32; count=u32(header,8); }
    else return fail("Unsupported LOD version.");
    if(count>200000 || table>file.size() || count*stride>file.size()-table || !file.seek(table)) return fail("Invalid LOD directory.");
    const auto directory=file.read(count*stride); if(directory.size()!=count*stride) return fail("Incomplete directory.");
    qint64 chapterEnd = file.size();
    QMap<QByteArray, QByteArray> records;
    // MM offsets are chapter-relative. Heroes III uses absolute file offsets.
    if (repair && base != 0) {
        const qint64 chapterSize = u32(header, 276);
        if (chapterSize < directory.size() || chapterSize > file.size() - table)
            return fail("Invalid LOD chapter length.");
        chapterEnd = table + chapterSize;
    }
    QSet<QString> names;
    for(qint64 i=0;i<count;++i) {
        const auto row=directory.mid(i*stride,stride); LodEntry e;
        e.name=fixed(row,0,out.nameSize); e.offset=base+u32(row,out.nameSize); e.size=u32(row,out.nameSize+4);
        e.nameField=row.left(out.nameSize);
        e.directoryFields=row.mid(out.nameSize+8);
        if(base == 0) { e.unpackedSize=e.size; if(u32(row,28)) e.size=u32(row,28); }
        if (e.name.isEmpty() || e.offset < table + count*stride || e.offset > chapterEnd || e.size > chapterEnd - e.offset)
            return fail("Invalid LOD entry: " + e.name);
        if (repair) {
            const auto end = row.indexOf('\0');
            if (end < 0 || end >= out.nameSize) return fail("Unterminated LOD entry name: " + e.name);
            auto key = row.left(end);
            for (char &ch : key)
                if (ch >= 'A' && ch <= 'Z') ch += 'a' - 'A';
            if (records.contains(key)) return fail("Duplicate LOD directory name: " + e.name);
            records.insert(key, row);
        } else {
            const auto key = e.name.toCaseFolded();
            if (names.contains(key)) return fail("Duplicate LOD entry: " + e.name);
            names.insert(key);
        }
        out.entries.append(e);
    }
    if (repair) {
        repair->offset = table;
        repair->original = directory;
        repair->sorted.clear();
        repair->sorted.reserve(directory.size());
        for (const auto &record : records) repair->sorted += record;
    }
    return out;
}
QList<PaletteResource> paletteResources(const QString &archive) {
    QList<PaletteResource> out; const QFileInfo target(archive);
    const QRegularExpression re(QStringLiteral("^pal([0-9]+)$"),QRegularExpression::CaseInsensitiveOption);
    auto peers=QDir(target.absolutePath()).entryInfoList({"bitmaps.lod","*.bitmaps.lod"},QDir::Files,QDir::Name);
    std::sort(peers.begin(),peers.end(),[](const QFileInfo &a,const QFileInfo &b){return a.fileName()<b.fileName();});
    // Base first, patches afterwards, like mmarch. Keep all sources visible.
    for(int pass=0;pass<2;++pass) for(const auto &peer:peers) {
        const auto n=peer.fileName().toLower(); const bool base=n=="bitmaps.lod";
        if((pass==0)!=base || (!base && !n.endsWith(".bitmaps.lod"))) continue;
        const auto index=readLodIndex(peer.absoluteFilePath());
        if(!index.error.isEmpty() || !index.kind.startsWith("bitmaps")) continue;
        for(const auto &entry:index.entries) {
            const auto m=re.match(entry.name); if(!m.hasMatch()) continue;
            bool ok=false; const int id=m.captured(1).toInt(&ok);
            if(!ok || id>32767) continue;
            const int start=index.nameSize+32;
            const auto h=readLodBytes(peer.absoluteFilePath(),entry,0,start);
            if(h.size()!=start || u32(h,index.nameSize)!=0) continue;
            const qint64 packed=u32(h,index.nameSize+4), unpacked=u32(h,index.nameSize+24);
            if(packed>entry.size-start || packed>1024*1024 || unpacked>1024*1024) continue;
            QByteArray rgb;
            if(!packed) rgb=readLodBytes(peer.absoluteFilePath(),entry,start,768);
            else {
                rgb=readLodBytes(peer.absoluteFilePath(),entry,start,packed);
                if(rgb.size()!=packed) continue;
                if(unpacked) {
                    QByteArray decoded(unpacked,'\0'); uLongf len=unpacked;
                    if(::uncompress(reinterpret_cast<Bytef*>(decoded.data()),&len,reinterpret_cast<const Bytef*>(rgb.constData()),rgb.size())!=Z_OK || len!=uLongf(unpacked)) continue;
                    rgb=std::move(decoded);
                }
            }
            if(rgb.size()>=768) out.append({id,peer.absoluteFilePath(),entry.name,rgb.left(768)});
        }
    }
    return out;
}
QMap<int,QStringList> availablePalettes(const QString &archive) {
    QMap<int,QStringList> out;
    for(const auto &p:paletteResources(archive)) out[p.id].append(QFileInfo(p.archive).fileName());
    return out;
}
QByteArray readLodBytes(const QString &path,const LodEntry &entry,qint64 start,qint64 count) {
    QFile f(path); if(start<0 || count<0 || start>entry.size || entry.offset<0 || !f.open(QIODevice::ReadOnly) || entry.offset>f.size() || entry.size>f.size()-entry.offset || !f.seek(entry.offset+start)) return {};
    return f.read(qMin(count,entry.size-start));
}
PictureInfo readPictureInfo(const LodIndex &index,const QByteArray &h,qint64 storedSize) {
    PictureInfo info; const int n=index.nameSize;
    if (index.kind == "hwl") {
        info.dimensions = hwlDimensions(h);
        info.fullColor = info.dimensions.isValid();
        return info;
    }
    if(index.kind.startsWith("sprites") && h.size()>=32) {
        const int w=u16(h,16),height=u16(h,18); const qint64 payload=u32(h,12);
        if(w>0 && height>0 && w<=8192 && height<=8192 && 32+qint64(height)*8+payload<=storedSize) { info.dimensions=QSize(w,height); info.palette=qint16(u16(h,20)); }
    } else if((index.kind.startsWith("bitmaps") || index.kind.startsWith("icons") || index.kind.startsWith("language")) && n>0 && h.size()>=n+32) {
        const int w=u16(h,n+8),height=u16(h,n+10); const auto pixels=u32(h,n),packed=u32(h,n+4),unpacked=u32(h,n+24);
        if(w>0 && height>0 && pixels>0 && qint64(n)+32+packed<=storedSize) {
            if(pixels==quint64(w)*height) { info.dimensions=QSize(w,height); info.palette=qint16(u16(h,n+20)); }
            if(u16(h,n+20)==0 && quint64(unpacked?unpacked:packed)>quint64(pixels)*2 && u16(h,n+12)<=13 && u16(h,n+14)<=13 && pixels==quint64(1<<u16(h,n+12))*(1<<u16(h,n+14))) {
                info.fullColor=true; info.palette=0; info.dimensions=QSize(1<<u16(h,n+12),1<<u16(h,n+14));
            }
        }
    }
    return info;
}
QImage decodeIndexed(const QString &path,const LodIndex &index,const LodEntry &entry) {
    if(index.kind.startsWith("sprites") || index.nameSize<=0) return {};
    const auto h=readLodBytes(path,entry,0,96); const auto info=readPictureInfo(index,h,entry.size);
    if(!info.dimensions.isValid() || info.fullColor) return {};
    const int n=index.nameSize,w=info.dimensions.width(),height=info.dimensions.height();
    const qint64 packed=u32(h,n+4),unpacked=u32(h,n+24),total=unpacked?unpacked:packed;
    const qint64 pixels=qint64(w)*height;
    if(packed<=0 || total<pixels || total>32*1024*1024 || packed>32*1024*1024 || entry.size<n+32+packed+768) return {};
    auto data=readLodBytes(path,entry,n+32,packed);
    const auto palette=readLodBytes(path,entry,n+32+packed,768);
    if(data.size()!=packed || palette.size()!=768) return {};
    if(unpacked) { QByteArray decoded(total,'\0'); uLongf len=total;
        if(::uncompress(reinterpret_cast<Bytef*>(decoded.data()),&len,reinterpret_cast<const Bytef*>(data.constData()),data.size())!=Z_OK || len!=uLongf(total)) return {};
        data=std::move(decoded);
    }
    QImage img(w,height,QImage::Format_Indexed8); if(img.isNull()) return {};
    QList<QRgb> colors; colors.reserve(256);
    for(int i=0;i<768;i+=3) colors << qRgb(uchar(palette[i]),uchar(palette[i+1]),uchar(palette[i+2]));
    img.setColorTable(colors);
    for(int y=0;y<height;++y) memcpy(img.scanLine(y),data.constData()+qint64(y)*w,w);
    return img;
}
QImage decodeHwl(const QString &path, const LodEntry &entry, QString &error) {
    const auto header = readLodBytes(path, entry, 0, hwlHeaderSize);
    const auto size = hwlDimensions(header);
    if (!size.isValid()) { error = "Invalid HWL dimensions."; return {}; }
    const int bytes = size.width()*size.height()*2;
    const auto packed = u32(header, 0);
    const qint64 stored = packed ? packed : bytes;
    if (stored != entry.size-hwlHeaderSize || stored > qint64(compressBound(bytes))) {
        error = "Invalid HWL texture size."; return {};
    }
    auto pixels = readLodBytes(path, entry, hwlHeaderSize, stored);
    if (pixels.size() != stored) { error = "Incomplete HWL texture."; return {}; }
    if (packed) {
        QByteArray decoded(bytes, Qt::Uninitialized);
        uLongf length = bytes;
        if (uncompress(reinterpret_cast<Bytef *>(decoded.data()), &length,
                       reinterpret_cast<const Bytef *>(pixels.constData()), packed) != Z_OK || length != uLongf(bytes)) {
            error = "Invalid compressed HWL texture."; return {};
        }
        pixels = std::move(decoded);
    }
    QImage image(size, QImage::Format_ARGB32);
    if (image.isNull()) { error = "Cannot allocate HWL texture."; return {}; }
    const auto expand = [](int value) { return (value << 3) | (value >> 2); };
    for (int y = 0; y < size.height(); ++y) {
        auto *row = reinterpret_cast<QRgb *>(image.scanLine(y));
        for (int x = 0; x < size.width(); ++x) {
            const auto pixel = u16(pixels, 2*(y*size.width()+x));
            row[x] = qRgba(expand((pixel >> 10) & 31), expand((pixel >> 5) & 31),
                           expand(pixel & 31), (pixel & 0x8000) ? 255 : 0);
        }
    }
    return image;
}
QImage decodeLwd(const QString &path,const LodIndex &index,const LodEntry &entry,QString &error,bool applyColorKey) {
    const auto h=readLodBytes(path,entry,0,96); const auto info=readPictureInfo(index,h,entry.size);
    if(!info.fullColor) { error="Not a recognized full-color LWD texture."; return {}; }
    const int n=index.nameSize; const qint64 packed=u32(h,n+4),unpacked=u32(h,n+24);
    const qint64 bytes=qint64(info.dimensions.width())*info.dimensions.height()*3;
    const qint64 total=unpacked?unpacked:packed;
    if(bytes<=0 || total<bytes || total>96*1024*1024 || packed>96*1024*1024) { error="Invalid or oversized LWD texture."; return {}; }
    auto data=readLodBytes(path,entry,n+32,packed);
    if(data.size()!=packed) { error="Incomplete LWD texture."; return {}; }
    if(unpacked) { QByteArray decoded(total, '\0'); uLongf len=total;
        if(::uncompress(reinterpret_cast<Bytef*>(decoded.data()),&len,reinterpret_cast<const Bytef*>(data.constData()),data.size())!=Z_OK || len!=uLongf(total)) { error="Invalid compressed LWD texture."; return {}; } data=std::move(decoded); }
    // LWD stores tightly packed 24-bit Windows bitmap colors (BGR). No guessed alpha.
    QImage img(info.dimensions,QImage::Format_BGR888); if(img.isNull()) { error="Cannot allocate texture."; return {}; }
    const auto row=info.dimensions.width()*3;
    for(int y=0;y<img.height();++y) memcpy(img.scanLine(y),data.constData()+qint64(y)*row,row);
    if (applyColorKey) {
        const auto key = readLodBytes(path, entry, n+32+packed, 4);
        if (key.size() == 4 && u32(key, 0) <= 0xffffff) {
            const QRgb opaqueKey = 0xff000000 | u32(key, 0);
            img = img.convertToFormat(QImage::Format_ARGB32);
            if (img.isNull()) { error = "Cannot allocate color-key texture."; return {}; }
            for (int y = 0; y < img.height(); ++y) {
                auto *pixels = reinterpret_cast<QRgb *>(img.scanLine(y));
                for (int x = 0; x < img.width(); ++x)
                    if (pixels[x] == opaqueKey) pixels[x] &= 0xffffff;
            }
        }
    }
    return img;
}
}
