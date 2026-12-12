#include "TextureTransfer.h"
#include <QFile>
#include <QTemporaryFile>
#include <QCryptographicHash>
#include <cstring>
#include <QSet>
#include <QtEndian>
#include <limits>

namespace mmqt {
namespace {
bool copyRange(QFile &input, QFile &output, qint64 offset, qint64 size,
               const std::shared_ptr<std::atomic_bool> &cancel) {
    if (!input.seek(offset)) return false;
    while (size > 0) {
        if (cancel && cancel->load()) return false;
        const auto bytes = input.read(qMin(size, qint64(1024*1024)));
        if (bytes.isEmpty() || output.write(bytes) != bytes.size()) return false;
        size -= bytes.size();
    }
    return true;
}

constexpr quint32 noColorKey = 0x1fffffff;

QByteArray convertTexture(const QString &path, const LodIndex &from, const LodEntry &entry,
                          const LodIndex &to, LodEntry &result, QString &error) {
    const bool toHwl = to.kind == "hwl";
    const int nameSize = toHwl ? 20 : to.nameSize;
    const auto name = entry.name.toLatin1();
    if (name.size() >= nameSize) { error = "Name exceeds the destination format's limit."; return {}; }
    result.name = entry.name;
    result.nameField = name.leftJustified(nameSize, '\0');
    const auto sourceHeader = readLodBytes(path, entry, 0, 96);
    const auto info = readPictureInfo(from, sourceHeader, entry.size);
    if (!info.dimensions.isValid()) { error = "The selected resource has no texture pixels."; return {}; }
    QImage image;
    int baseWidth, baseHeight;
    if (toHwl) {
        if (info.fullColor) {
            image = decodeLwd(path, from, entry, error, true);
        } else {
            image = decodeIndexed(path, from, entry);
            // Indexed LWD resources use the same palette convention as bitmap LODs.
            if (!image.isNull()) {
                const auto first = image.color(0) & 0xffffff;
                if (first == 0xff00ff || first == 0xfc00fc || first == 0x00ffff || first == 0x00fcfc)
                    image.setColor(0, image.color(0) & 0xffffff);
            }
        }
        baseWidth = qFromLittleEndian<quint16>(sourceHeader.constData()+from.nameSize+8);
        baseHeight = qFromLittleEndian<quint16>(sourceHeader.constData()+from.nameSize+10);
    } else {
        image = decodeHwl(path, entry, error);
        const auto w = qFromLittleEndian<quint32>(sourceHeader.constData()+4);
        const auto h = qFromLittleEndian<quint32>(sourceHeader.constData()+8);
        if (!w || !h || w > 65535 || h > 65535) { error = "HWL base dimensions exceed the LWD format."; return {}; }
        baseWidth = w;
        baseHeight = h;
    }
    if (image.isNull()) { if (error.isEmpty()) error = "Cannot decode source texture."; return {}; }
    const int width = image.width(), height = image.height();
    if (qint64(width)*height > 16*1024*1024) { error = "Texture exceeds the conversion size limit."; return {}; }
    if (!toHwl && ((width & (width-1)) || (height & (height-1)) || width > 8192 || height > 8192)) {
        error = "LWD needs power-of-two texture dimensions up to 8192."; return {};
    }
    image = image.convertToFormat(QImage::Format_ARGB32);
    if (image.isNull()) { error = "Cannot allocate conversion image."; return {}; }
    QByteArray pixels(width*height*(toHwl ? 2 : 3), Qt::Uninitialized);
    auto *out = reinterpret_cast<uchar *>(pixels.data());
    bool transparent = false;
    for (int y = 0; y < height; ++y) {
        const auto *row = reinterpret_cast<const QRgb *>(image.constScanLine(y));
        for (int x = 0; x < width; ++x) {
            const QRgb p = row[x];
            if (toHwl) {
                const bool opaque = qAlpha(p) != 0;
                const quint16 value = (opaque ? 0x8000 : 0) | ((qRed(p)>>3)<<10) | ((qGreen(p)>>3)<<5) | (qBlue(p)>>3);
                qToLittleEndian(value, out);
                out += 2;
            } else {
                // 252 cannot occur in an expanded 5-bit channel. This key is collision-free.
                const auto rgb = qAlpha(p) ? p : 0xfc00fc;
                transparent |= !qAlpha(p);
                *out++ = qBlue(rgb); *out++ = qGreen(rgb); *out++ = qRed(rgb);
            }
        }
    }
    const auto packed = qCompress(pixels).mid(4);
    if (packed.isEmpty()) { error = "Cannot compress converted texture."; return {}; }
    if (toHwl) {
        QByteArray header(36, '\0');
        auto put = [&](int offset, int value) { qToLittleEndian<quint32>(value, header.data()+offset); };
        put(0, packed.size()); put(4, baseWidth); put(8, baseHeight);
        put(12, baseWidth); put(16, baseHeight); put(20, width); put(24, height);
        result.unpackedSize = header.size()+pixels.size();
        return header+packed;
    }
    QByteArray header = result.nameField + QByteArray(32, '\0');
    auto *fields = header.data()+nameSize;
    qToLittleEndian<quint32>(width*height, fields);
    qToLittleEndian<quint32>(packed.size(), fields+4);
    qToLittleEndian<quint16>(baseWidth, fields+8);
    qToLittleEndian<quint16>(baseHeight, fields+10);
    qToLittleEndian<quint16>(qCountTrailingZeroBits(quint32(width)), fields+12);
    qToLittleEndian<quint16>(qCountTrailingZeroBits(quint32(height)), fields+14);
    qToLittleEndian<quint16>(width-1, fields+16);
    qToLittleEndian<quint16>(height-1, fields+18);
    qToLittleEndian<quint32>(pixels.size(), fields+24);
    qToLittleEndian<quint32>(0x12, fields+28);
    QByteArray key(4, '\0');
    qToLittleEndian<quint32>(transparent ? 0xfc00fc : noColorKey, key.data());
    result.directoryFields = QByteArray(nameSize == 64 ? 4 : 8, '\0');
    return header+packed+key;
}

}

QString writeTextureTransfer(const QString &work, const QString &destination, const QString &source,
                             const QStringList &names, QList<ConvertedTexture> &converted,
                             const std::shared_ptr<std::atomic_bool> &cancel) {
    const auto target = readLodIndex(destination);
    if (!target.error.isEmpty()) return target.error;
    const bool hwl = target.kind == "hwl" && target.nameSize == 0;
    if (!hwl && target.kind != "bitmaps") return "Select a bitmap LOD/LWD or a hardware texture HWL.";
    QFile original(destination), incoming(source), output(work);
    if (!original.open(QIODevice::ReadOnly)) return original.errorString();
    const auto header = original.peek(288);
    if (header.size() < (hwl ? 8 : 288)) return "Incomplete destination texture header.";
    const int nameSize = hwl ? 20 : target.nameSize;
    const int stride = nameSize == 64 ? 76 : 32;
    struct Record { QFile *file; LodEntry entry; };
    QMap<QByteArray, Record> records; // Game lookup uses a case-insensitively sorted directory.
    for (const auto &entry : target.entries)
        records.insert(entry.name.toLatin1().toLower(), {&original, entry});

    QTemporaryFile spool;
    QSet<QString> selected;
    for (const auto &name : names) selected.insert(name.toCaseFolded());
    if (source.isEmpty()) {
        for (const auto &name : names)
            if (!records.remove(name.toLatin1().toLower())) return "Resource missing from source: " + name;
    } else {
        const auto index = readLodIndex(source);
        if (!index.error.isEmpty()) return index.error;
        const bool convert = index.kind != target.kind &&
            ((hwl && index.kind == "bitmaps" && source.endsWith(".lwd", Qt::CaseInsensitive)) ||
             (index.kind == "hwl" && destination.endsWith(".lwd", Qt::CaseInsensitive)));
        if ((index.kind == "hwl" && index.nameSize != 0) || (!convert && (index.kind != target.kind || index.nameSize != target.nameSize)))
            return "Choose matching bitmap archives, two HWL caches, or an LWD/HWL pair for image conversion.";
        if (convert && !spool.open()) return spool.errorString();
        if (!incoming.open(QIODevice::ReadOnly)) return incoming.errorString();
        for (const auto &entry : index.entries) {
            if (!selected.remove(entry.name.toCaseFolded())) continue;
            if (cancel && cancel->load()) return "Transfer cancelled.";
            const auto key = entry.name.toLatin1().toLower();
            if (!convert) {
                records.insert(key, {&incoming, entry});
                continue;
            }
            LodEntry replacement;
            QString error;
            auto bytes = convertTexture(source, index, entry, target, replacement, error);
            if (bytes.isEmpty()) return entry.name + ": " + error;
            const auto previous = records.constFind(key);
            if (hwl && previous != records.cend()) {
                const auto frame = readLodBytes(destination, previous->entry, 0, 36);
                if (frame.size() != 36) return "Cannot read existing HWL frame placement.";
                if (frame.mid(4, 8) == bytes.mid(4, 8)) {
                    // Keep the target frame's bounds and offsets when replacing its artwork.
                    bytes.replace(12, 8, frame.mid(12, 8));
                    bytes.replace(28, 8, frame.mid(28, 8));
                }
            }
            replacement.offset = spool.pos();
            replacement.size = bytes.size();
            if (spool.write(bytes) != bytes.size()) return spool.errorString();
            converted.append({replacement, QCryptographicHash::hash(bytes, QCryptographicHash::Sha256)});
            records.insert(key, {&spool, replacement});
        }
        if (!selected.isEmpty()) return "Selected resource missing from source.";
    }

    if (records.size() > (hwl ? 200000 : 65535)) return "Too many resources for this directory.";
    const qint64 table = hwl ? 8 : qFromLittleEndian<quint32>(header.constData()+272);
    const qint64 directorySize = hwl ? 4+24*records.size() : stride*records.size();
    qint64 position = hwl ? 8 : directorySize; // HWL offsets are absolute, LOD offsets are chapter-relative.
    QByteArray directory(directorySize, '\0');
    if (hwl) qToLittleEndian<quint32>(records.size(), directory.data());
    int i = 0;
    for (const auto &record : records) {
        const auto &entry = record.entry;
        if (position + entry.size > std::numeric_limits<quint32>::max()) return "Archive exceeds the format's offset limit.";
        auto *row = directory.data() + (hwl ? 4+i*20 : i*stride);
        memcpy(row, entry.nameField.constData(), nameSize);
        if (hwl) {
            qToLittleEndian<quint32>(position, directory.data()+4+20*records.size()+4*i);
        } else {
            qToLittleEndian<quint32>(position, row+nameSize);
            qToLittleEndian<quint32>(entry.size, row+nameSize+4);
            memcpy(row+nameSize+8, entry.directoryFields.constData(), entry.directoryFields.size());
        }
        position += entry.size;
        ++i;
    }
    if (!output.open(QIODevice::WriteOnly | QIODevice::Truncate)) return output.errorString();
    QByteArray prefix = header.left(hwl ? 8 : 288);
    qint64 oldEnd;
    if (hwl) {
        oldEnd = qFromLittleEndian<quint32>(prefix.constData()+4) + 4LL + 24LL*target.entries.size();
        qToLittleEndian<quint32>(position, prefix.data()+4);
    } else {
        oldEnd = table + qFromLittleEndian<quint32>(prefix.constData()+276);
        if (oldEnd > original.size() || oldEnd < table+target.entries.size()*stride)
            return "Invalid bitmap chapter length.";
        for (const auto &entry : target.entries)
            if (entry.offset+entry.size > oldEnd) return "Resource extends past bitmap chapter.";
        qToLittleEndian<quint32>(position, prefix.data()+276);
        qToLittleEndian<quint16>(records.size(), prefix.data()+284);
    }
    if (output.write(prefix) != prefix.size() ||
        !copyRange(original, output, prefix.size(), table-prefix.size(), cancel) ||
        (!hwl && output.write(directory) != directory.size())) return "Cannot stage texture directory.";
    for (const auto &record : records)
        if (!copyRange(*record.file, output, record.entry.offset, record.entry.size, cancel))
            return "Could not copy stored texture: " + record.entry.name;
    if ((hwl && output.write(directory) != directory.size()) ||
        !copyRange(original, output, oldEnd, original.size()-oldEnd, cancel) || !output.flush())
        return "Could not finish staged texture archive.";
    return {};
}
}
