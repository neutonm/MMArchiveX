#include "SmackerPlayer.h"
#include "SeekSlider.h"
#include <QAudioSink>
#include <QAudioFormat>
#include <QAudioDevice>
#include <QMediaDevices>
#include <QIODevice>
#include <QPainter>
#include <QDialog>
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QPushButton>
#include <QSlider>
#include <QTimer>
#include <QShortcut>
#include <QSettings>
#include <QSignalBlocker>
#include <algorithm>
#include <atomic>
#include <cstring>
namespace {
// Read-only cyclic PCM source. The audio device is opened once, and at each
// boundary the next bytes are supplied from the beginning of the same buffer.
// The read cursor belongs only to the audio consumer; GUI loop changes are atomic.
class LoopPcm final : public QIODevice {
public:
    LoopPcm(QByteArray pcm,qint64 start,bool loop,QObject *parent):QIODevice(parent),pcm_(std::move(pcm)),cursor_(start),loop_(loop){open(QIODevice::ReadOnly|QIODevice::Unbuffered);}
    void setLoop(bool loop){loop_.store(loop);}
    bool isSequential() const override{return true;}
    qint64 bytesAvailable() const override{return (loop_.load()?qint64(pcm_.size()):std::max(qint64(0),qint64(pcm_.size())-cursor_.load()))+QIODevice::bytesAvailable();}
    bool atEnd() const override{return !loop_.load()&&cursor_.load()>=pcm_.size();}
protected:
    qint64 readData(char *dest,qint64 max) override{
        if(pcm_.isEmpty()||max<=0)return 0;
        qint64 done=0,cursor=cursor_.load();while(done<max){if(cursor>=pcm_.size()){if(!loop_.load())break;cursor=0;}
            const qint64 n=std::min(max-done,qint64(pcm_.size())-cursor);std::memcpy(dest+done,pcm_.constData()+cursor,size_t(n));cursor+=n;done+=n;}cursor_.store(cursor);
        return done;
    }
    qint64 writeData(const char *,qint64) override{return -1;}
private:
    const QByteArray pcm_;std::atomic<qint64> cursor_;std::atomic_bool loop_;
};
QAudioFormat formatFor(const mmqt::SmackerClip &clip){QAudioFormat f;f.setSampleRate(clip.rate);f.setChannelCount(clip.channels);f.setSampleFormat(clip.bits==8?QAudioFormat::UInt8:QAudioFormat::Int16);return f;}
}
class SmackerCanvas final : public QWidget {
public:
    explicit SmackerCanvas(QWidget *p):QWidget(p){setMinimumSize(0,120);setSizePolicy(QSizePolicy::Expanding,QSizePolicy::Expanding);}
    void setImage(const QImage &im){im_=im;update();}
protected:
    void paintEvent(QPaintEvent *) override{QPainter p(this);p.fillRect(rect(),Qt::black);if(im_.isNull())return;const auto size=im_.size().scaled(this->size(),Qt::KeepAspectRatio);const QRect target(QPoint((width()-size.width())/2,(height()-size.height())/2),size);p.drawImage(target,im_);}
private:QImage im_;
};
SmackerPlayer::SmackerPlayer(QWidget *parent):QWidget(parent){
    auto *l=new QVBoxLayout(this);title_=new QLabel(this);title_->setTextFormat(Qt::PlainText);title_->setWordWrap(true);l->addWidget(title_);canvas_=new SmackerCanvas(this);l->addWidget(canvas_,1);
    seek_=new SeekSlider(this);l->addWidget(seek_);time_=new QLabel(this);l->addWidget(time_);
    auto *buttons=new QHBoxLayout;play_=new QPushButton("Play",this);auto *stopButton=new QPushButton("Stop",this),*back=new QPushButton("◀ Frame",this),*next=new QPushButton("Frame ▶",this);buttons->addWidget(play_);buttons->addWidget(stopButton);buttons->addWidget(back);buttons->addWidget(next);l->addLayout(buttons);
    auto *vol=new QHBoxLayout;vol->addWidget(new QLabel("Volume",this));volume_=new QSlider(Qt::Horizontal,this);volume_->setRange(0,100);vol->addWidget(volume_);l->addLayout(vol);
    connect(play_,&QPushButton::clicked,this,[this]{if(playing_)pause();else play();});connect(stopButton,&QPushButton::clicked,this,[this]{stop();});connect(back,&QPushButton::clicked,this,[this]{pause();seek(frame_-1);});connect(next,&QPushButton::clicked,this,[this]{pause();seek(frame_+1);});
    connect(seek_,&QSlider::sliderPressed,this,[this]{resumeAfterSeek_=playing_;pause();seek(seek_->sliderPosition());});
    connect(seek_,&QSlider::sliderMoved,this,[this](int n){if(!playing_)seek(n);});
    connect(seek_,&QSlider::sliderReleased,this,[this]{seek(seek_->sliderPosition());const bool resume=resumeAfterSeek_;resumeAfterSeek_=false;if(resume)play();});
    connect(seek_,&QSlider::actionTriggered,this,[this](int){if(seek_->isSliderDown()||static_cast<SeekSlider*>(seek_)->processingPointerEvent())return;const int n=seek_->sliderPosition();const bool resume=playing_;pause();seek(n);if(resume)play();});
    connect(volume_,&QSlider::valueChanged,this,[this](int n){if(sink_)sink_->setVolume(n/100.0f);QSettings().setValue("preview/volume",n);});
    timer_=new QTimer(this);timer_->setTimerType(Qt::PreciseTimer);timer_->setInterval(8);connect(timer_,&QTimer::timeout,this,[this]{tick();});
}
SmackerPlayer::~SmackerPlayer(){clear();}
bool SmackerPlayer::load(const QString &name,std::shared_ptr<const mmqt::SmackerClip> clip,bool loop,bool autoplay){
    clear();if(!clip||clip->frames.isEmpty()||clip->durationUs()<=0)return false;
    if(!clip->pcm.isEmpty()){const auto dev=QMediaDevices::defaultAudioOutput();if(dev.isNull()||!dev.isFormatSupported(formatFor(*clip)))return false;}
    clip_=std::move(clip);loop_=loop;title_->setText(name+(clip_->bink?" — buffered Bink (PCM)":" — native libsmacker"));{QSignalBlocker b(volume_);volume_->setValue(QSettings().value("preview/volume",75).toInt());}{QSignalBlocker b(seek_);seek_->setRange(0,int(clip_->frames.size())-1);seek_->setValue(0);}draw(0);if(autoplay){play();if(!playing_){clear();return false;}}return true;
}
void SmackerPlayer::closeAudio(){if(sink_){sink_->stop();delete sink_;sink_=nullptr;}delete source_;source_=nullptr;}
void SmackerPlayer::clear(){timer_->stop();playing_=false;resumeAfterSeek_=false;closeAudio();if(full_){auto *old=full_;full_=nullptr;fullCanvas_=nullptr;old->close();delete old;}clip_.reset();canvas_->setImage({});frame_=-1;baseUs_=0;clock_.invalidate();play_->setText("Play");}
void SmackerPlayer::setLoop(bool loop){if(loop_==loop)return;const bool resume=playing_;if(resume)pause();loop_=loop;if(resume)play();}
bool SmackerPlayer::startAudio(){if(clip_->pcm.isEmpty())return true;const auto f=formatFor(*clip_);const auto dev=QMediaDevices::defaultAudioOutput();if(dev.isNull()||!dev.isFormatSupported(f))return false;const qint64 stride=clip_->channels*(clip_->bits/8);const qint64 offset=std::clamp(qRound64(double(baseUs_)*clip_->rate/1e6)*stride,qint64(0),qint64(clip_->pcm.size())-stride);source_=new LoopPcm(clip_->pcm,offset,loop_,this);sink_=new QAudioSink(dev,f,this);sink_->setVolume(volume_->value()/100.0f);sink_->start(source_);if(sink_->error()!=QAudio::NoError){closeAudio();return false;}return true;}
qint64 SmackerPlayer::elapsedUs() const {if(!playing_)return baseUs_;return baseUs_+(sink_?sink_->processedUSecs():clock_.nsecsElapsed()/1000);}
void SmackerPlayer::play(){if(!clip_||playing_)return;if(baseUs_>=clip_->durationUs())baseUs_=0;if(!startAudio()){title_->setText("Native audio output unavailable — use MP4 compatibility preview.");return;}playing_=true;clock_.start();play_->setText("Pause");timer_->start();tick();}
void SmackerPlayer::pause(){if(!playing_)return;const auto duration=clip_->durationUs();const auto now=elapsedUs();baseUs_=loop_?now%duration:std::min(now,duration);playing_=false;timer_->stop();closeAudio();play_->setText("Play");}
void SmackerPlayer::stop(){pause();baseUs_=0;draw(0);}
void SmackerPlayer::seek(int n){if(!clip_)return;n=std::clamp(n,0,int(clip_->frames.size())-1);baseUs_=qRound64(clip_->durationUs()*double(n)/clip_->frames.size());draw(n);}
void SmackerPlayer::tick(){if(!clip_||!playing_)return;const auto duration=clip_->durationUs(),now=elapsedUs();if(sink_&&sink_->state()==QAudio::StoppedState&&sink_->error()!=QAudio::NoError){pause();title_->setText("Native audio output stopped — use MP4 compatibility preview.");return;}
    if(!loop_&&now>=duration){pause();baseUs_=duration;draw(int(clip_->frames.size())-1);return;}
    // The audio device's processed sample clock is the master for sound-bearing clips.
    // Each logical cycle is scheduled continuously; no seek, flush or restart at wraps.
    const auto phase=now%duration;const int n=std::min(int(clip_->frames.size())-1,int(double(phase)*clip_->frames.size()/duration));if(n!=frame_)draw(n);
    if(!loop_&&sink_&&sink_->state()==QAudio::IdleState){pause();baseUs_=duration;draw(int(clip_->frames.size())-1);}
}
void SmackerPlayer::draw(int n){if(!clip_||n<0||n>=clip_->frames.size())return;frame_=n;canvas_->setImage(clip_->frames.at(n));if(fullCanvas_)fullCanvas_->setImage(clip_->frames.at(n));{QSignalBlocker b(seek_);seek_->setValue(n);}time_->setText(QString("Frame %1 / %2   |   %3 / %4 s").arg(n+1).arg(clip_->frames.size()).arg(clip_->durationUs()*double(n)/clip_->frames.size()/1e6,0,'f',2).arg(clip_->durationUs()/1e6,0,'f',2));}
QString SmackerPlayer::info() const {if(!clip_)return {};const auto s=clip_->frames.first().size();QString out=QString("Video: %1 × %2 | %3 FPS | %4 s | %5").arg(s.width()).arg(s.height()).arg(1e6/clip_->frameUs,0,'f',2).arg(clip_->durationUs()/1e6,0,'f',2).arg(clip_->bink?"Bink (buffered)":"Smacker (native)");if(clip_->rate)out+=QString(" | Audio: %1 Hz, %2 bit, %3 ch").arg(clip_->rate).arg(clip_->bits).arg(clip_->channels);return out;}
void SmackerPlayer::toggleFullscreen(){if(!clip_)return;if(full_){auto *old=full_;full_=nullptr;fullCanvas_=nullptr;old->close();delete old;return;}full_=new QDialog(this,Qt::Window);auto *l=new QVBoxLayout(full_);l->setContentsMargins(0,0,0,0);fullCanvas_=new SmackerCanvas(full_);l->addWidget(fullCanvas_);fullCanvas_->setImage(clip_->frames.at(std::max(0,frame_)));auto *escape=new QShortcut(QKeySequence(Qt::Key_Escape),full_);connect(escape,&QShortcut::activated,full_,&QDialog::reject);connect(full_,&QDialog::finished,this,[this]{if(full_){auto *old=full_;full_=nullptr;fullCanvas_=nullptr;old->deleteLater();}});full_->showFullScreen();}
