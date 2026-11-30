#include "Animation.h"
#include <QRegularExpression>
#include <QMap>
#include <QLocale>
#include <QFileInfo>
#include <QSet>
namespace mmqt {
bool isAnimationImage(const QString &archive, const QString &name, const QString &inferredType) {
    const auto archiveExt = QFileInfo(archive).suffix().toLower();
    if (archiveExt == "snd" || archiveExt == "vid") return false;
    static const QSet<QString> imageTypes{"bmp", "png", "jpg", "jpeg", "gif", "webp", "ico", "pcx", "tga"};
    const auto ext = QFileInfo(name).suffix().toLower();
    // Prefer an explicit extension, then the type inferred by the native reader.
    return imageTypes.contains(ext.isEmpty() ? inferredType.toLower() : ext);
}

QString readableSize(qint64 bytes) {
    if(bytes<0) return QStringLiteral("—");
    // Explicit binary units, consistent with the original byte counts.
    double n=double(bytes); const char *units[]={"B","KiB","MiB","GiB","TiB"}; int i=0;
    while(n>=1024 && i<4) { n/=1024; ++i; }
    return QLocale().toString(n,'f',i?2:0)+" "+QString::fromLatin1(units[i]);
}
namespace {
struct Frame { QString group; int number=-1, step=1; };
Frame parse(QString name) {
    name=name.toLower(); if(name.endsWith(".bmp")) name.chop(4);
    // Most specific first: monster action and direction are part of the key.
    static const QRegularExpression monster("^(m[0-9]+[a-z][a-z])([0-9]+)$");
    static const QRegularExpression spell("^((?:sp|spell)[0-9]+[a-z])([0-9]+)$");
    static const QRegularExpression splash("^(splash)([0-9]+)$");
    static const QRegularExpression letter("^([a-z][a-z0-9]*[0-9])([a-z])$");
    for(const auto &rx:{monster,spell,splash}) {
        auto m=rx.match(name); if(!m.hasMatch()) continue;
        bool ok=false; const int number=m.captured(2).toInt(&ok); if(!ok || number>1000000) return {};
        return {m.captured(1),number,rx.pattern()==spell.pattern()?10:1};
    }
    auto m=letter.match(name); if(m.hasMatch()) return {m.captured(1),m.captured(2).at(0).unicode()-'a',1};
    return {};
}
}
QStringList animationFrames(const QStringList &entries,const QString &selected) {
    const auto seed=parse(selected); if(seed.number<0) return {};
    QMap<int,QString> frames; for(const auto &name:entries) {
        const auto f=parse(name); if(f.group==seed.group && f.step==seed.step && f.number>=0) {
            if(frames.contains(f.number)) return {}; // ambiguous duplicate
            frames.insert(f.number,name);
        }
    }
    if(!frames.contains(seed.number)) return {};
    int first=seed.number,last=seed.number;
    while(frames.contains(first-seed.step)) first-=seed.step;
    while(frames.contains(last+seed.step)) last+=seed.step;
    QStringList out; for(int i=first;i<=last;i+=seed.step) out<<frames.value(i);
    return out.size()>1?out:QStringList{};
}
}
