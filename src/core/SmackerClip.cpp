#include "SmackerClip.h"
#include <QtEndian>
#include <algorithm>
#include <cmath>
#include <cstring>
#include <limits>
#include <type_traits>
#ifdef MMQT_HAVE_SMACKER
#include <smacker.h>
#endif
namespace mmqt {
qint64 SmackerClip::durationUs() const {
    if(rate>0 && channels>0 && (bits==8||bits==16) && !pcm.isEmpty()) return qRound64(double(pcm.size()/(channels*(bits/8)))*1000000.0/rate);
    return qRound64(frameUs*frames.size());
}
qint64 SmackerClip::memoryBytes() const {
    qint64 n=pcm.size();for(const auto &im:frames)n+=im.sizeInBytes()+1024;return n;
}
int smackerCycleSamples(const QByteArray &pcm,int channels,int bits,int rate,double frameUs,int logicalFrames,bool ring,int &cycleFrames){
    cycleFrames=logicalFrames;
    if(channels<1||channels>2||(bits!=8&&bits!=16)||rate<=0||rate>192000||!std::isfinite(frameUs)||frameUs<=0||frameUs>1000000||logicalFrames<=0||logicalFrames>100000)return 0;
    const int stride=channels*(bits/8), total=int(pcm.size()/stride);
    const auto nominal=[&](int frames){return int(std::clamp(qRound64(frames*frameUs*rate/1e6),qint64(1),qint64(16000000)));};
    int result=nominal(logicalFrames);
    if(!ring)return result;
    // A ring frame normally is not a separate logical frame. Some MM clips
    // also contain audio look-ahead that repeats after the physical frame count.
    // Compare the actual samples, not merely the container's total audio length.
    auto sample=[&](int f,int c){const char *p=pcm.constData()+f*stride+c*(bits/8);return bits==8?(int(uchar(*p))-128)*256:int(qFromLittleEndian<qint16>(p));};
    const int probe=std::min({2048,total/4,result/2});if(probe<128)return result;
    double energy=0;for(int i=0;i<probe;++i)for(int c=0;c<channels;++c){const double v=sample(i,c);energy+=v*v;}
    if(energy<probe*channels*256.0)return result;
    double best=0.02;
    for(int count=logicalFrames;count<=logicalFrames+1;++count){const int target=nominal(count);const int radius=std::min(128,std::max(4,rate/500));
        for(int p=std::max(1,target-radius);p<=target+radius && p+probe<=total;++p){double err=0;for(int i=0;i<probe;++i)for(int c=0;c<channels;++c){const double d=sample(i,c)-sample(p+i,c);err+=d*d;}
            const double score=err/energy;if(score<best){best=score;result=p;cycleFrames=count;}
        }
    }return result;
}
std::shared_ptr<const SmackerClip> decodeSmacker(const QByteArray &bytes,const std::shared_ptr<std::atomic_bool> &cancel,QString &error,bool thumbnail){
#ifndef MMQT_HAVE_SMACKER
    Q_UNUSED(bytes);Q_UNUSED(cancel);Q_UNUSED(thumbnail);error="Native Smacker decoder disabled at build time.";return {};
#else
    const auto fail=[&](const QString &message)->std::shared_ptr<const SmackerClip>{error=message;return {};};
    if(bytes.size()<104 || bytes.size()>64*1024*1024 || (bytes.left(4)!="SMK2"&&bytes.left(4)!="SMK4"))return fail("Invalid Smacker header.");
    auto u32=[&](qint64 pos){return qFromLittleEndian<quint32>(bytes.constData()+pos);};
    const quint32 w=u32(4),h=u32(8),logical=u32(12),flags=u32(20);
    const qint32 tick=qint32(u32(16));const double frameUs=tick<0?-double(tick)*10:double(tick)*1000;
    const bool ring=flags&1;const qint64 physical=qint64(logical)+ring;
    if(!w||!h||w>2048||h>2048||(w%4)||(h%4)||!logical||physical>100000||frameUs<1000||frameUs>1000000||flags&~7u)return fail("Unsupported Smacker dimensions, flags or timing.");
    // The native short-clip path has a strict memory ceiling; long cutscenes retain Qt playback.
    const qint64 pixels=qint64((w+3)&~3u)*h;
    if(!thumbnail&&(physical>2048||physical*(pixels+1024)>40*1024*1024||frameUs*physical>120e6))return fail("Clip exceeds native short-preview budget.");
    qint64 pos=104+physical*5+u32(52);if(pos>bytes.size()||u32(52)>16*1024*1024)return fail("Invalid Smacker chunk table.");
    for(int i=0;i<4;++i)if(u32(56+i*4)>8*1024*1024)return fail("Smacker Huffman tree exceeds preview budget.");
    for(int t=0;t<7;++t)if(u32(24+t*4)>4*1024*1024||((u32(72+t*4)&0x40000000u)&&!u32(24+t*4)))return fail("Smacker audio chunk exceeds preview budget.");
    // Validate the outer chunk and audio block bounds before handing data to legacy C code.
    for(qint64 i=0;i<physical;++i){
        if(cancel&&cancel->load())return fail("Cancelled");
        const qint64 n=u32(104+i*4)&~3u;if(n<=0||n>bytes.size()-pos)return fail("Invalid Smacker frame size.");
        qint64 p=pos,end=pos+n;const unsigned type=uchar(bytes.at(104+physical*4+i));
        if(type&1){const int len=4*uchar(bytes.at(p));if(len<4||len>end-p)return fail("Invalid Smacker palette block.");p+=len;}
        for(int t=0;t<7;++t)if(type&(2u<<t)){
            if(end-p<4)return fail("Invalid Smacker audio block.");const quint32 len=u32(p);const quint32 af=u32(72+t*4),max=u32(24+t*4);
            if(!(af&0x40000000u)||!max||len<4||len>quint64(end-p))return fail("Invalid Smacker audio block length.");
            if(af&0x80000000u){const quint32 stride=((af&0x20000000u)?2u:1u)*((af&0x10000000u)?2u:1u);if(len<8||u32(p+4)<stride||u32(p+4)%stride||u32(p+4)>max)return fail("Invalid Smacker decoded audio size.");}
            else if(len-4>max)return fail("Invalid PCM block size.");p+=len;
        }
        if(p>=end)return fail("Missing Smacker video payload.");pos=end;
    }
    using Handle=std::unique_ptr<std::remove_pointer_t<smk>,decltype(&smk_close)>;
    Handle s(smk_open_memory(reinterpret_cast<const unsigned char*>(bytes.constData()),static_cast<unsigned long>(bytes.size())),&smk_close);
    if(!s)return fail("libsmacker could not open this clip.");
    unsigned long sw=0,sh=0,sf=0;double us=0;unsigned char ymode=0,mask=0,ch[7]={},depth[7]={};unsigned long rates[7]={};
    if(smk_info_video(s.get(),&sw,&sh,&ymode)!=0||smk_info_all(s.get(),nullptr,&sf,&us)!=0||sw!=w||sh!=h||sf!=logical||!std::isfinite(us)||us<=0)return fail("Unexpected decoder metadata.");
    if(ymode!=SMK_FLAG_Y_NONE)return fail("Interlaced or doubled Smacker preview uses compatibility playback.");
    auto clip=std::make_shared<SmackerClip>();clip->frameUs=us;clip->logicalFrames=int(logical);clip->ring=ring;
    int track=-1;if(!thumbnail){if(smk_info_audio(s.get(),&mask,ch,depth,rates)!=0)return fail("Cannot read Smacker audio metadata.");for(int i=0;i<7;++i)if(mask&(1u<<i)){track=i;break;}}
    if(track>=0){const auto af=u32(72+track*4);if((af&0x0c000000u)||rates[track]<4000||rates[track]>192000||(ch[track]!=1&&ch[track]!=2)||(depth[track]!=8&&depth[track]!=16))return fail("Unsupported Smacker audio codec or format.");clip->rate=int(rates[track]);clip->channels=ch[track];clip->bits=depth[track];}
    smk_enable_all(s.get(),static_cast<unsigned char>(SMK_VIDEO_TRACK|(track<0?0:1u<<track)));
    for(int i=0;i<(thumbnail?1:physical);++i){
        if(cancel&&cancel->load())return fail("Cancelled");
        const signed char status=i==0?smk_first(s.get()):smk_next(s.get());if(status<0||status==SMK_DONE)return fail("Smacker frame decoding failed.");
        const auto *pal=smk_get_palette(s.get()),*pixelsData=smk_get_video(s.get());if(!pal||!pixelsData)return fail("Missing Smacker frame data.");
        QImage frame(int(w),int(h),QImage::Format_Indexed8);if(frame.isNull())return fail("Cannot allocate Smacker frame.");
        QList<QRgb> colors;colors.reserve(256);for(int c=0;c<256;++c)colors.append(qRgb(pal[c*3],pal[c*3+1],pal[c*3+2]));frame.setColorTable(colors);
        for(int row=0;row<int(h);++row)std::memcpy(frame.scanLine(row),pixelsData+row*w,w);clip->frames.append(std::move(frame));
        if(track>=0){const auto n=smk_get_audio_size(s.get(),static_cast<unsigned char>(track));const auto *p=smk_get_audio(s.get(),static_cast<unsigned char>(track));if(n>4*1024*1024||clip->pcm.size()+qint64(n)>8*1024*1024|| (n&&!p))return fail("Smacker PCM exceeds preview budget.");if(n)clip->pcm.append(reinterpret_cast<const char*>(p),qsizetype(n));}
    }
    if(thumbnail)return clip;
    int cycle=int(logical);
    if(track>=0){if(clip->pcm.isEmpty())return fail("Decoder did not produce audio.");const int samples=smackerCycleSamples(clip->pcm,clip->channels,clip->bits,clip->rate,clip->frameUs,cycle,ring,cycle);const qint64 len=qint64(samples)*clip->channels*(clip->bits/8);if(len<=0||len>8*1024*1024)return fail("Invalid PCM cycle size.");if(clip->pcm.size()<len)clip->pcm.append(QByteArray(len-clip->pcm.size(),clip->bits==8?char(128):char(0)));else clip->pcm.truncate(len);}
    clip->frames.resize(cycle);return clip;
#endif
}
}
