#pragma once
#include <QByteArray>
#include <QImage>
#include <QString>
#include <QList>
#include <QMap>
#include <QStringList>
namespace mmqt {
// Read-only index for classic MM and Heroes LOD containers. No writes to archive.
struct LodEntry { QString name; qint64 offset = 0, size = 0, unpackedSize = 0; QByteArray directoryFields, nameField; };
struct LodIndex { QString kind, error; int nameSize = 0; QList<LodEntry> entries; };
// Keep complete directory records, including format-specific fields.
struct LodDirectoryOrder { qint64 offset = 0; QByteArray original, sorted; };
bool supportsDirectoryRepair(const QString &path);
LodIndex readLodIndex(const QString &path, LodDirectoryOrder *repair = nullptr);
QByteArray readLodBytes(const QString &path, const LodEntry &entry, qint64 start, qint64 count);
struct PictureInfo { QSize dimensions; int palette = -1; bool fullColor = false; };
PictureInfo readPictureInfo(const LodIndex &index, const QByteArray &header, qint64 storedSize);
QImage decodeIndexed(const QString &path, const LodIndex &index, const LodEntry &entry);
QImage decodeHwl(const QString &path, const LodEntry &entry, QString &error);
QImage decodeLwd(const QString &path, const LodIndex &index, const LodEntry &entry, QString &error, bool applyColorKey = false);
struct PaletteResource { int id = -1; QString archive, name; QByteArray rgb; };
QList<PaletteResource> paletteResources(const QString &archive);
QMap<int,QStringList> availablePalettes(const QString &archive);
bool isSpecialArchive(const QString &path);
}
