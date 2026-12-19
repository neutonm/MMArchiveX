#include <QtTest/QTest>
#include <QFile>
#include <QTemporaryDir>
#include <QImage>
#include <QDir>
#include "core/Preview.h"
#include "core/Animation.h"
#include "core/LodReader.h"
#include "core/MMArchBackend.h"
#include "core/SndReader.h"
#include <QtEndian>
#include <QColor>
#include <QSettings>
using namespace mmqt;
namespace {
bool writeFile(const QString &path, const QByteArray &bytes) {
    QFile file(path); return file.open(QIODevice::WriteOnly) && file.write(bytes) == bytes.size();
}
QByteArray readFile(const QString &path) {
    QFile file(path); if (!file.open(QIODevice::ReadOnly)) return {}; return file.readAll();
}
}
namespace {
void put32(QByteArray &b,int offset,quint32 value) { qToLittleEndian<quint32>(value,b.data()+offset); }
void put16(QByteArray &b,int offset,quint16 value) { qToLittleEndian<quint16>(value,b.data()+offset); }
QByteArray fixtureLod(const QByteArray &kind,const QByteArray &name,const QByteArray &data) {
    QByteArray out(320,'\0'); out.replace(0,4,QByteArray("LOD\0",4)); out.replace(4,4,"MMVI");
    put32(out,172,1); out.replace(256,kind.size(),kind); put32(out,272,288); put16(out,284,1);
    out.replace(288,name.size(),name); put32(out,304,32); put32(out,308,data.size()); out+=data; return out;
}
}
class PreviewTests : public QObject {
    Q_OBJECT
private slots:
    void textEncoding() {
        const auto knight = QByteArray::fromHex("d0fbf6e0f0fc"); // Рыцарь
        QCOMPARE(previewEncoding("Name\t" + knight, "Auto"), QString("Windows-1251"));
        QCOMPARE(previewEncoding(knight, "Windows-1252"), QString("Windows-1252"));
        QCOMPARE(previewEncoding(QByteArray::fromHex("636166e9"), "Auto"), QString("Windows-1252"));
        QCOMPARE(previewEncoding(QByteArray::fromHex("d0a0d18bd186d0"), "Auto", true), QString("UTF-8"));
        QCOMPARE(previewEncoding(QByteArray::fromHex("efbbbf41"), "Auto"), QString("UTF-8"));
    }
    void smackerPcmCycle() {
        constexpr int rate=22050, period=69810;
        QByteArray pcm((period+4096)*2,'\0');
        quint32 x=345678;
        for(int i=0;i<period;++i){x=x*1664525u+1013904223u;put16(pcm,i*2,quint16(x>>16));}
        for(int i=0;i<4096;++i)put16(pcm,(period+i)*2,qFromLittleEndian<quint16>(pcm.constData()+i*2));
        int frames=0;
        QCOMPARE(smackerCycleSamples(pcm,1,16,rate,83330,37,true,frames),period);QCOMPARE(frames,38);
        QCOMPARE(smackerCycleSamples(pcm,1,16,rate,83330,37,false,frames),67985);QCOMPARE(frames,37);
        QCOMPARE(smackerCycleSamples(pcm,0,16,rate,83330,37,true,frames),0);
    }
    void realSmackerOptional() {
        const auto dir=qEnvironmentVariable("MMQT_SMACKER_SAMPLE_DIR");
        if(dir.isEmpty())QSKIP("Set MMQT_SMACKER_SAMPLE_DIR to the folder with the original SMK samples.");
        QString error;auto clip=decodeSmacker(readFile(QDir(dir).filePath("Air Guild.smk")),{},error);
        QVERIFY2(clip,qPrintable(error));QCOMPARE(clip->frames.first().size(),QSize(460,344));QCOMPARE(clip->rate,22050);QCOMPARE(clip->channels,1);QCOMPARE(clip->bits,16);QCOMPARE(clip->logicalFrames,37);
        QCOMPARE(clip->frames.size(),qsizetype(38));QVERIFY(qAbs(clip->durationUs()-3165986)<2000);
        auto silent=decodeSmacker(readFile(QDir(dir).filePath("Arbiter Good Town.smk")),{},error);
        QVERIFY2(silent,qPrintable(error));QCOMPARE(silent->frames.size(),qsizetype(16));QVERIFY(silent->pcm.isEmpty());
    }
    void smackerTimeline() {
        QByteArray h(104,'\0');h.replace(0,4,"SMK2");put32(h,12,37);put32(h,16,quint32(-8333));put32(h,20,1);
        QCOMPARE(smackerDurationUs(h),qint64(3166540)); // includes ring frame
        put32(h,12,16);put32(h,20,0);QCOMPARE(smackerDurationUs(h),qint64(1333280));
        put32(h,16,40);QCOMPARE(smackerDurationUs(h),qint64(640000));
        put32(h,16,0);QCOMPARE(smackerDurationUs(h),qint64(0));QCOMPARE(smackerDurationUs("bad"),qint64(0));
    }
    void videoLoopBoundary() {
        QVERIFY(nearVideoLoopEnd(1000,970,-1));
        QVERIFY(nearVideoLoopEnd(3167,3080,55));
        QVERIFY(nearVideoLoopEnd(8000,7910,60));
        QVERIFY(!nearVideoLoopEnd(3167,3080,-1));
        QVERIFY(!nearVideoLoopEnd(3167,3080,200));
        QVERIFY(!nearVideoLoopEnd(3167,2500,100));
        QVERIFY(!nearVideoLoopEnd(3167,3167,0));
        QVERIFY(!nearVideoLoopEnd(400,380,0));
    }
    void animationResourceTypes() {
        QVERIFY(isAnimationImage("sprites.lod","M422Ae0","BMP"));
        QVERIFY(isAnimationImage("icons.lod","icon.PNG"));
        QVERIFY(!isAnimationImage("sounds.snd","sound","WAV"));
        QVERIFY(!isAnimationImage("intro.vid","movie.smk"));
        QVERIFY(!isAnimationImage("intro.vid","movie","SMK"));
        QVERIFY(!isAnimationImage("events.lod","NPCText.txt","BMP"));
        QVERIFY(!isAnimationImage("icons.lod","pal120","ACT"));
        QVERIFY(!isAnimationImage("games.lod","unknown"));
        QTemporaryDir d;const auto path=d.filePath("test.lod");
        QCOMPARE(previewEntryKey(previewKey("mmarch",path,{}),"icon"),previewKey("mmarch",path,"icon"));
    }
    void animationNaming() {
        const QStringList all{"bush08","bush09","dec01","dec02c","dec02A","dec02b","dec03a","sp76b80","sp76b60","sp76b70","sp76c60","Spell70b60","Spell70b70","Spell70b80","Splash1","Splash3","Splash2","TORCH05C","TORCH05B","TORCH05A","M422Ae2","M422Ae0","M422Ae1","M422Be0","M422Af0"};
        QVERIFY(animationFrames(all,"bush08").isEmpty()); QVERIFY(animationFrames(all,"dec01").isEmpty());
        QCOMPARE(animationFrames(all,"dec02b"),(QStringList{"dec02A","dec02b","dec02c"}));
        QCOMPARE(animationFrames(all,"sp76b70"),(QStringList{"sp76b60","sp76b70","sp76b80"}));
        QCOMPARE(animationFrames(all,"Spell70b80"),(QStringList{"Spell70b60","Spell70b70","Spell70b80"}));
        QCOMPARE(animationFrames(all,"Splash2"),(QStringList{"Splash1","Splash2","Splash3"}));
        QCOMPARE(animationFrames(all,"TORCH05C"),(QStringList{"TORCH05A","TORCH05B","TORCH05C"}));
        QCOMPARE(animationFrames(all,"M422Ae1"),(QStringList{"M422Ae0","M422Ae1","M422Ae2"}));
        QVERIFY(animationFrames({"dec02a","dec02c"},"dec02a").isEmpty());
        QVERIFY(animationFrames({"dec02a","DEC02A","dec02b"},"dec02b").isEmpty());
        QVERIFY(readableSize(25*1024*1024).endsWith(" MiB")); QVERIFY(readableSize(-1)==QStringLiteral("—"));
    }

