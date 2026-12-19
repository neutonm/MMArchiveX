#include <QStringDecoder>
#include "Preview.h"
#include "MMArchBackend.h"
#include "LodReader.h"
#include "SndReader.h"
#include <QStandardPaths>
#include <QtEndian>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QImageReader>
#include <QProcess>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonArray>
#include <QTemporaryDir>
#include <QDateTime>
#include <QElapsedTimer>
#include <QSet>
#include <QSettings>
#include <QSaveFile>
#include <QLockFile>
#include <QCryptographicHash>
#include <limits>
#include <algorithm>
#include <cstdlib>
#include <utility>
#include <QHash>
#include <QStorageInfo>
namespace mmqt {
QString previewEncoding(const QByteArray &bytes, const QString &selection, bool truncated) {
    if (selection != "Auto") return selection;
    if (bytes.startsWith("\xef\xbb\xbf")) return "UTF-8";

    // A preview can end partway through a UTF-8 character.
    QStringDecoder utf8(QStringDecoder::Utf8, truncated ? QStringConverter::Flags{}
                                                       : QStringConverter::Flag::Stateless);
    const QString decoded = utf8.decode(bytes);
    if (!utf8.hasError() && decoded.size() != bytes.size()) return "UTF-8";

    // Accents are usually isolated in Western text. Look for runs of
    // Windows-1251 letters, allowing Latin headings and numeric columns.
    int run = 0;
    for (unsigned char ch : bytes) {
        if (ch >= 0xc0 || ch == 0xa8 || ch == 0xb8 || ch == 0xaa || ch == 0xba ||
            ch == 0xaf || ch == 0xbf || ch == 0xb2 || ch == 0xb3 || ch == 0xa5 || ch == 0xb4) {
            if (++run >= 4) return "Windows-1251";
        } else {
            run = 0;
        }
    }
    return "Windows-1252";
}

// MM6/7/8 single-byte bitmap fonts: 32-byte header, 256 triples of
// signed 32-bit metrics, 256 uint32 offsets relative to the pixel data.
QImage decodeFontAtlas(const QByteArray &b,int &height,int &glyphs,int &first,int &last) {
    height=glyphs=first=last=0;
    constexpr int base=4128;
    if(b.size()<base)return {};
    const int lo=uchar(b[0]),hi=uchar(b[1]);
    const int h=qFromLittleEndian<quint16>(b.constData()+5); // font height at byte 5
    if(lo>hi||h<1||h>128)return {};
    int maxWidth=0,count=0;
    for(int i=lo;i<=hi;++i){
        const auto w=qFromLittleEndian<qint32>(b.constData()+32+12*i+4);
        const auto offset=qFromLittleEndian<quint32>(b.constData()+3104+4*i);
        if(w<0||w>256||offset>quint64(b.size()-base)||qint64(w)*h>b.size()-base-qint64(offset))return {};
        if(w>0){++count;maxWidth=std::max(maxWidth,int(w));}
    }
    if(!count)return {};
    const int cellW=std::max(18,maxWidth+6),cellH=h+13;
    QImage atlas(cellW*16,cellH*16,QImage::Format_RGB32);if(atlas.isNull())return {};
    atlas.fill(qRgb(76,76,76));
    // 3x5 hexadecimal labels for the original byte codes; no system fonts.
    static constexpr unsigned short hex[]={0x7b6f,0x2492,0x73e7,0x73cf,0x5bc9,0x79cf,0x79ef,0x7249,0x7bef,0x7bcf,0x7bed,0x6bae,0x7927,0x6b6e,0x79e7,0x79e4};
    for(int i=0;i<256;++i){
        const int x=(i%16)*cellW,y=(i/16)*cellH;
        for(int yy=1;yy<cellH-1;++yy){auto *row=reinterpret_cast<QRgb*>(atlas.scanLine(y+yy));std::fill(row+x+1,row+x+cellW-1,qRgb(118,118,118));}
        for(int d=0;d<2;++d){const auto mask=hex[d?i&15:i>>4];for(int yy=0;yy<5;++yy)for(int xx=0;xx<3;++xx)if(mask&(1u<<(14-yy*3-xx)))atlas.setPixel(x+3+d*4+xx,y+3+yy,qRgb(238,238,238));}
        if(i<lo||i>hi)continue;
        const int w=qFromLittleEndian<qint32>(b.constData()+32+12*i+4);
        const auto offset=qFromLittleEndian<quint32>(b.constData()+3104+4*i);
        for(int yy=0;yy<h;++yy)for(int xx=0;xx<w;++xx){const auto v=uchar(b.at(base+qint64(offset)+yy*w+xx));if(v)atlas.setPixel(x+(cellW-w)/2+xx,y+10+yy,v==1?qRgb(20,20,20):qRgb(v,v,v));}
    }
    height=h;glyphs=count;first=lo;last=hi;return atlas;
}
WaveInfo waveInfo(const QByteArray &bytes) {
    WaveInfo info;if(!isWave(bytes))return info;
    for(qsizetype pos=12;pos+8<=bytes.size();) {
        const auto n=qFromLittleEndian<quint32>(bytes.constData()+pos+4);
        if(qint64(n)>bytes.size()-pos-8)break;
        if(bytes.mid(pos,4)=="fmt " && n>=16){
            const char *p=bytes.constData()+pos+8;auto tag=qFromLittleEndian<quint16>(p);
            if(tag==0xfffe && n>=40)tag=qFromLittleEndian<quint16>(p+24);
            switch(tag){case 1:info.codec="PCM";break;case 2:info.codec="Microsoft ADPCM";break;case 3:info.codec="IEEE float";break;case 6:info.codec="A-law";break;case 7:info.codec="mu-law";break;case 17:info.codec="IMA ADPCM";break;case 85:info.codec="MP3";break;default:info.codec=QString("WAV format 0x%1").arg(tag,0,16);}
            info.channels=qFromLittleEndian<quint16>(p+2);info.sampleRate=int(qFromLittleEndian<quint32>(p+4));info.bits=qFromLittleEndian<quint16>(p+14);return info;
        }
        pos+=8+qint64(n)+(n&1);
    }return info;
}
namespace {
QImage decodeRgbPcx(const QString &path) {
    constexpr qint64 byteLimit = 64 * 1024 * 1024;
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly) || file.size() > byteLimit) return {};

    const auto header = file.read(128);
    if (header.size() != 128 || !header.startsWith("\x0a\x05\x01\x08") || header.at(65) != 3)
        return {};
    const auto field = [&](int offset) { return qFromLittleEndian<quint16>(header.constData() + offset); };
    const int width = field(8) - field(4) + 1;
    const int height = field(10) - field(6) + 1;
    const int planeStride = field(66);
    const int rowBytes = 3 * planeStride;
    if (width <= 0 || height <= 0 || planeStride < width ||
        qint64(rowBytes) * height > byteLimit || qint64(width) * height * 4 > byteLimit)
        return {};

