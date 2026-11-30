#pragma once
#include "LodReader.h"
#include "ArchiveBackend.h"
#include <QHash>
namespace mmqt {
// MM6–8 SND, not Heroes III SND. Read-only, bounded preview path.
LodIndex readSndIndex(const QString &path);
QByteArray readSndWave(const QString &path, const LodEntry &entry, QString &error);
bool isWave(const QByteArray &data);
// MM7/MM8 and Heroes III offset-table VID format. Other layouts use mmarch.
LodIndex readVidIndex(const QString &path);
bool isSmacker(const QByteArray &data);
bool isBink(const QByteArray &data);
QString archiveTypeName(const QString &path);
QString archiveTypeDescription(const QString &type);
QSize fitImageSize(const QSize &image, const QSize &viewport);
QHash<QString,ResourceStats> resourceStats(const QString &path);
QHash<QString,QString> resourceExtensions(const QString &path);
}