    void originalWaveMetadata() {
        QByteArray wav(36,'\0');wav.replace(0,4,"RIFF");put32(wav,4,28);wav.replace(8,4,"WAVE");wav.replace(12,4,"fmt ");put32(wav,16,16);put16(wav,20,17);put16(wav,22,1);put32(wav,24,22050);put16(wav,34,4);
        const auto info=waveInfo(wav);QVERIFY(info.valid());QCOMPARE(info.codec,QString("IMA ADPCM"));QCOMPARE(info.sampleRate,22050);QCOMPARE(info.channels,1);QCOMPARE(info.bits,4);QVERIFY(!waveInfo("bad").valid());
    }
    void archiveRouting() {
        for (const auto &path : QStringList{"events.lod", "Icons.LOD", "sounds.SND", "intro.vid", "game.MM7", "x.mm6", "a.dod", "a.pac", "a.lwd", "a.HWL"}) QVERIFY(isArchivePath(path));
        for (const auto &path : QStringList{"items.txt", "icon.bmp", "events.lod.bak", "game.mm7.txt", "foo"}) QVERIFY(!isArchivePath(path));
    }
    void aspectFit() {
        QCOMPARE(fitImageSize(QSize(256,128),QSize(400,400)),QSize(400,200));
        QCOMPARE(fitImageSize(QSize(128,256),QSize(400,200)),QSize(100,200));
        QCOMPARE(fitImageSize(QSize(256,256),QSize(500,200)),QSize(200,200));
        QVERIFY(fitImageSize(QSize(0,0),QSize(400,400)).isEmpty());
    }
    void nativeVid() {
        QTemporaryDir dir; QVERIFY(dir.isValid()); const auto path=dir.filePath("test.vid");
        const QByteArray a("SMK2first"), b("SMK4second");
        // Directory entries are deliberately out of physical order.
        QByteArray vid(4+2*44,'\0'); put32(vid,0,2);
        vid.replace(4,10,"second.smk"); put32(vid,44,vid.size()+a.size());
        vid.replace(48,5,"first"); put32(vid,88,vid.size());
        vid+=a; vid+=b; QVERIFY(writeFile(path,vid));
        auto index=readVidIndex(path); QVERIFY2(index.error.isEmpty(),qPrintable(index.error));
        QCOMPARE(index.entries.size(),2); QCOMPARE(index.entries.first().size,qint64(b.size()));
        QCOMPARE(readLodBytes(path,index.entries.first(),0,index.entries.first().size),b);
        QCOMPARE(readLodBytes(path,index.entries.last(),0,index.entries.last().size),a);
        QCOMPARE(resourceExtensions(path).value("first"),QString("SMK"));
        QVERIFY(isSmacker(a)); QVERIFY(isSmacker(b)); QVERIFY(!isSmacker("RIFF"));
        put32(vid,88,0xffffffff); QVERIFY(writeFile(path,vid)); QVERIFY(!readVidIndex(path).error.isEmpty());
    }
    void archiveTypesAndDirectVideo() {
        QTemporaryDir dir; QVERIFY(dir.isValid());
        const auto lod=dir.filePath("unrelated-name.lod");
        QVERIFY(writeFile(lod,fixtureLod("icons","item",QByteArray(48,'\0'))));
        QVERIFY(archiveTypeName(lod).contains("mmiconslod"));
        const auto maps=dir.filePath("maps.lod"); QByteArray mapData(16,'\0'); put32(mapData,0,0x16741);put32(mapData,4,0x6969766d);
        QVERIFY(writeFile(maps,fixtureLod("maps","out01.odm",mapData)));
        QVERIFY(archiveTypeName(maps).contains("mm78gameslod"));
        for(const auto &type:QStringList{"mmiconslod","mmbitmapslod","mmspriteslod","mm8loclod","mm6gameslod","mm78gameslod","mm6save","mm78save","mmsnd","h3snd","mm6vid","h3mm78vid","h3lod"}) QVERIFY(archiveTypeDescription(type)!=type);
        const auto vid=dir.filePath("direct.vid");
        QByteArray smk(104,'\0'); smk.replace(0,4,"SMK2");put32(smk,76,0xe0005622);smk+="direct-preview-test";
        QByteArray data(48,'\0'); put32(data,0,1);data.replace(4,8,"test.smk");put32(data,44,48);data+=smk;
        QVERIFY(writeFile(vid,data));QVERIFY(archiveTypeName(vid).contains("h3mm78vid"));
        const auto preview=loadPreview("/nonexistent/mmarch",vid,"test.smk");
        QVERIFY2(preview.error.isEmpty(),qPrintable(preview.error));QVERIFY(preview.video);QVERIFY(preview.directSmacker);QVERIFY(preview.expectsAudio);QCOMPARE(preview.bytes,smk);
    }
    void fontAtlas() {
        QByteArray font(4128+6,'\0');font[0]=char(65);font[1]=char(65);font[5]=char(2);
        put32(font,32+65*12+4,3);put32(font,3104+65*4,0);
        font[4128]=char(255);font[4129]=char(1);font[4132]=char(255);
        int h=0,n=0,lo=0,hi=0;const auto im=decodeFontAtlas(font,h,n,lo,hi);
        QVERIFY(!im.isNull());QCOMPARE(h,2);QCOMPARE(n,1);QCOMPARE(lo,65);QCOMPARE(hi,65);
        QCOMPARE(im.pixel(18+7,4*15+10),qRgb(255,255,255));
        QCOMPARE(im.pixel(18+8,4*15+10),qRgb(20,20,20));
        put32(font,3104+65*4,1);QVERIFY(decodeFontAtlas(font,h,n,lo,hi).isNull());
        QVERIFY(decodeFontAtlas("short",h,n,lo,hi).isNull());
    }
    void realFontOptional() {
        const auto dir=qEnvironmentVariable("MMQT_SMACKER_SAMPLE_DIR");if(dir.isEmpty())QSKIP("Set sample directory.");
        const auto font=readFile(QDir(dir).filePath("ARRUS.FNT"));if(font.isEmpty())QSKIP("ARRUS.FNT not supplied.");
        int h=0,n=0,lo=0,hi=0;QVERIFY(!decodeFontAtlas(font,h,n,lo,hi).isNull());QCOMPARE(h,19);QCOMPARE(lo,31);QCOMPARE(hi,255);QVERIFY(n>100);
    }
    void realBinkBufferedOptional() {
        const auto dir=qEnvironmentVariable("MMQT_SMACKER_SAMPLE_DIR");if(dir.isEmpty())QSKIP("Set sample directory.");
        const auto path=QDir(dir).filePath("new.vid");if(!QFile::exists(path))QSKIP("new.vid not supplied.");
        QSettings settings;const auto oldBuffered=settings.value("preview/binkBuffered"),oldCompat=settings.value("preview/binkCompat");
        settings.setValue("preview/binkBuffered",true);settings.setValue("preview/binkCompat",false);
        const auto index=readVidIndex(path);PreviewData d;if(!index.entries.isEmpty())d=loadPreview("/nonexistent/mmarch",path,index.entries.first().name);
        if(oldBuffered.isValid())settings.setValue("preview/binkBuffered",oldBuffered);else settings.remove("preview/binkBuffered");
        if(oldCompat.isValid())settings.setValue("preview/binkCompat",oldCompat);else settings.remove("preview/binkCompat");
        QVERIFY2(d.smacker&&d.smacker->bink,qPrintable(d.error));QCOMPARE(d.smacker->frames.size(),qsizetype(174));QCOMPARE(d.smacker->pcm.size(),qsizetype(1278900));QCOMPARE(d.smacker->durationUs(),qint64(14500000));
    }
    void binkVideoPreview() {
        QTemporaryDir dir;QVERIFY(dir.isValid());const auto path=dir.filePath("bink.vid");
        QByteArray bik(64,'\0');bik.replace(0,4,"BIKf");put32(bik,4,56);put32(bik,8,174);put32(bik,20,320);put32(bik,24,240);put32(bik,28,12);put32(bik,32,1);put32(bik,40,1);
        QByteArray vid(48,'\0');put32(vid,0,1);vid.replace(4,5,"movie");put32(vid,44,48);vid+=bik;
        QVERIFY(writeFile(path,vid));const auto index=readVidIndex(path);QVERIFY2(index.error.isEmpty(),qPrintable(index.error));QCOMPARE(index.entries.size(),1);
        QCOMPARE(resourceExtensions(path).value("movie"),QString("BIK"));QVERIFY(isBink(bik));QVERIFY(!isBink("SMK2"));
        QSettings settings;const auto oldBuffered=settings.value("preview/binkBuffered"),oldCompat=settings.value("preview/binkCompat");settings.setValue("preview/binkBuffered",false);settings.setValue("preview/binkCompat",false);
        const auto preview=loadPreview("/nonexistent/mmarch",path,"movie");
        if(oldBuffered.isValid())settings.setValue("preview/binkBuffered",oldBuffered);else settings.remove("preview/binkBuffered");if(oldCompat.isValid())settings.setValue("preview/binkCompat",oldCompat);else settings.remove("preview/binkCompat");
        QVERIFY2(preview.error.isEmpty(),qPrintable(preview.error));QVERIFY(preview.video&&preview.bink&&preview.directBink&&preview.expectsAudio);QCOMPARE(preview.originalSize,QSize(320,240));QCOMPARE(preview.originalFps,12.0);QCOMPARE(preview.videoDurationMs,qint64(14500));QCOMPARE(preview.bytes,bik);
    }
    void nativeSnd() {
        QTemporaryDir dir; QVERIFY(dir.isValid()); const auto path=dir.filePath("sound.snd");
        QByteArray wav(44+1024,'\0'); wav.replace(0,4,"RIFF"); put32(wav,4,wav.size()-8); wav.replace(8,8,"WAVEfmt "); put32(wav,16,16); put16(wav,20,1); put16(wav,22,1); put32(wav,24,22050); put32(wav,28,44100); put16(wav,32,2); put16(wav,34,16); wav.replace(36,4,"data"); put32(wav,40,1024);
        const auto compressed=qCompress(wav).mid(4); QVERIFY(compressed.size()<wav.size());
        QByteArray snd(4+2*52,'\0'); put32(snd,0,2); snd.replace(4,4,"test"); put32(snd,44,snd.size()); put32(snd,48,compressed.size()); put32(snd,52,wav.size());
        snd.replace(56,3,"raw"); put32(snd,96,snd.size()+compressed.size()); put32(snd,100,wav.size()); put32(snd,104,wav.size()); snd+=compressed; snd+=wav;
        QVERIFY(writeFile(path,snd)); auto index=readSndIndex(path); QVERIFY2(index.error.isEmpty(),qPrintable(index.error)); QCOMPARE(index.entries.size(),2);
        QString error; QCOMPARE(readSndWave(path,index.entries.first(),error),wav); QVERIFY(error.isEmpty()); QCOMPARE(readSndWave(path,index.entries.last(),error),wav);
        QCOMPARE(resourceExtensions(path).value("test"),QString("WAV"));
        const auto stats=resourceStats(path); QCOMPARE(stats.value("test.wav").stored,qint64(compressed.size())); QCOMPARE(stats.value("test").expanded,qint64(wav.size()));
        const auto peaks=wavePeaks(wav); QCOMPARE(peaks.size(),512); QCOMPARE(peaks.first(),0.0f);
        auto loud=wav; put16(loud,44,0x8000); QCOMPARE(wavePeaks(loud).first(),1.0f); QVERIFY(wavePeaks(wav.left(40)).isEmpty());
        const auto preview=loadPreview("/nonexistent/mmarch",path,"test"); QVERIFY2(preview.error.isEmpty(),qPrintable(preview.error)); QVERIFY(preview.audio); QVERIFY(!preview.text); QCOMPARE(preview.bytes,wav); QCOMPARE(preview.name,QString("test.wav"));
        put32(snd,44,0xffffffff); QVERIFY(writeFile(path,snd)); QVERIFY(!readSndIndex(path).error.isEmpty());
    }
    void paletteDiscovery() {
        QTemporaryDir dir; QVERIFY(dir.isValid());
        const auto archive=dir.filePath("bitmaps.lod");
        QVERIFY(writeFile(archive,fixtureLod("bitmaps","pal023",QByteArray(816,'\0'))));
        const auto ids=availablePalettes(dir.filePath("sprites.lod")); QVERIFY(ids.contains(23)); QCOMPARE(ids.value(23),QStringList{"bitmaps.lod"});
        QVERIFY(!ids.contains(24));
        auto data=QByteArray(48,'\0'); QByteArray rgb(768,'\0'); rgb[0]=char(255); auto compressed=qCompress(rgb).mid(4);
        put32(data,20,compressed.size()); put32(data,40,rgb.size()); data+=compressed;
        QVERIFY(writeFile(dir.filePath("patch.bitmaps.lod"),fixtureLod("bitmaps","pal023",data)));
        const auto resources=paletteResources(dir.filePath("sprites.lod")); QCOMPARE(resources.size(),2); QCOMPARE(resources.last().rgb,rgb);
        QVERIFY(writeFile(dir.filePath("broken.bitmaps.lod"),fixtureLod("bitmaps","pal024",QByteArray(768,'\0'))));
        QVERIFY(!availablePalettes(dir.filePath("sprites.lod")).contains(24));
    }
    void nativeIndexed() {
        QTemporaryDir dir; QVERIFY(dir.isValid()); const auto path=dir.filePath("icons.lod");
        QByteArray data(48+4+768,'\0'); data.replace(0,4,"icon"); put32(data,16,4); put32(data,20,4);
        put16(data,24,2); put16(data,26,2); put16(data,36,17); data[49]=1; data[50]=2; data[51]=3;
        data[52]=char(255); data[56]=char(255); data[60]=char(255);
        QVERIFY(writeFile(path,fixtureLod("icons","icon",data)));
        auto index=readLodIndex(path); QVERIFY2(index.error.isEmpty(),qPrintable(index.error)); QCOMPARE(index.entries.size(),1); QCOMPARE(resourceExtensions(path).value("icon"),QString("BMP"));
        const auto entry=index.entries.first(); QCOMPARE(readLodBytes(path,entry,0,4),QByteArray("icon"));
        auto info=readPictureInfo(index,data,entry.size); QCOMPARE(info.palette,17); QCOMPARE(info.dimensions,QSize(2,2));
        auto image=decodeIndexed(path,index,entry); QCOMPARE(image.size(),QSize(2,2)); QCOMPARE(image.pixelColor(0,0),QColor(Qt::red)); QCOMPARE(image.pixelColor(1,0),QColor(Qt::green));
        auto preview=loadPreview("/nonexistent/mmarch",path,"icon"); QVERIFY2(preview.error.isEmpty(),qPrintable(preview.error)); QCOMPARE(preview.palette,17); QCOMPARE(preview.image.size(),QSize(2,2));
        auto malformed=fixtureLod("icons","icon",data); put32(malformed,304,0xffffffff); QVERIFY(writeFile(path,malformed)); QVERIFY(!readLodIndex(path).error.isEmpty());
    }
    void missingPalettePreview() {
        QTemporaryDir dir; QVERIFY(dir.isValid());
        QByteArray image(48+4+768,'\0'); put32(image,16,4); put32(image,20,4); put16(image,24,2); put16(image,26,2); put16(image,36,23);
        const auto path=dir.filePath("patch.bitmaps.lod"); QVERIFY(writeFile(path,fixtureLod("bitmaps","texture",image)));
        auto preview=loadPreview("/nonexistent/mmarch",path,"texture"); QVERIFY(preview.image.isNull()); QVERIFY(preview.error.contains("No matching palette 23")); QCOMPARE(preview.palette,23);
        QVERIFY(writeFile(dir.filePath("bitmaps.lod"),fixtureLod("bitmaps","pal023",QByteArray(816,'\0'))));
        preview=loadPreview("/nonexistent/mmarch",path,"texture"); QVERIFY2(preview.error.isEmpty(),qPrintable(preview.error)); QVERIFY(!preview.image.isNull()); QVERIFY(preview.paletteStatus.contains("Embedded RGB"));
#ifndef Q_OS_WIN
        const auto spritePath=dir.filePath("sprites.lod"), cli=dir.filePath("fake mmarch");
        QByteArray sprite(50,'\0'); put32(sprite,12,2); put16(sprite,16,2); put16(sprite,18,2); put16(sprite,20,120);
        QVERIFY(writeFile(spritePath,fixtureLod("sprites","sprite",sprite)));
        QVERIFY(writeFile(cli,"#!/bin/sh\nprintf raw > \"$3/sprite.bmp\"\n"));
        QVERIFY(QFile::setPermissions(cli,QFile::ReadOwner|QFile::WriteOwner|QFile::ExeOwner));
        preview=loadPreview(cli,spritePath,"sprite"); QVERIFY(preview.image.isNull()); QVERIFY(preview.error.contains("No matching palette 120"));
        QImage fake(2,2,QImage::Format_RGB32);fake.fill(Qt::red);QVERIFY(fake.save(dir.filePath("valid.bmp"),"BMP"));
        QVERIFY(writeFile(cli,"#!/bin/sh\ncp \"$(dirname \"$0\")/valid.bmp\" \"$3/sprite.bmp\"\n"));
        preview=loadPreview(cli,spritePath,"sprite"); QVERIFY2(preview.error.isEmpty(),qPrintable(preview.error)); QVERIFY(preview.paletteStatus.contains("possible fixup"));
#endif
    }
    void nativeLwdAndSpriteMetadata() {
        QTemporaryDir dir; QVERIFY(dir.isValid()); const auto path=dir.filePath("textures.lwd");
        QByteArray data(48+12,'\0'); data.replace(0,4,"test"); put32(data,16,4); put32(data,20,12); put16(data,24,2); put16(data,26,2); put16(data,28,1); put16(data,30,1);
        data[50]=char(255); data[52]=char(255); QVERIFY(writeFile(path,fixtureLod("bitmaps","test",data)));
        auto index=readLodIndex(path); QVERIFY(index.error.isEmpty()); auto entry=index.entries.first(); auto info=readPictureInfo(index,data,entry.size); QVERIFY(info.fullColor);
        QString error; auto image=decodeLwd(path,index,entry,error); QVERIFY2(!image.isNull(),qPrintable(error)); QCOMPARE(image.pixelColor(0,0),QColor(Qt::red)); QCOMPARE(image.pixelColor(1,0),QColor(Qt::green));
        const auto compressed=qCompress(data.mid(48)).mid(4); auto packed=data.left(48)+compressed; put32(packed,20,compressed.size()); put32(packed,40,12);
        QVERIFY(writeFile(path,fixtureLod("bitmaps","test",packed))); index=readLodIndex(path); QVERIFY(index.error.isEmpty()); image=decodeLwd(path,index,index.entries.first(),error); QVERIFY(!image.isNull()); QCOMPARE(image.pixelColor(0,0),QColor(Qt::red));
        MMArchBackend native(QString{});
        const auto duplicate = dir.filePath("copy.lwd");
        QVERIFY(native.execute({Operation::Duplicate, path, {}, duplicate}).ok);
        const auto comparison = native.execute({Operation::Compare, path, {duplicate}});
        QVERIFY(comparison.ok);
        QVERIFY(comparison.message.contains("identical"));
        QVERIFY(native.execute({Operation::Extract, path, {"test"}, dir.path()}).ok);
        QCOMPARE(QImage(dir.filePath("test.bmp")).pixelColor(0, 0), QColor(Qt::red));
        QByteArray sprite(50,'\0'); put32(sprite,12,2); put16(sprite,16,2); put16(sprite,18,2); put16(sprite,20,120);
        const auto spritePath=dir.filePath("sprites.lod"); QVERIFY(writeFile(spritePath,fixtureLod("sprites","sprite",sprite))); index=readLodIndex(spritePath); QVERIFY(index.error.isEmpty()); info=readPictureInfo(index,sprite,sprite.size()); QCOMPARE(info.palette,120); QCOMPARE(info.dimensions,QSize(2,2));
        const auto hwl=dir.filePath("d3dbitmap.hwl"); QVERIFY(writeFile(hwl,"not LOD")); QVERIFY(!readLodIndex(hwl).error.isEmpty());
    }
    void textureClipboardRoundTrip() {
        QTemporaryDir dir;
        const auto lwd = dir.filePath("water.bitmaps.lwd"), hwl = dir.filePath("textures.hwl");
        QByteArray data(48+6+4, '\0');
        data.replace(0, 5, "water");
        put32(data, 16, 2); put32(data, 20, 6);
        put16(data, 24, 64); put16(data, 26, 32); // Logical and stored dimensions can differ.
        put16(data, 28, 1);
        data.replace(48, 6, QByteArray::fromHex("fc00fc2680d2"));
        put32(data, 54, 0xfc00fc);
        auto original = fixtureLod("bitmaps", "water", data);
        put32(original, 276, original.size()-288);
        QVERIFY(writeFile(lwd, original));
        QByteArray cache(12, '\0'); cache.replace(0, 4, "D3DT"); put32(cache, 4, 8);
        QVERIFY(writeFile(hwl, cache));
        const MMArchBackend backend(QString{});
        auto transfer = [&](const QString &from, const QString &to, bool cut) {
            QFileInfo source(from);
            Request request{Operation::Transfer, to, {"water"}, {}, true};
            request.sourceArchive = from; request.sourceSize = source.size();
            request.sourceModified = source.lastModified(); request.cut = cut;
            return backend.execute(request);
        };
        auto copied = transfer(lwd, hwl, false);
        QVERIFY2(copied.ok, qPrintable(copied.error));
        QCOMPARE(readFile(lwd), original);
        const auto preview = loadPreview({}, hwl, "water");
        QVERIFY2(preview.error.isEmpty(), qPrintable(preview.error));
        QCOMPARE(preview.image.size(), QSize(2, 1));
        QCOMPARE(preview.image.pixelColor(0, 0).alpha(), 0);
        QCOMPARE(preview.image.pixelColor(1, 0), QColor(214, 132, 33));
        const auto moved = transfer(hwl, lwd, true);
        QVERIFY2(moved.ok && moved.sourceRemoved, qPrintable(moved.error+moved.message));
        QCOMPARE(readFile(hwl), cache);
        const auto decoded = loadPreview({}, lwd, "water");
        QVERIFY2(decoded.error.isEmpty(), qPrintable(decoded.error));
        QCOMPARE(decoded.image.pixelColor(0, 0).alpha(), 0);
        QCOMPARE(decoded.image.pixelColor(1, 0), preview.image.pixelColor(1, 0));
        const auto header = readLodBytes(lwd, readLodIndex(lwd).entries.first(), 0, 48);
        QCOMPARE(qFromLittleEndian<quint16>(header.constData()+24), 64);
        QCOMPARE(qFromLittleEndian<quint16>(header.constData()+26), 32);
        const auto backups = MMArchBackend::backupFiles(lwd, {});
        QCOMPARE(backups.size(), 1);
        QCOMPARE(readFile(backups.first()), original);

        // A failed conversion must leave both archives intact, including on Cut.
        auto invalid = original;
        put32(invalid, 320+16, 0);
        QVERIFY(writeFile(lwd, invalid));
        const auto failed = transfer(lwd, hwl, true);
        QVERIFY(!failed.ok);
        QCOMPARE(readFile(lwd), invalid);
        QCOMPARE(readFile(hwl), cache);
    }
    void nativeHwl() {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const auto path = dir.filePath("textures.HWL");
        QByteArray pixels(4, '\0');
        put16(pixels, 0, 0xfc00); // opaque red
        put16(pixels, 2, 0x001f); // transparent blue
        QByteArray header(36, '\0');
        put32(header, 20, 2);
        put32(header, 24, 1);
        QByteArray archive("D3DT0000", 8);
        archive += header + pixels;
        const int packedOffset = archive.size();
        const auto packed = qCompress(pixels).mid(4);
        put32(header, 0, packed.size());
        archive += header + packed;
        const int table = archive.size();
        put32(archive, 4, table);
        QByteArray directory(52, '\0');
        put32(directory, 0, 2);
        directory.replace(4, 6, "packed");
        directory.replace(24, 3, "raw");
        put32(directory, 44, packedOffset);
        put32(directory, 48, 8);
        archive += directory;
        QVERIFY(writeFile(path, archive));
        MMArchBackend backend(QString{});
        auto result = backend.execute({Operation::List, path});
        QVERIFY2(result.ok, qPrintable(result.error));
        QCOMPARE(result.entries, QStringList({"packed", "raw"}));
        result = backend.execute({Operation::Extract, path, {}, dir.path()});
        QVERIFY2(result.ok, qPrintable(result.error));
        for (const auto &name : {QString("packed"), QString("raw")}) {
            auto preview = loadPreview({}, path, name);
            QVERIFY2(preview.error.isEmpty(), qPrintable(preview.error));
            QCOMPARE(preview.originalSize, QSize(2, 1));
            QCOMPARE(preview.image.pixelColor(0, 0), QColor(Qt::red));
            QCOMPARE(preview.image.pixelColor(1, 0), QColor(0, 0, 255, 0));
            QImage exported(dir.filePath(name+".png"));
            QCOMPARE(exported.pixelColor(0, 0), QColor(Qt::red));
            QCOMPARE(exported.pixelColor(1, 0).alpha(), 0);
        }
        QVERIFY(!backend.execute({Operation::Extract, path, {}, dir.path()}).ok);
        archive[packedOffset+36] = 0;
        QVERIFY(writeFile(path, archive));
        auto index = readLodIndex(path);
        QString error;
        QVERIFY(decodeHwl(path, index.entries.first(), error).isNull());
        QVERIFY(!error.isEmpty());
        put32(archive, table+48, table);
        QVERIFY(writeFile(path, archive));
        QVERIFY(!backend.execute({Operation::List, path}).ok);
    }
    void pcxRunsAcrossColorPlanes() {
#ifdef Q_OS_WIN
        QSKIP("POSIX fixture");
#else
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const auto archive = dir.filePath("icons.lod");
        const auto cli = dir.filePath("fake mmarch");
        QVERIFY(writeFile(archive, "dummy archive"));
        QVERIFY(writeFile(cli, "#!/bin/sh\ncp \"$(dirname \"$0\")/Title.pcx\" \"$3/Title.pcx\"\n"));
        QVERIFY(QFile::setPermissions(cli, QFile::ReadOwner | QFile::WriteOwner | QFile::ExeOwner));

        QByteArray pcx(128, '\0');
        pcx.replace(0, 4, QByteArray::fromHex("0a050108"));
        put16(pcx, 8, 2);
        put16(pcx, 10, 1);
        pcx[65] = 3;
        put16(pcx, 66, 4);
        // Each four-byte plane contains three pixels and one padding byte.
        // The first row spans red to green, and the second spans green to blue.
        pcx += QByteArray::fromHex("0a141ec328323c46505a641516170018191ac31b1c00");
        const auto imagePath = dir.filePath("Title.pcx");
        QVERIFY(writeFile(imagePath, pcx));

        const auto preview = loadPreview(cli, archive, "Title.pcx");
        QVERIFY2(preview.error.isEmpty(), qPrintable(preview.error));
        QCOMPARE(preview.originalSize, QSize(3, 2));
        QCOMPARE(preview.image.size(), QSize(3, 2));
        QCOMPARE(preview.image.pixelColor(0, 0), QColor(10, 40, 70));
        QCOMPARE(preview.image.pixelColor(2, 0), QColor(30, 50, 90));
        QCOMPARE(preview.image.pixelColor(0, 1), QColor(21, 24, 27));
        QCOMPARE(preview.image.pixelColor(2, 1), QColor(23, 26, 28));

        pcx.chop(3);
        QVERIFY(writeFile(imagePath, pcx));
        QVERIFY(loadPreview(cli, archive, "Title.pcx").image.isNull());
#endif
    }
    void previewSingleInvocation() {
#ifdef Q_OS_WIN
        QSKIP("POSIX fixture");
#else
        QTemporaryDir temp; QVERIFY(temp.isValid());
        const auto cli = temp.filePath("fake mmarch"); const auto archive = temp.filePath("icons.lod");
        QVERIFY(writeFile(archive, "dummy archive"));
        QImage image(32, 16, QImage::Format_RGB32); image.fill(Qt::red); QVERIFY(image.save(temp.filePath("fixture.bmp"), "BMP"));
        QVERIFY(writeFile(cli, R"SH(#!/bin/sh
base=$(dirname "$0")
printf '%s\n' "$1" >> "$base/calls"
[ "$1" = extract ] || exit 1
case "$4" in
  icon) cp "$base/fixture.bmp" "$3/icon.bmp";;
  items.txt) printf 'abc\r\n' > "$3/items.txt";;
  unknown.evt) printf '\001\002\003' > "$3/unknown.evt";;
  *.dlv|*.ddm) printf '\004\005\006' > "$3/$4";;
  error) echo 'simulated error' >&2;;
  empty) :;;
  *) exit 1;;
