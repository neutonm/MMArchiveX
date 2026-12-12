#pragma once
#include "LodReader.h"
#include <atomic>
#include <memory>

namespace mmqt {
struct ConvertedTexture { LodEntry entry; QByteArray hash; };

// Rebuild a private staging file from the destination and selected source records.
// An empty source path removes the selected records from the destination.
QString writeTextureTransfer(const QString &work, const QString &destination, const QString &source,
                             const QStringList &names, QList<ConvertedTexture> &converted,
                             const std::shared_ptr<std::atomic_bool> &cancel);
}
