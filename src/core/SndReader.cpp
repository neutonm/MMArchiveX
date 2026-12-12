#include "SndReader.h"
#include <QFile>
#include <QFileInfo>
#include <QSet>
#include <QtEndian>
#include <zlib.h>
#include <algorithm>
namespace mmqt {
namespace {
quint32 u32(const QByteArray &b,int pos) { return qFromLittleEndian<quint32>(b.constData()+pos); }
}
bool isWave(const QByteArray &b) { return b.size()>=12 && b.startsWith("RIFF") && b.mid(8,4)=="WAVE"; }
bool isSmacker(const QByteArray &b) { return b.size()>=4 && (b.startsWith("SMK2") || b.startsWith("SMK4")); }
bool isBink(const QByteArray &b) { return b.size()>=4 && (b.startsWith("BIK") || b.startsWith("KB2")); }
LodIndex readVidIndex(const QString &path) {
    LodIndex out; out.kind="h3mm78vid"; out.nameSize=40;
    auto fail=[&](const QString &msg){ out.entries.clear(); out.error=msg; return out; };
    QFile f(path); if(!f.open(QIODevice::ReadOnly)) return fail(f.errorString());
    const auto h=f.read(4); if(h.size()!=4) return fail("Incomplete VID header.");
    const qint64 count=u32(h,0), end=4+count*44;
    if(count>200000 || end>f.size()) return fail("Invalid VID directory.");
    const auto table=f.read(count*44); if(table.size()!=count*44) return fail("Incomplete VID directory.");
    QSet<QString> names;
    for(qint64 i=0;i<count;++i) {
        const auto row=table.mid(i*44,44); auto name=row.left(40);
        const auto zero=name.indexOf('\0'); if(zero>=0) name.truncate(zero);
        const auto offset=qint64(u32(row,40));
        LodEntry e{QString::fromLatin1(name),offset,0,0};
        if(e.name.isEmpty() || names.contains(e.name.toCaseFolded()) || offset<end || offset>=f.size()) return fail("Invalid VID entry.");
        if(!QFileInfo(e.name).suffix().compare("smk",Qt::CaseInsensitive)) {
            if(!f.seek(offset) || !isSmacker(f.read(4))) return fail("Invalid Smacker offset in VID.");
        }
        if(e.name.endsWith(".bik",Qt::CaseInsensitive)||e.name.endsWith(".bk2",Qt::CaseInsensitive)) {
            if(!f.seek(offset)||!isBink(f.read(4)))return fail("Invalid Bink offset in VID.");
        }
        names.insert(e.name.toCaseFolded()); out.entries.append(e);
    }
    // Entries may be listed in filename order, not physical order. Only use
    // the declared active count; unused directory rows can remain on disk.
    QList<qsizetype> order; for(qsizetype i=0;i<out.entries.size();++i) order.append(i);
    std::sort(order.begin(),order.end(),[&](qsizetype a,qsizetype b){return out.entries[a].offset<out.entries[b].offset;});
    for(qsizetype i=0;i<order.size();++i) {
        auto &e=out.entries[order[i]];
        const qint64 next=i+1<order.size()?out.entries[order[i+1]].offset:f.size();
        if(next<=e.offset) return fail("Duplicate VID offsets.");
        e.size=next-e.offset;
    }
    return out;
}
QSize fitImageSize(const QSize &image,const QSize &viewport) {
    if(image.isEmpty() || viewport.isEmpty()) return {};
    return image.scaled(viewport,Qt::KeepAspectRatio).expandedTo(QSize(1,1));
}
LodIndex readSndIndex(const QString &path) {
    LodIndex out; out.kind="mmsnd"; out.nameSize=40;
    auto fail=[&](const QString &msg){ out.entries.clear(); out.error=msg; return out; };
    QFile f(path); if(!f.open(QIODevice::ReadOnly)) return fail(f.errorString());
    const auto h=f.read(4); if(h.size()!=4) return fail("Incomplete SND header.");
    const qint64 count=u32(h,0), end=4+count*52;
    if(count>200000 || end>f.size()) return fail("Invalid MM SND directory.");
    const auto table=f.read(count*52); if(table.size()!=count*52) return fail("Incomplete SND directory.");
    QSet<QString> names;
    for(qint64 i=0;i<count;++i) {
        const auto row=table.mid(i*52,52); auto name=row.left(40); const auto zero=name.indexOf('\0'); if(zero>=0) name.truncate(zero);
        LodEntry e{QString::fromLatin1(name),u32(row,40),u32(row,44),u32(row,48)};
        if(e.name.isEmpty() || names.contains(e.name.toCaseFolded()) || e.offset<end || e.offset>f.size() || e.size>f.size()-e.offset) return fail("Invalid MM SND entry.");
        names.insert(e.name.toCaseFolded()); out.entries.append(e);
    }
    return out;
}
QByteArray readSndWave(const QString &path,const LodEntry &entry,QString &error) {
    constexpr qint64 max=32*1024*1024;
    if(entry.size<=0 || entry.size>max || entry.unpackedSize<0 || entry.unpackedSize>max) { error="Sound exceeds 32 MiB preview limit."; return {}; }
    auto bytes=readLodBytes(path,entry,0,entry.size);
    if(bytes.size()!=entry.size) { error="Incomplete SND payload."; return {}; }
    if(entry.unpackedSize && entry.unpackedSize!=entry.size) {
        QByteArray decoded(entry.unpackedSize,'\0'); uLongf len=entry.unpackedSize;
        if(::uncompress(reinterpret_cast<Bytef*>(decoded.data()),&len,reinterpret_cast<const Bytef*>(bytes.constData()),bytes.size())!=Z_OK || len!=uLongf(entry.unpackedSize)) { error="Invalid compressed SND payload."; return {}; }
        bytes=std::move(decoded);
    }
    if(!isWave(bytes)) { error="SND payload is not RIFF/WAVE."; return {}; }
    return bytes;
}
QHash<QString,ResourceStats> resourceStats(const QString &path) {
    QHash<QString,ResourceStats> out;
    const auto ext=QFileInfo(path).suffix().toLower();
    const auto index=ext=="snd"?readSndIndex(path):ext=="vid"?readVidIndex(path):readLodIndex(path);
    if(!index.error.isEmpty()) return out;
    QFile f(path); if(!f.open(QIODevice::ReadOnly)) return out;
    for(const auto &e:index.entries) {
        ResourceStats s; s.stored=e.size;
        if(ext=="snd") s.expanded=e.unpackedSize?e.unpackedSize:e.size;
        else if(ext=="vid") s.expanded=e.size; // container itself adds no compression
        else if(index.kind=="heroes" || index.kind=="hwl") s.expanded=e.unpackedSize;
        else if(f.seek(e.offset)) {
            const auto h=f.read(qMin(qint64(96),e.size));
            const auto info=readPictureInfo(index,h,e.size);
            const auto n=index.nameSize;
            // Only report comparable sizes for validated image headers. Include
            // the same headers/palettes in both numbers, not exported BMP size.
            if(info.dimensions.isValid() && !index.kind.startsWith("sprites") && n>0 && h.size()>=n+32) {
                const qint64 packed=u32(h,n+4), raw=u32(h,n+24);
                if(packed>0 && packed<=e.size-n-32) s.expanded=raw?e.size-packed+raw:e.size;
            }
        }
        out.insert(e.name.toCaseFolded(),s);
        if(ext=="snd" && !e.name.endsWith(".wav",Qt::CaseInsensitive)) out.insert((e.name+".wav").toCaseFolded(),s);
        if(ext=="snd" && e.name.endsWith(".wav",Qt::CaseInsensitive)) out.insert(e.name.chopped(4).toCaseFolded(),s);
    }
    return out;
}
QHash<QString,QString> resourceExtensions(const QString &path) {
    QHash<QString,QString> out; const bool snd=QFileInfo(path).suffix().compare("snd",Qt::CaseInsensitive)==0;
    const bool vid=QFileInfo(path).suffix().compare("vid",Qt::CaseInsensitive)==0;
    const auto index=snd?readSndIndex(path):vid?readVidIndex(path):readLodIndex(path);
    if(!index.error.isEmpty()) return out;
    QFile f(path); if(!f.open(QIODevice::ReadOnly)) return out;
    for(const auto &entry:index.entries) {
        if(!QFileInfo(entry.name).suffix().isEmpty()) continue;
        if(index.kind=="hwl") { out.insert(entry.name.toCaseFolded(),"PNG"); continue; }
        if(snd) { out.insert(entry.name.toCaseFolded(),"WAV"); continue; }
        if(!f.seek(entry.offset)) continue;
        if(vid) { const auto magic=f.read(4); if(isSmacker(magic)) out.insert(entry.name.toCaseFolded(),"SMK"); else if(isBink(magic))out.insert(entry.name.toCaseFolded(),"BIK"); continue; }
        const auto h=f.read(qMin(qint64(96),entry.size));
        const auto info=readPictureInfo(index,h,entry.size);
        if(info.dimensions.isValid()) out.insert(entry.name.toCaseFolded(),"BMP");
    }
    return out;
}
QString archiveTypeDescription(const QString &type) {
    static const QHash<QString,QString> descriptions{
        {"mmiconslod","MM6–8 icons / UI images, text tables and events (icons.lod, events.lod)"},
        {"mm78gameslod","MM7/8 world maps and dungeons (games.lod)"},
        {"mmbitmapslod","MM6–8 indexed world textures and palette resources (bitmaps.lod)"},
        {"mmspriteslod","MM6–8 sprites: monsters, decorations and spell effects (sprites.lod)"},
        {"mm8loclod","MM8 localized resources (*.T.lod)"},
        {"mm6gameslod","MM6 world maps and dungeons (games.lod)"},
        {"mm78save","MM7/8 saved game data (.mm7, .dod or .lod)"},
        {"mm6save","MM6 saved game data (.mm6 or .lod)"},
        {"mmsnd","MM6–8 sound effects and voices (.snd)"},
        {"mm6vid","MM6 video archive (.vid)"},
        {"h3mm78vid","Heroes III / MM7–8 video archive (.vid)"},
        {"h3lod","Heroes III resource archive (.lod or .pac)"},
        {"h3snd","Heroes III sound archive (.snd)"}
    }; return descriptions.value(type,type);
}
QString archiveTypeName(const QString &path) {
    const auto ext=QFileInfo(path).suffix().toLower();
    if(ext=="snd") {const auto idx=readSndIndex(path);return idx.error.isEmpty()?QString("MM sound (mmsnd)"):QString("SND — layout not identified");}
    if(ext=="vid") {const auto idx=readVidIndex(path);return idx.error.isEmpty()?QString("MM7/8 / Heroes III video (h3mm78vid)"):QString("VID — layout not identified");}
    // Inspect directory/header, not the basename; patched archives may have arbitrary names.
    const auto idx=readLodIndex(path);
    if(!idx.error.isEmpty()) return ext.toUpper()+" — layout not identified";
    if(ext=="lwd") return "LWD textures (LOD layout)";
    if(idx.kind=="hwl") return "HWL hardware textures (D3DT)";
    if(ext=="hwl") return "HWL (LOD layout)";
    QFile f(path);QByteArray header;if(f.open(QIODevice::ReadOnly))header=f.read(84);
    const auto version=header.mid(4).toUpper(); const auto kind=idx.kind;
    if(kind=="heroes") return "Heroes III resources (h3lod)";
    if(kind.startsWith("icons")) return "MM icons / events (mmiconslod)";
    if(kind.startsWith("bitmaps")) return "MM textures / palettes (mmbitmapslod)";
    if(kind.startsWith("sprites")) return "MM sprites (mmspriteslod)";
    if(kind.startsWith("language")) return "MM8 localization (mm8loclod)";
    if(kind.startsWith("maps") || kind.startsWith("games")) {
        if(version.contains("MMVII"))return "MM7/8 maps (mm78gameslod)";
        // MM7/8 map payloads have an additional two-word header signature.
        for(const auto &entry:idx.entries) {
            const auto suffix=QFileInfo(entry.name).suffix().toLower();
            if(suffix!="blv"&&suffix!="odm"&&suffix!="dlv"&&suffix!="ddm")continue;
            if(entry.size<8||!f.seek(entry.offset))continue;
            const auto h=f.read(8);if(h.size()==8&&u32(h,0)==0x16741&&u32(h,4)==0x6969766d)return "MM7/8 maps (mm78gameslod)";
        }
        // Both modern MM6 and MM7/8 writers can emit GameMMVI/maps. Do not
        // guess a game version from that shared header.
        return "MM maps (MM6 or MM7/8 layout)";
    }
    if(kind.startsWith("chapter")) return version.contains("MMVII") ? "MM7/8 save (mm78save)" : "MM6 save (mm6save)";
    return kind.isEmpty()?QString("MM LOD — subtype unknown"):QString("MM LOD (%1)").arg(kind);
}

}