esac
)SH"));
        QVERIFY(QFile::setPermissions(cli, QFile::ReadOwner | QFile::WriteOwner | QFile::ExeOwner));
        const auto key = previewKey(cli, archive, "icon");
        auto result = loadPreview(cli, archive, "icon");
        QVERIFY2(result.error.isEmpty(), qPrintable(result.error)); QCOMPARE(result.name, QString("icon.bmp"));
        QCOMPARE(result.image.size(), QSize(32,16)); QCOMPARE(result.originalSize, QSize(32,16));
        QCOMPARE(readFile(temp.filePath("calls")), QByteArray("extract\n"));
        result = loadPreview(cli, archive, "items.txt"); QVERIFY(result.text); QCOMPARE(result.bytes, QByteArray("abc\r\n"));
        result = loadPreview(cli, archive, "unknown.evt"); QVERIFY(!result.text); QCOMPARE(result.bytes.size(), 3);
        // Dynamic state files must be extracted themselves, not substituted
        // with the companion BLV/ODM (which need not even exist).
        for(const auto &name:QStringList{"hub.dlv","amber-east.ddm"}) {
            result=loadPreview(cli,archive,name);
            QVERIFY2(result.error.isEmpty(),qPrintable(result.error));
            QCOMPARE(result.name,name); QCOMPARE(result.bytes,QByteArray::fromHex("040506"));
            QVERIFY(!result.text);
#ifdef MMQT_ENABLE_3D
            QVERIFY(!result.map);
#endif
        }
        QVERIFY(!loadPreview(cli, archive, "error").error.isEmpty());
        QVERIFY(!loadPreview(cli, archive, "empty").error.isEmpty());
        const auto calls = readFile(temp.filePath("calls"));
        QVERIFY(!loadPreview(cli, archive, "*").error.isEmpty());
        auto cancel = std::make_shared<std::atomic_bool>(true); QVERIFY(loadPreview(cli, archive, "icon", cancel).cancelled);
        QCOMPARE(readFile(temp.filePath("calls")), calls);
        QVERIFY(writeFile(archive, "different size")); QVERIFY(previewKey(cli, archive, "icon") != key);
        const auto sprites = temp.filePath("sprites.lod"); QVERIFY(writeFile(sprites, "sprite archive"));
        const auto old = previewKey(cli, sprites, "sprite"); QVERIFY(writeFile(temp.filePath("bitmaps.lod"), "palette"));
        QVERIFY(previewKey(cli, sprites, "sprite") != old);
#endif
    }
};
QTEST_GUILESS_MAIN(PreviewTests)
#include "PreviewTests.moc"
