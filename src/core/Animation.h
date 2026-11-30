#pragma once
#include <QStringList>
namespace mmqt {
// Conservative, case-insensitive naming families. Only contiguous frames with
// the family's expected increment are joined; isolated numbered objects are not.
bool isAnimationImage(const QString &archive, const QString &name, const QString &inferredType = {});
QStringList animationFrames(const QStringList &entries, const QString &selected);
QString readableSize(qint64 bytes);
}