    const auto encoded = file.readAll();
    QImage image(width, height, QImage::Format_RGB32);
    if (image.isNull()) return {};
    QByteArray row(rowBytes, Qt::Uninitialized);
    qsizetype pos = 0;
    for (int y = 0; y < height; ++y) {
        // Some MM7 PCX files let an RLE run span adjacent color planes in a row.
        for (int offset = 0; offset < rowBytes;) {
            if (pos == encoded.size()) return {};
            auto value = uchar(encoded.at(pos++));
            int count = 1;
            if ((value & 0xc0) == 0xc0) {
                count = value & 0x3f;
                if (!count || count > rowBytes - offset || pos == encoded.size()) return {};
                value = uchar(encoded.at(pos++));
            }
            std::fill_n(row.data() + offset, count, char(value));
            offset += count;
        }
        const auto *red = reinterpret_cast<const uchar *>(row.constData());
        const auto *green = red + planeStride;
        const auto *blue = green + planeStride;
        auto *pixels = reinterpret_cast<QRgb *>(image.scanLine(y));
        for (int x = 0; x < width; ++x) pixels[x] = qRgb(red[x], green[x], blue[x]);
    }
    return image;
}

WaveInfo probeAudioFile(const QString &path,const std::shared_ptr<std::atomic_bool> &cancel) {
    WaveInfo info;const auto exe=QStandardPaths::findExecutable("ffprobe");if(exe.isEmpty())return info;
    QProcess p;p.start(exe,{"-v","error","-select_streams","a:0","-show_entries","stream=codec_name,sample_rate,channels,bits_per_sample,bits_per_raw_sample","-of","json",path});if(!p.waitForStarted(1500))return info;
    QElapsedTimer clock;clock.start();while(p.state()!=QProcess::NotRunning){if((cancel&&cancel->load())||clock.elapsed()>4000){p.kill();p.waitForFinished(1000);return info;}p.waitForFinished(20);}
    if(p.exitCode()!=0)return info;const auto arr=QJsonDocument::fromJson(p.readAllStandardOutput()).object().value("streams").toArray();if(arr.isEmpty())return info;
    const auto stream=arr.at(0).toObject();info.codec=stream.value("codec_name").toString();info.sampleRate=stream.value("sample_rate").toVariant().toInt();info.channels=stream.value("channels").toInt();info.bits=stream.value("bits_per_sample").toInt();if(!info.bits)info.bits=stream.value("bits_per_raw_sample").toVariant().toInt();return info;
}
// Normalize legacy WAV codecs when ffmpeg is available. Original bytes remain
// untouched in the archive and in the separate hex/extraction operations.
void prepareAudio(PreviewData &result, const std::shared_ptr<std::atomic_bool> &cancel) {
    if (!isWave(result.bytes)) return;
    result.audio=true; result.text=false; result.originalAudio=waveInfo(result.bytes);
    // Standard RIFF fmt chunk, locate it even when optional chunks precede it.
    bool pcm=false;
    for(qsizetype pos=12; pos+8<=result.bytes.size();) {
        const auto size=qFromLittleEndian<quint32>(result.bytes.constData()+pos+4);
        if(qint64(size)>result.bytes.size()-pos-8) break;
        if(result.bytes.mid(pos,4)=="fmt " && size>=16) { pcm=qFromLittleEndian<quint16>(result.bytes.constData()+pos+8)==1; break; }
        pos+=8+qint64(size)+(size&1);
    }
    if(pcm) { result.peaks=wavePeaks(result.bytes); return; }
    const auto ffmpeg=QStandardPaths::findExecutable("ffmpeg"); if(ffmpeg.isEmpty()) return;
    QTemporaryDir dir; if(!dir.isValid()) return;
    QFile in(dir.filePath("input.wav")); if(!in.open(QIODevice::WriteOnly) || in.write(result.bytes)!=result.bytes.size()) return; in.close();
    const auto output=dir.filePath("preview.wav"); QProcess p;
    p.start(ffmpeg,{"-nostdin","-v","error","-i",in.fileName(),"-map","0:a:0","-c:a","pcm_s16le","-fs","33554432",output});
    if(!p.waitForStarted(3000)) return;
    QElapsedTimer timer; timer.start();
    while(p.state()!=QProcess::NotRunning) {
        if((cancel && cancel->load()) || timer.elapsed()>15000) { p.kill(); p.waitForFinished(3000); return; }
        p.waitForFinished(25);
    }
    QFile decoded(output);
    if(p.exitStatus()==QProcess::NormalExit && p.exitCode()==0 && decoded.open(QIODevice::ReadOnly) && decoded.size()<32*1024*1024) {
        const auto bytes=decoded.readAll(); if(isWave(bytes)) result.bytes=bytes;
    }
    result.peaks=wavePeaks(result.bytes);
}
QString videoCacheRoot() {
    const auto root=QStandardPaths::writableLocation(QStandardPaths::CacheLocation);
    return root.isEmpty()?QString():QDir(root).filePath("smacker-v1");
}
QString videoCacheName(const QString &input) {
    QFile file(input); if(!file.open(QIODevice::ReadOnly)) return {};
    QCryptographicHash hash(QCryptographicHash::Sha256); if(!hash.addData(&file)) return {};
    file.seek(0);const bool bink=isBink(file.read(4));
    return QString::fromLatin1(hash.result().toHex())+(bink?"-bink-v3.mp4":"-v2.mp4");
}
QByteArray readVideoCache(const QString &name) {
    const auto root=videoCacheRoot(); if(root.isEmpty()||name.isEmpty()||!QDir(root).exists()) return {};
    QLockFile lock(QDir(root).filePath("cache.lock")); if(!lock.tryLock(0)) return {};
    QFile f(QDir(root).filePath(name)); if(!f.open(QIODevice::ReadOnly)||f.size()<12||f.size()>64*1024*1024) return {};
    const auto bytes=f.readAll(); if(bytes.mid(4,4)!="ftyp") {f.close(); QFile::remove(f.fileName()); return {};}
    f.setFileTime(QDateTime::currentDateTime(),QFileDevice::FileModificationTime);
    return bytes;
}
void writeVideoCache(const QString &name,const QByteArray &bytes) {
    const auto root=videoCacheRoot(); if(root.isEmpty()||name.isEmpty()||bytes.isEmpty()||!QDir().mkpath(root)) return;
    QLockFile lock(QDir(root).filePath("cache.lock")); if(!lock.tryLock(0)) return;
    QDir dir(root); if(QFileInfo::exists(dir.filePath(name))) return;
    const auto entries=dir.entryInfoList({"*.mp4"},QDir::Files|QDir::NoSymLinks,QDir::Time|QDir::Reversed);
    qint64 total=bytes.size(); for(const auto &f:entries) total+=f.size();
    constexpr qint64 limit=256*1024*1024;
    for(const auto &f:entries) {if(total<=limit) break; if(QFile::remove(f.absoluteFilePath())) total-=f.size();}
    if(total>limit) return;
    QSaveFile file(dir.filePath(name)); if(file.open(QIODevice::WriteOnly)&&file.write(bytes)==bytes.size()) file.commit();
}
// Transcode the legacy Smacker stream once in the preview worker. MP4 is a
// portable playback container for Qt Multimedia; the archive stays unchanged.
void binkInfo(PreviewData &result,const QByteArray &h) {
    result.bink=true;
    if(h.size()<44 || !h.startsWith("BIK"))return;
    auto u=[&](int pos){return qFromLittleEndian<quint32>(h.constData()+pos);};
    const auto w=u(20), height=u(24), num=u(28), den=u(32), frames=u(8);
    if(w>0&&height>0&&w<=16384&&height<=16384)result.originalSize=QSize(int(w),int(height));
    if(num&&den) {result.originalFps=double(num)/den; const double duration=1000.0*frames/result.originalFps;if(duration>0&&duration<86400000)result.videoDurationMs=qint64(duration+0.5);}
    result.expectsAudio=u(40)>0;
}
void prepareVideo(PreviewData &result,const QString &input,const std::shared_ptr<std::atomic_bool> &cancel) {
    QFile source(input); const auto header=source.open(QIODevice::ReadOnly)?source.read(104):QByteArray();source.close();
    if(isBink(header))binkInfo(result,header);
    const auto durationUs=smackerDurationUs(header);
    if(durationUs>0)result.videoDurationMs=(durationUs+500)/1000;
    const auto cacheName=QSettings().value("preview/persistentVideoCache",true).toBool()?videoCacheName(input):QString();
    const auto cached=readVideoCache(cacheName);
    if(!cached.isEmpty()) {result.bytes=cached; result.video=true; result.audio=false; result.text=false; result.cachedVideo=true; return;}
    const auto ffmpeg=QStandardPaths::findExecutable("ffmpeg");
    if(ffmpeg.isEmpty()) { result.error="Install ffmpeg to preview legacy videos."; return; }
    QTemporaryDir dir; if(!dir.isValid()) { result.error="Cannot create video preview directory."; return; }
    const auto output=dir.filePath("preview.mp4"); QProcess p;
    QStringList args{"-nostdin","-v","error","-xerror","-i",input,"-map","0:v:0","-map","0:a:0?",
        "-c:v","libx264","-preset","ultrafast","-crf","20","-threads","2",
        "-vf",QStringLiteral("scale=w=min(1280\\,iw):h=min(720\\,ih):force_original_aspect_ratio=decrease:force_divisible_by=2"),
        "-pix_fmt","yuv420p","-c:a","aac","-b:a","128k","-movflags","+faststart"};
    // Preserve every picture even if audio is shorter; stop audio at the
    // original picture duration if it runs longer. Unlike -shortest, this
    // does not truncate video when a sound track ends early.
    if(result.bink)args<<"-g"<<"12"<<"-keyint_min"<<"1"<<"-bf"<<"0";
    if(durationUs>0)args<<"-t"<<QString::number(double(durationUs)/1000000.0,'f',6);
    args<<output;p.start(ffmpeg,args);
    if(!p.waitForStarted(3000)) { result.error=p.errorString(); return; }
    constexpr qint64 limit=64*1024*1024;
    QElapsedTimer timer; timer.start();
    while(p.state()!=QProcess::NotRunning) {
        if((cancel && cancel->load()) || timer.elapsed()>120000 || QFileInfo(output).size()>limit) {
            p.kill(); p.waitForFinished(3000);
            if(cancel && cancel->load()) result.cancelled=true;
            else result.error="Video preview exceeds 120 seconds conversion time or 64 MiB output limit.";
            return;
        }
        p.waitForFinished(25);
    }
    QFile file(output);
    if(p.exitStatus()!=QProcess::NormalExit || p.exitCode()!=0 || !file.open(QIODevice::ReadOnly) || file.size()<=0 || file.size()>limit) {
        result.error="Video conversion failed: "+QString::fromUtf8(p.readAllStandardError()).trimmed().left(2000); return;
    }
    result.bytes=file.readAll(); result.video=true; result.audio=false; result.text=false;
    if(!cancel || !cancel->load()) writeVideoCache(cacheName,result.bytes);
}
// A first-frame preview is independent of full playback or conversion.
void prepareThumbnail(PreviewData &result,const QString &input,const std::shared_ptr<std::atomic_bool> &cancel) {
    const auto ffmpeg=QStandardPaths::findExecutable("ffmpeg");
    if(ffmpeg.isEmpty()) {result.error="Install ffmpeg for video thumbnails.";return;}
    QProcess p; p.start(ffmpeg,{"-nostdin","-v","error","-threads","1","-i",input,"-map","0:v:0","-an","-frames:v","1","-vf","scale=160:160:force_original_aspect_ratio=decrease","-threads","1","-f","image2pipe","-vcodec","png","pipe:1"});
    if(!p.waitForStarted(3000)) {result.error=p.errorString();return;}
    QElapsedTimer timer;timer.start();
    while(p.state()!=QProcess::NotRunning) {if((cancel&&cancel->load())||timer.elapsed()>10000){p.kill();p.waitForFinished(3000);result.cancelled=cancel&&cancel->load();if(!result.cancelled)result.error="Video thumbnail timed out.";return;}p.waitForFinished(20);}
    if(p.exitCode()!=0 || !result.image.loadFromData(p.readAllStandardOutput(),"PNG")) result.error="Cannot decode first video frame.";
}
void prepareDirectSmacker(PreviewData &result,QByteArray bytes,const std::shared_ptr<std::atomic_bool> &cancel) {
    if(!isSmacker(bytes)) {result.error="Invalid Smacker video.";return;}
    result.videoDurationMs=(smackerDurationUs(bytes)+500)/1000;
    if(bytes.size()>=100) for(int i=0;i<7;++i) if(qFromLittleEndian<quint32>(bytes.constData()+72+i*4)&0x00ffffffu) result.expectsAudio=true;
    // Native decode takes precedence over old compatibility cache entries.
    QString nativeError;
    if(QSettings().value("preview/nativeSmacker",true).toBool()) result.smacker=decodeSmacker(bytes,cancel,nativeError);
    if(cancel&&cancel->load()){result.cancelled=true;return;}
    if(result.smacker){result.video=true;result.directSmacker=true;result.bytes=std::move(bytes);result.videoDurationMs=(result.smacker->durationUs()+500)/1000;return;}
    const auto cacheName=QSettings().value("preview/persistentVideoCache",true).toBool()?QString::fromLatin1(QCryptographicHash::hash(bytes,QCryptographicHash::Sha256).toHex())+"-v2.mp4":QString();
    const auto cached=readVideoCache(cacheName);
    if(!cached.isEmpty()) {result.bytes=cached;result.video=true;result.cachedVideo=true;return;}
    result.bytes=std::move(bytes);result.video=true;result.directSmacker=true;

}
void prepareDirectBink(PreviewData &result,QByteArray bytes) {
    if(!isBink(bytes)){result.error="Invalid Bink video.";return;}
    binkInfo(result,bytes.left(104));
    const auto key=QSettings().value("preview/persistentVideoCache",true).toBool()?QString::fromLatin1(QCryptographicHash::hash(bytes,QCryptographicHash::Sha256).toHex())+"-bink-v3.mp4":QString();
    const auto cached=readVideoCache(key);result.video=true;
    if(!cached.isEmpty()){result.bytes=cached;result.cachedVideo=true;return;}
    result.directBink=true;result.bytes=std::move(bytes);
}
// Decode bounded, short Bink clips once to RGB888 and continuous PCM.
// This avoids seeking within the stateful Bink audio decoder entirely.
bool decodeBufferedBink(PreviewData &result,const QString &input,const std::shared_ptr<std::atomic_bool> &cancel) {
    QFile file(input);if(!file.open(QIODevice::ReadOnly))return false;
    const auto header=file.read(44);file.close();binkInfo(result,header);
    if(header.size()<44||!header.startsWith("BIK")||!result.originalSize.isValid()||result.originalFps<1||result.originalFps>120)return false;
    const auto count=qFromLittleEndian<quint32>(header.constData()+8);
    const int w=result.originalSize.width(),h=result.originalSize.height();
    const qint64 stride=(qint64(w)*3+3)&~qint64(3),frameBytes=qint64(w)*h*3;
    constexpr qint64 frameLimit=44*1024*1024, audioLimit=8*1024*1024;
    if(!count||count>2048||result.videoDurationMs<=0||result.videoDurationMs>60000||stride*h*count+qint64(count)*1024>frameLimit)return false;
    const auto ffmpeg=QStandardPaths::findExecutable("ffmpeg");if(ffmpeg.isEmpty())return false;
    // Prefer RAM scratch space on Linux; no extra SD-card writes for decoded frames.
    QString pattern=QDir::tempPath()+"/mmqt-bink-XXXXXX";
#ifdef Q_OS_LINUX
    const QStorageInfo ram("/dev/shm");
    if(QFileInfo("/dev/shm").isDir()&&ram.isReady()&&ram.bytesAvailable()>frameBytes*count+audioLimit+8*1024*1024)pattern="/dev/shm/mmqt-bink-XXXXXX";
#endif
    QTemporaryDir dir(pattern);if(!dir.isValid())return false;
    const auto raw=dir.filePath("frames.rgb"),pcm=dir.filePath("audio.pcm");
    constexpr int rate=22050,channels=2;
    const qint64 samples=qRound64(double(count)*rate/result.originalFps),audioBytes=samples*channels*2;
    if(audioBytes<=0||audioBytes>audioLimit)return false;
    QStringList args{"-nostdin","-v","error","-xerror","-threads","2","-i",input,
        "-map","0:v:0","-an","-pix_fmt","rgb24","-threads","1","-vsync","0","-frames:v",QString::number(count),"-f","rawvideo",raw};
    if(result.expectsAudio)args<<"-map"<<"0:a:0"<<"-vn"<<"-ac"<<QString::number(channels)<<"-ar"<<QString::number(rate)<<"-c:a"<<"pcm_s16le"<<"-t"<<QString::number(double(count)/result.originalFps,'f',8)<<"-f"<<"s16le"<<pcm;
    QProcess proc;proc.start(ffmpeg,args);if(!proc.waitForStarted(3000))return false;
    QElapsedTimer timer;timer.start();while(proc.state()!=QProcess::NotRunning){
        if((cancel&&cancel->load())||timer.elapsed()>30000||QFileInfo(raw).size()>frameBytes*count||QFileInfo(pcm).size()>audioLimit){proc.kill();proc.waitForFinished(3000);return false;}proc.waitForFinished(20);
    }
    if(proc.exitStatus()!=QProcess::NormalExit||proc.exitCode()!=0)return false;
    QFile frames(raw);if(!frames.open(QIODevice::ReadOnly)||frames.size()!=frameBytes*count)return false;
    auto clip=std::make_shared<SmackerClip>();clip->bink=true;clip->frameUs=1e6/result.originalFps;clip->logicalFrames=int(count);clip->frames.reserve(int(count));
    for(quint32 i=0;i<count;++i){if(cancel&&cancel->load())return false;QImage im(w,h,QImage::Format_RGB888);if(im.isNull())return false;
        if(im.bytesPerLine()==qint64(w)*3){if(frames.read(reinterpret_cast<char*>(im.bits()),frameBytes)!=frameBytes)return false;}
        else {im.fill(0);for(int y=0;y<h;++y)if(frames.read(reinterpret_cast<char*>(im.scanLine(y)),qint64(w)*3)!=qint64(w)*3)return false;}
        clip->frames.append(std::move(im));}
    if(result.expectsAudio){QFile audio(pcm);if(!audio.open(QIODevice::ReadOnly)||audio.size()<=0||audio.size()>audioLimit)return false;
        clip->pcm=audio.read(audioBytes);if(clip->pcm.size()%4)return false;
        if(clip->pcm.size()<audioBytes)clip->pcm.append(QByteArray(audioBytes-clip->pcm.size(),char(0)));
        clip->rate=rate;clip->channels=channels;clip->bits=16;}
    result.smacker=std::move(clip);result.video=true;result.directBink=true;
    return true;
}
void prepareBink(PreviewData &result,const QString &input,const std::shared_ptr<std::atomic_bool> &cancel,bool thumbnail,bool forceConversion){
    if(thumbnail){prepareThumbnail(result,input,cancel);return;}
    if(forceConversion||QSettings().value("preview/binkCompat",false).toBool()){prepareVideo(result,input,cancel);return;}
    const bool buffered=QSettings().value("preview/binkBuffered",true).toBool();
    if(buffered&&decodeBufferedBink(result,input,cancel)){
        QFile f(input);if(f.open(QIODevice::ReadOnly))result.bytes=f.readAll(); // fallback if PCM device is unavailable
        return;
    }
    if(cancel&&cancel->load()){result.cancelled=true;return;}
    if(buffered&&!QStandardPaths::findExecutable("ffmpeg").isEmpty()){
        prepareVideo(result,input,cancel);if(result.video||result.cancelled)return;
        result.error.clear(); // direct decoder remains a last resort
    }
    QFile f(input);if(f.open(QIODevice::ReadOnly))prepareDirectBink(result,f.readAll());else result.error=f.errorString();
}
void prepareSmacker(PreviewData &result,const QString &input,const std::shared_ptr<std::atomic_bool> &cancel,bool thumbnail,bool forceConversion) {
    if(thumbnail) {QFile file(input);if(file.open(QIODevice::ReadOnly)&&file.size()<=64*1024*1024){QString error;auto clip=decodeSmacker(file.readAll(),cancel,error,true);if(clip){result.image=clip->frames.first().scaled(160,160,Qt::KeepAspectRatio,Qt::FastTransformation);return;}}if(cancel&&cancel->load()){result.cancelled=true;return;}prepareThumbnail(result,input,cancel);return;}
    if(forceConversion) {prepareVideo(result,input,cancel);return;}
    QFile f(input); if(!f.open(QIODevice::ReadOnly) || f.size()>64*1024*1024) {result.error="Cannot read Smacker video.";return;}
    prepareDirectSmacker(result,f.readAll(),cancel);
}
QString stamp(const QFileInfo &f) {
    return QString::number(f.size()) + ':' + QString::number(f.lastModified().toMSecsSinceEpoch());
}
}
bool clearVideoCache() {
    const auto root=videoCacheRoot(); if(root.isEmpty()||!QDir(root).exists()) return true;
    QDir dir(root); QLockFile lock(dir.filePath("cache.lock")); if(!lock.tryLock(0)) return false;
    bool ok=true; for(const auto &f:dir.entryInfoList({"*.mp4"},QDir::Files|QDir::NoSymLinks)) if(!QFile::remove(f.absoluteFilePath())) ok=false; return ok;
}
QVector<float> wavePeaks(const QByteArray &wav) {
    if(!isWave(wav)) return {};
    int format=0,channels=0,bits=0,align=0; qsizetype start=-1, length=0;
    for(qsizetype pos=12;pos+8<=wav.size();) {
        const auto n=qFromLittleEndian<quint32>(wav.constData()+pos+4);
        if(qint64(n)>wav.size()-pos-8) return {};
        const auto tag=wav.mid(pos,4); const char *p=wav.constData()+pos+8;
        if(tag=="fmt " && n>=16) { format=qFromLittleEndian<quint16>(p); channels=qFromLittleEndian<quint16>(p+2); align=qFromLittleEndian<quint16>(p+12); bits=qFromLittleEndian<quint16>(p+14); }
        if(tag=="data" && start<0) { start=pos+8; length=n; }
        pos+=8+qint64(n)+(n&1);
    }
    if(format!=1 || channels<1 || channels>32 || (bits!=8 && bits!=16) || align!=channels*(bits/8) || start<0 || length<align) return {};
    const qsizetype frames=length/align; const auto bins=qMin(qsizetype(512),frames);
    QVector<float> out(bins,0.0f);
    for(qsizetype i=0;i<frames;++i) {
        const char *frame=wav.constData()+start+i*align; int peak=0;
        for(int ch=0;ch<channels;++ch) { const int sample=bits==8?(int(uchar(frame[ch]))-128)*256:int(qFromLittleEndian<qint16>(frame+ch*2)); peak=qMax(peak,std::abs(sample)); }
        auto &v=out[i*bins/frames]; v=qMax(v,peak/32768.0f);
    }
    return out;
}
qint64 smackerDurationUs(const QByteArray &header) {
    if(header.size()<24 || !isSmacker(header))return 0;
    const qint64 frames=qint64(qFromLittleEndian<quint32>(header.constData()+12)) + ((qFromLittleEndian<quint32>(header.constData()+20)&1u)?1:0);
    const qint64 rate=qFromLittleEndian<qint32>(header.constData()+16);
    if(frames<=0 || frames>0xffffff || rate==0 || rate==std::numeric_limits<qint32>::min() || rate>std::numeric_limits<qint32>::max()/100)return 0;
    // Smacker ticks are 1/100000 s; positive rate is milliseconds/frame.
    const qint64 ticks=rate<0?-rate:rate*100;
    return frames*ticks*10;
}
bool nearVideoLoopEnd(qint64 duration,qint64 position,qint64 sampleAgeMs,double rate) {
    if(duration<500 || position<=0 || position>=duration || duration-position>140) return false;
    qint64 estimated=position;
    if(sampleAgeMs>=0 && sampleAgeMs<=100 && rate>0.0 && rate<=2.0)
        estimated+=qRound64(sampleAgeMs*rate);
    return duration-estimated<=40;
}
bool isArchivePath(const QString &path) {
    static const QSet<QString> suffixes{"lod", "snd", "vid", "pac", "lwd", "hwl", "mm6", "mm7", "dod"};
    return suffixes.contains(QFileInfo(path).suffix().toLower());
}
QString previewEntryKey(const QString &archiveKey,const QString &name) {
    // The archive-level key ends with the empty resource-name separator before
    // any palette lines. Use a suffix for the name so a batch can reuse its key.
    return name.isEmpty()?archiveKey:archiveKey+'\n'+name;
}
QString previewKey(const QString &backend, const QString &archive, const QString &name) {
    const QFileInfo f(archive);
    QString key = backend + '\n' + f.absoluteFilePath() + '\n' + stamp(f) + '\n';
    // Sprite conversion can depend on the sibling palette archive.
    if (f.suffix().compare("lod", Qt::CaseInsensitive)==0 || isSpecialArchive(archive)) {
        for (const auto &p : QDir(f.absolutePath()).entryInfoList({"bitmaps.lod","*.bitmaps.lod"},QDir::Files, QDir::Name)) {
            const auto n = p.fileName().toLower();
            if (n == "bitmaps.lod" || n.endsWith(".bitmaps.lod")) key += '\n' + p.fileName() + ':' + stamp(p);
        }
    }
#ifdef MMQT_ENABLE_3D
    const auto ext=QFileInfo(name).suffix().toLower();
    if(ext=="blv"||ext=="odm") {
        for(const auto &p:QDir(f.absolutePath()).entryInfoList(QDir::Files,QDir::Name)) {
            const auto e=p.suffix().toLower();
            if(e=="lod"||e=="lwd"||e=="ddm"||e=="dlv"||e=="bin")key+='\n'+p.fileName()+':'+stamp(p);
        }
    }
#endif
    return previewEntryKey(key,name);
}
int PreviewData::costKiB() const {
    qint64 mapBytes=0;
#ifdef MMQT_ENABLE_3D
    if(map)mapBytes=map->memoryBytes();
#endif
    const qint64 n = (mapBytes + qint64(image.sizeInBytes()) + bytes.size() + peaks.size()*qint64(sizeof(float)) + (smacker?smacker->memoryBytes():0) + 1023) / 1024 + 1;
    return int(qMin(n, qint64(std::numeric_limits<int>::max())));
}
PreviewData loadPreview(const QString &backend, const QString &archive, const QString &name, const std::shared_ptr<std::atomic_bool> &cancel, bool thumbnail, bool forceVideoConversion) {
    PreviewData result; result.name = name;
    const auto stopped = [&]{ return cancel && cancel->load(std::memory_order_relaxed); };
    if (stopped()) { result.cancelled = true; return result; }
    const auto before = previewKey(backend, archive, name);
    if (!MMArchBackend::safeName(name) || name.contains('[') || name.contains(']') || archive.contains('*') || !QFileInfo(archive).isFile()) {
        result.error = "Unsupported resource or archive name."; return result;
    }
    struct IndexCache { QString key; LodIndex index; QHash<QString,int> byName; };
    static thread_local IndexCache cached;
    const QFileInfo archiveInfo(archive);
    const auto indexKey=archiveInfo.absoluteFilePath()+'\n'+stamp(archiveInfo);
    const bool snd=archiveInfo.suffix().compare("snd",Qt::CaseInsensitive)==0;
    const bool vid=archiveInfo.suffix().compare("vid",Qt::CaseInsensitive)==0;
    if(cached.key!=indexKey) {
        cached.index=snd?readSndIndex(archive):vid?readVidIndex(archive):readLodIndex(archive); cached.key=indexKey;
        cached.byName.clear();cached.byName.reserve(cached.index.entries.size());
        for(int i=0;i<cached.index.entries.size();++i)cached.byName.insert(cached.index.entries.at(i).name.toCaseFolded(),i);
    }
    int entryRow=cached.byName.value(name.toCaseFolded(),-1);
    if(entryRow<0 && snd && name.endsWith(".wav",Qt::CaseInsensitive))entryRow=cached.byName.value(name.chopped(4).toCaseFolded(),-1);
    if(vid && cached.index.error.isEmpty()) {
        const auto magic=entryRow>=0?readLodBytes(archive,cached.index.entries.at(entryRow),0,4):QByteArray();
        if(entryRow>=0 && (isSmacker(magic)||isBink(magic))) {
            const bool bink=isBink(magic);
            const auto &entry=cached.index.entries.at(entryRow);
            if(entry.size>64*1024*1024) { result.error="Video exceeds 64 MiB input preview limit."; return result; }
            auto data=readLodBytes(archive,entry,0,entry.size);
            if(data.size()!=entry.size) {result.error="Cannot read video resource.";return result;}
            result.size=entry.size;
            if(!bink&&!thumbnail&&!forceVideoConversion)prepareDirectSmacker(result,std::move(data),cancel);
            else {
                QTemporaryDir dir; QFile file(dir.filePath(bink?"input.bik":"input.smk"));
                if(!dir.isValid() || !file.open(QIODevice::WriteOnly) || file.write(data)!=data.size()) { result.error="Cannot stage video resource."; return result; }
                file.close(); if(bink)prepareBink(result,file.fileName(),cancel,thumbnail,forceVideoConversion);else prepareSmacker(result,file.fileName(),cancel,thumbnail,forceVideoConversion);
            }
            if(stopped()) { result={}; result.cancelled=true; }
            else if(previewKey(backend,archive,name)!=before) { result={}; result.error="Archive changed during preview."; }
            return result;
        }
    }
    if(snd && cached.index.error.isEmpty()) {
        if(entryRow>=0) {
            const auto &entry=cached.index.entries.at(entryRow);
            QString error; auto bytes=readSndWave(archive,entry,error);
            if(!bytes.isEmpty()) {
                result.name=entry.name.endsWith(".wav",Qt::CaseInsensitive)?entry.name:entry.name+".wav";
                result.size=bytes.size(); result.bytes=std::move(bytes); prepareAudio(result,cancel);
                if(stopped()) { result={}; result.cancelled=true; }
                else if(previewKey(backend,archive,name)!=before) { result={}; result.error="Archive changed during preview."; }
                return result;
            }
            // unsupported or malformed sound: let mmarch try extraction
        }
    }
    const auto &index=cached.index;
    bool sprite=false, missingReference=false;
    // Use a per-worker cache keyed by the same sibling archive stamps as previews.
    struct PaletteCache { QString key; QMap<int,QStringList> ids; };
    static thread_local PaletteCache paletteCache;
    auto getPalettes=[&]() -> const QMap<int,QStringList>& {
        const auto key=previewKey(backend,archive,QString());
        if(paletteCache.key!=key) { paletteCache.ids=availablePalettes(archive); paletteCache.key=key; }
        return paletteCache.ids;
    };
    if(entryRow>=0 && !snd && !vid && !name.endsWith(".fnt",Qt::CaseInsensitive)) {
        const auto &entry=index.entries.at(entryRow);
        const auto info = readPictureInfo(index, readLodBytes(archive, entry, 0, 96), entry.size);
        result.palette = info.palette; result.originalSize = info.dimensions; result.fullColor = info.fullColor;
        sprite=index.kind.startsWith("sprites") && info.dimensions.isValid();
        if(sprite) {
            const auto sources=getPalettes().value(info.palette);
            missingReference=sources.isEmpty();
            result.paletteStatus=missingReference ? "Referenced ID not found" : "Header ID found in "+sources.join(", ");
        }
        if (info.fullColor && (isSpecialArchive(archive) || index.kind == "bitmaps")) {
            const bool hwl = index.kind == "hwl";
            result.image = hwl ? decodeHwl(archive,entry,result.error) : decodeLwd(archive,index,entry,result.error,true);
            result.size=entry.size; result.name=entry.name+(hwl ? ".png" : ".bmp");
            if (!result.image.isNull() && (result.image.width()>1600 || result.image.height()>1600)) result.image=result.image.scaled(1600,1600,Qt::KeepAspectRatio,Qt::FastTransformation);
            if (stopped()) { result={}; result.cancelled=true; }
            else if (previewKey(backend, archive, name)!=before) { result={}; result.error="Archive changed during preview."; }
            return result;
        }
        // Native indexed textures/icons have the RGB palette embedded in each entry.
        // Leave sprite conversion to mmarch (external palettes and known fixups).
        const bool textureReference=index.kind.startsWith("bitmaps") && info.dimensions.isValid() && !info.fullColor && info.palette>0;
        const auto sources=textureReference?getPalettes().value(info.palette):QStringList{};
        if(textureReference && sources.isEmpty()) {
            result.paletteStatus="Referenced ID not found";
            result.error=QString("No matching palette %1 available.\nPlace the corresponding bitmaps.lod or *.bitmaps.lod next to this archive.").arg(info.palette);
            return result;
        }
        if(textureReference) result.paletteStatus="Header ID found in "+sources.join(", ");
        result.image=decodeIndexed(archive,index,entry);
        if (!result.image.isNull()) {
            result.paletteStatus=textureReference?"Embedded RGB; ID found in "+sources.join(", "):QString("Embedded RGB");
            result.name=entry.name+".bmp"; result.size=entry.size;
            if (result.image.width()>1600 || result.image.height()>1600) result.image=result.image.scaled(1600,1600,Qt::KeepAspectRatio,Qt::FastTransformation);
            if(stopped()) { result={}; result.cancelled=true; }
            else if(previewKey(backend,archive,name)!=before) { result={}; result.error="Archive changed during preview."; }
            return result;
        }
    }
    if (isSpecialArchive(archive) && !index.error.isEmpty()) { result.error=index.error; return result; }
    QTemporaryDir dir;
    if (!dir.isValid()) { result.error = "Cannot create preview directory."; return result; }
    // Private scratch directory; no list subprocess or second temporary copy.
    QProcess process;
    process.start(backend, {"extract", archive, dir.path(), name});
    if (!process.waitForStarted(5000)) { result.error = sprite && missingReference ? QString("No matching palette %1 available; mmarch could not be started.").arg(result.palette) : process.errorString(); return result; }
    QElapsedTimer timer; timer.start();
    while (process.state() != QProcess::NotRunning) {
        if (stopped() || timer.elapsed() >= 20000) {
            process.kill(); process.waitForFinished(3000); result.cancelled = stopped();
            if (!result.cancelled) result.error = "Preview extraction timed out."; return result;
        }
        process.waitForFinished(25);
    }
    if (stopped()) { result.cancelled = true; return result; }
    const auto error = QString::fromUtf8(process.readAllStandardError()).trimmed();
    if (process.exitStatus() != QProcess::NormalExit || process.exitCode() || !error.isEmpty()) {
        result.error = sprite && missingReference ? QString("No matching palette %1 available.\n%2").arg(result.palette).arg(error.left(1000)) : error.isEmpty() ? "mmarch preview extraction failed." : error.left(2000); return result;
    }
    const auto files = QDir(dir.path()).entryInfoList(QDir::AllEntries | QDir::Hidden | QDir::System | QDir::NoDotAndDotDot);
    if (files.size() != 1 || !files.first().isFile() || files.first().isSymLink()) {
        result.error = sprite && missingReference ? QString("No matching palette %1 available.").arg(result.palette) : "Expected exactly one extracted resource."; return result;
    }
    const auto f = files.first(); result.name = f.fileName(); result.size = f.size();
    const auto ext = f.suffix().toLower();
    QFile probe(f.absoluteFilePath()); const auto magic=probe.open(QIODevice::ReadOnly)?probe.read(12):QByteArray(); probe.close();
    const bool waveMagic=isWave(magic), smkMagic=isSmacker(magic);
    if(sprite && !magic.startsWith("BM")) {
        result.error=missingReference ? QString("No matching palette %1 available.\nLook for pal%2 in bitmaps.lod or *.bitmaps.lod beside this archive.").arg(result.palette).arg(result.palette,3,10,QChar('0'))
            : QString("Sprite preview unavailable. Palette ID %1 exists, but mmarch could not produce a bitmap (corrected palette may be missing or sprite data invalid).").arg(result.palette);
        return result;
    }
    if(sprite && missingReference) result.paletteStatus="Decoded by mmarch (header ID not found; possible fixup)";
    static const QSet<QString> images{"bmp", "png", "jpg", "jpeg", "gif", "webp", "ico", "pcx", "tga"};
    static const QSet<QString> texts{"txt", "ini", "lua", "csv", "tsv", "json", "xml", "cfg", "log", "md", "str", "tab"};
#ifdef MMQT_ENABLE_3D
    if (!thumbnail && QSettings().value("map/enabled",true).toBool() && (ext=="blv"||ext=="odm")) {
        QFile file(f.absoluteFilePath());
        if(f.size()>64*1024*1024) result.error="Map exceeds 64 MiB input limit.";
        else if(!file.open(QIODevice::ReadOnly)) result.error=file.errorString();
        else result.map=loadMapScene(file.readAll(),ext=="odm",archive,name,backend,result.error,cancel);
    } else
#endif
    if (isBink(magic) || ext=="bik" || ext=="bk2") {
        if(f.size()>64*1024*1024)result.error="Video exceeds 64 MiB input preview limit.";
        else prepareBink(result,f.absoluteFilePath(),cancel,thumbnail,forceVideoConversion);
    } else if (smkMagic || ext=="smk") {
        if(f.size()>64*1024*1024) result.error="Video exceeds 64 MiB input preview limit.";
        else prepareSmacker(result,f.absoluteFilePath(),cancel,thumbnail,forceVideoConversion);
    } else if (ext=="fnt" && QSettings().value("preview/fonts",true).toBool()) {
        QFile file(f.absoluteFilePath());
        if(f.size()<=4*1024*1024 && file.open(QIODevice::ReadOnly)) {
            result.image=decodeFontAtlas(file.readAll(),result.fontHeight,result.fontGlyphs,result.fontFirst,result.fontLast);
            result.originalSize=result.image.size();
        }
        if(result.image.isNull())result.error="Unsupported or invalid Might and Magic FNT font. Use the hex viewer to inspect it.";
    } else if (ext=="act" && f.size()==768) {
        QFile file(f.absoluteFilePath());
        if(file.open(QIODevice::ReadOnly)) {
            const auto rgb=file.read(768);
            if(rgb.size()==768) {
                result.image=QImage(16,16,QImage::Format_RGB32); result.originalSize=result.image.size();
                for(int i=0;i<256;++i) result.image.setPixel(i%16,i/16,qRgb(uchar(rgb[i*3]),uchar(rgb[i*3+1]),uchar(rgb[i*3+2])));
                bool ok=false; if(QFileInfo(name).completeBaseName().startsWith("pal",Qt::CaseInsensitive)) {
                    const int id=QFileInfo(name).completeBaseName().mid(3).toInt(&ok); if(ok && id>=0) { result.palette=id; result.paletteStatus="Palette resource (256 RGB colors)"; }
                }
            }
        }
        if(result.image.isNull()) result.error="Cannot read palette.";
    } else if (images.contains(ext)) {
        QImageReader reader(f.absoluteFilePath()); reader.setAutoTransform(true);
        if (reader.size().isValid()) result.originalSize = reader.size();
        if (result.originalSize.isValid() && (result.originalSize.width() > 1600 || result.originalSize.height() > 1600))
            reader.setScaledSize(result.originalSize.scaled(1600, 1600, Qt::KeepAspectRatio));
        result.image = reader.read();
        if (result.image.isNull() && ext == "pcx") {
            result.image = decodeRgbPcx(f.absoluteFilePath());
            if (!result.image.isNull()) {
                result.originalSize = result.image.size();
                result.fullColor = true;
                if (result.image.width() > 1600 || result.image.height() > 1600)
                    result.image = result.image.scaled(1600, 1600, Qt::KeepAspectRatio, Qt::FastTransformation);
            }
        }
        if (result.image.isNull()) result.error = sprite && missingReference ? QString("No matching palette %1 available, or sprite could not be decoded.").arg(result.palette) : reader.errorString();
        else if (!result.originalSize.isValid()) result.originalSize=result.image.size();
    } else if (waveMagic || ext=="wav" || ext=="mp3" || ext=="ogg" || ext=="flac" || ext=="opus" || ext=="aiff") {
        QFile file(f.absoluteFilePath());
        if(f.size()>32*1024*1024) result.error="Sound exceeds 32 MiB preview limit.";
        else if(!file.open(QIODevice::ReadOnly)) result.error=file.errorString();
        else { result.bytes=file.readAll(); result.audio=true; prepareAudio(result,cancel); if(!result.originalAudio.valid())result.originalAudio=probeAudioFile(f.absoluteFilePath(),cancel); }
    } else {
        QFile file(f.absoluteFilePath()); result.text = texts.contains(ext);
        if (!file.open(QIODevice::ReadOnly)) result.error = file.errorString();
        else { result.bytes = file.read(result.text ? 512 * 1024 : 16 * 1024); result.truncated = !file.atEnd(); }
    }
    if (stopped()) { result = {}; result.cancelled = true; return result; }
    if (previewKey(backend, archive, name) != before) { result = {}; result.error = "Archive changed during preview; select again or refresh."; }
    return result;
}
static QList<PreviewData> loadThumbnailBatch(const QString &backend,const QString &archive,const QStringList &names,const std::shared_ptr<std::atomic_bool> &cancel) {
    QList<PreviewData> out;
    const auto stopped=[&]{return cancel&&cancel->load();};
    const auto before=previewKey(backend,archive,QString());
    const auto index=readLodIndex(archive);
    if(index.error.isEmpty() && index.kind.startsWith("sprites") && names.size()>1) {
        // mmarch loads its palette set once for the whole batch, rather than
        // starting a new process and scanning sibling archives for every tile.
        QTemporaryDir dir; QStringList args{"extract",archive,dir.path()};
        QStringList valid;for(const auto &name:names) if(MMArchBackend::safeName(name)&&!name.contains('[')&&!name.contains(']')) valid<<name;
        if(dir.isValid() && !valid.isEmpty() && !archive.contains('*')) {
            args<<valid;QProcess proc;proc.start(backend,args);
            if(proc.waitForStarted(3000)) {
                QElapsedTimer timer;timer.start();
                while(proc.state()!=QProcess::NotRunning) {if(stopped()||timer.elapsed()>20000){proc.kill();proc.waitForFinished(3000);break;}proc.waitForFinished(20);}
                if(stopped()||previewKey(backend,archive,QString())!=before) return {};
                if(proc.exitStatus()==QProcess::NormalExit && proc.exitCode()==0) {
                    const auto files=QDir(dir.path()).entryInfoList(QDir::Files|QDir::NoSymLinks);
                    QHash<QString,QString> paths; for(const auto &f:files) paths.insert(f.fileName().toCaseFolded(),f.absoluteFilePath());
                    for(const auto &name:names) {
                        PreviewData d;d.name=name;
                        auto path=paths.value((name+".bmp").toCaseFolded(),paths.value(name.toCaseFolded()));
                        QFile f(path);if(f.open(QIODevice::ReadOnly)&&f.read(2)=="BM") {QImageReader reader(path);const auto size=reader.size();if(size.isValid())reader.setScaledSize(size.scaled(160,160,Qt::KeepAspectRatio));d.image=reader.read();}
                        if(d.image.isNull())d.error="Palette or sprite preview unavailable";
                        out<<d;
                    }
                    return out;
                }
            }
        }
    }
    for(const auto &name:names) {if(stopped())break;auto d=loadPreview(backend,archive,name,cancel,true);d.name=name;if(d.cancelled)break;if(!d.image.isNull())d.image=d.image.scaled(160,160,Qt::KeepAspectRatio,Qt::FastTransformation);out<<d;}
    if(previewKey(backend,archive,QString())!=before)return {};
    return out;
}

