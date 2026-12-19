#pragma once
#include <QByteArray>
#include <QImage>
#include <QVector>
#include <QString>
#include <QStringList>
#include <QList>
#include <atomic>
#include <memory>
#include "SmackerClip.h"
#ifdef MMQT_ENABLE_3D
#include "maps/MapScene.h"
#endif
namespace mmqt {
QString previewEncoding(const QByteArray &bytes, const QString &selection, bool truncated = false);
struct WaveInfo {
    QString codec;
    int sampleRate=0, channels=0, bits=0;
    bool valid() const {return sampleRate>0 && channels>0;}
};
WaveInfo waveInfo(const QByteArray &bytes);
struct PreviewData {
#ifdef MMQT_ENABLE_3D
    std::shared_ptr<const MapScene> map;
#endif
    WaveInfo originalAudio;
    int fontHeight=0,fontGlyphs=0,fontFirst=0,fontLast=0;
    std::shared_ptr<const SmackerClip> smacker;
    QString name, error, paletteStatus;
    QImage image;
    QByteArray bytes;
    QVector<float> peaks;
    bool bink = false, directBink = false;
    double originalFps = 0;
    bool audio = false, video = false, directSmacker = false, expectsAudio = false, cachedVideo = false;
    QSize originalSize;
    qint64 size = 0;
    qint64 videoDurationMs = 0; // Original SMK picture timeline, independent of audio.
    int palette = -1;
    bool fullColor = false;
    bool text = false, truncated = false, cancelled = false;
    int costKiB() const;
};
QImage decodeFontAtlas(const QByteArray &bytes, int &height, int &glyphs, int &first, int &last);
QVector<float> wavePeaks(const QByteArray &wav);
// Testable near-EOF decision for the optional low-latency playback loop.
qint64 smackerDurationUs(const QByteArray &header);
bool nearVideoLoopEnd(qint64 duration, qint64 position, qint64 sampleAgeMs, double rate = 1.0);
QString previewEntryKey(const QString &archiveKey, const QString &name);
QString previewKey(const QString &backend, const QString &archive, const QString &name);
PreviewData loadPreview(const QString &backend, const QString &archive, const QString &name, const std::shared_ptr<std::atomic_bool> &cancel = {}, bool thumbnail = false, bool forceVideoConversion = false);
QList<PreviewData> loadThumbnails(const QString &backend,const QString &archive,const QStringList &names,const std::shared_ptr<std::atomic_bool> &cancel = {});
bool clearVideoCache();
bool isArchivePath(const QString &path);
}
