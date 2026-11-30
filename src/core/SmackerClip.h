#pragma once
#include <QByteArray>
#include <QImage>
#include <QString>
#include <QVector>
#include <atomic>
#include <memory>
namespace mmqt {
struct SmackerClip {
    QVector<QImage> frames;
    QByteArray pcm;
    double frameUs=0;
    int rate=0, channels=0, bits=0, logicalFrames=0;
    bool ring=false;
    bool bink=false; // shared buffered playback, not a change to Smacker decoding
    qint64 durationUs() const;
    qint64 memoryBytes() const;
};
// Bounded, eager decode for short previews, invoked only on worker threads.
std::shared_ptr<const SmackerClip> decodeSmacker(const QByteArray &bytes, const std::shared_ptr<std::atomic_bool> &cancel, QString &error, bool thumbnail=false);
// Finds an audio repeat around the logical/physical ring boundary; otherwise uses nominal duration.
int smackerCycleSamples(const QByteArray &pcm,int channels,int bits,int rate,double frameUs,int logicalFrames,bool ring,int &cycleFrames);
}
