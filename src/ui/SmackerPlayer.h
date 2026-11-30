#pragma once
#include "core/SmackerClip.h"
#include <QWidget>
#include <QElapsedTimer>
#include <memory>
class QLabel;
class QPushButton;
class QSlider;
class QTimer;
class QAudioSink;
class QDialog;
class QIODevice;
class SmackerCanvas;
class SmackerPlayer final : public QWidget {
public:
    explicit SmackerPlayer(QWidget *parent=nullptr);
    ~SmackerPlayer() override;
    bool load(const QString &name,std::shared_ptr<const mmqt::SmackerClip> clip,bool loop,bool autoplay);
    void clear();
    void setLoop(bool loop);
    void toggleFullscreen();
    QSlider *volumeControl() const {return volume_;}
    bool active() const {return bool(clip_);}
    qint64 durationMs() const {return clip_?clip_->durationUs()/1000:0;}
    QString info() const;
private:
    void play();void pause();void stop();void seek(int frame);void tick();void draw(int frame);
    qint64 elapsedUs() const;
    void closeAudio();bool startAudio();
    std::shared_ptr<const mmqt::SmackerClip> clip_;
    QAudioSink *sink_=nullptr;
    QIODevice *source_=nullptr;
    SmackerCanvas *canvas_=nullptr,*fullCanvas_=nullptr;
    QDialog *full_=nullptr;
    QLabel *title_=nullptr,*time_=nullptr;
    QPushButton *play_=nullptr;
    QSlider *seek_=nullptr,*volume_=nullptr;
    QTimer *timer_=nullptr;
    QElapsedTimer clock_;
    qint64 baseUs_=0;
    int frame_=-1;
    bool playing_=false,loop_=true,resumeAfterSeek_=false;
};