QList<PreviewData> loadThumbnails(const QString &backend,const QString &archive,const QStringList &names,const std::shared_ptr<std::atomic_bool> &cancel) {
    if(!QSettings().value("browser/persistentThumbnails",true).toBool())return loadThumbnailBatch(backend,archive,names,cancel);
    const auto stamp=previewKey(backend,archive,QString());const auto root=QStandardPaths::writableLocation(QStandardPaths::CacheLocation)+"/thumbnails-v1";
    if(root.startsWith('/')&&QStandardPaths::writableLocation(QStandardPaths::CacheLocation).isEmpty())return loadThumbnailBatch(backend,archive,names,cancel);
    if(!QDir().mkpath(root))return loadThumbnailBatch(backend,archive,names,cancel);
    const bool fontsEnabled=QSettings().value("preview/fonts",true).toBool();
    auto pathFor=[&](const QString &name){const auto key=stamp+'\n'+name+(name.endsWith(".fnt",Qt::CaseInsensitive)?QString("|font-v1=%1").arg(int(fontsEnabled)):QString());return QDir(root).filePath(QString::fromLatin1(QCryptographicHash::hash(key.toUtf8(),QCryptographicHash::Sha256).toHex())+".png");};
    QList<PreviewData> out;QStringList missing;for(const auto &n:names){if(cancel&&cancel->load())return out;QImage im(pathFor(n));if(im.isNull()||im.width()>160||im.height()>160){missing<<n;continue;}PreviewData d;d.name=n;d.image=im;out<<d;}
    if(!missing.isEmpty()){const auto batch=loadThumbnailBatch(backend,archive,missing,cancel);if(previewKey(backend,archive,QString())!=stamp)return {};for(const auto &d:batch){out<<d;if(!d.image.isNull()&&!d.cancelled){QSaveFile f(pathFor(d.name));f.setDirectWriteFallback(false);if(f.open(QIODevice::WriteOnly)&&d.image.save(&f,"PNG"))f.commit();}}
        // Bound persistent storage. Oldest created/modified files are evicted; do not cache failures.
        static thread_local QElapsedTimer pruneClock; if(!pruneClock.isValid()||pruneClock.elapsed()>30000){pruneClock.restart();
        auto files=QDir(root).entryInfoList({"*.png"},QDir::Files|QDir::NoSymLinks,QDir::Time|QDir::Reversed);qint64 total=0;for(const auto &f:files)total+=f.size();int count=files.size();for(const auto &f:files){if(total<=128*1024*1024&&count<=10000)break;if(QFile::remove(f.absoluteFilePath())){total-=f.size();--count;}}}
    }
    if(previewKey(backend,archive,QString())!=stamp)return {};return out;
}

}
