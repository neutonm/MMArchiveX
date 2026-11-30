#pragma once
#include <QSlider>
#include <QProxyStyle>
#include <QStyleOptionSlider>
#include <QMouseEvent>

// Absolute seeking without replacing Qt's drag, keyboard or RTL handling.
class SeekSlider final : public QSlider {
    class AbsoluteStyle final : public QProxyStyle {
    public:
        int styleHint(StyleHint hint, const QStyleOption *option=nullptr,
                      const QWidget *widget=nullptr, QStyleHintReturn *data=nullptr) const override {
            if(hint==QStyle::SH_Slider_AbsoluteSetButtons) return int(Qt::LeftButton|Qt::MiddleButton);
            if(hint==QStyle::SH_Slider_PageSetButtons) return Qt::NoButton;
            return QProxyStyle::styleHint(hint,option,widget,data);
        }
    };
    bool pointerEvent_=false;
protected:
    void mousePressEvent(QMouseEvent *event) override {pointerEvent_=true;QSlider::mousePressEvent(event);pointerEvent_=false;}
    void mouseReleaseEvent(QMouseEvent *event) override {pointerEvent_=true;QSlider::mouseReleaseEvent(event);pointerEvent_=false;}
public:
    bool processingPointerEvent() const {return pointerEvent_;}
    explicit SeekSlider(QWidget *parent):QSlider(Qt::Horizontal,parent) {
        auto *absolute=new AbsoluteStyle; absolute->setParent(this); setStyle(absolute);
    }
};
