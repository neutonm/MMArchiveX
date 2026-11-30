#pragma once
#include <QLabel>
#include <QWidget>
#include <QImage>
#include <QPainter>
#include <QShortcut>
#include <QMouseEvent>
#include <QSortFilterProxyModel>
#include <QSet>
#include <QVector>
#include <algorithm>
#include <functional>
#include <utility>
#include "core/SndReader.h"

class ResourceProxy final : public QSortFilterProxyModel {
public:
    using QSortFilterProxyModel::QSortFilterProxyModel;
    void setMissingNames(QSet<QString> names,bool enabled) {missing_=std::move(names); missingOnly_=enabled; invalidateFilter();}
protected:
    bool filterAcceptsRow(int row,const QModelIndex &parent) const override {
        if(missingOnly_) return missing_.contains(sourceModel()->index(row,0,parent).data(Qt::UserRole).toString());
        return QSortFilterProxyModel::filterAcceptsRow(row,parent);
    }
private:
    QSet<QString> missing_; bool missingOnly_=false;
};
class FitImageLabel final : public QLabel {
public:
    using QLabel::QLabel;
    void resetFit() { source_=QImage(); update(); }
    void setPreviewImage(const QImage &image,const QSize &target,bool fit) {
        QLabel::clear(); source_=image; target_=target; fit_=fit;
        setMinimumSize(fit?QSize(0,0):target); update();
    }
protected:
    void paintEvent(QPaintEvent *event) override {
        if(source_.isNull()){QLabel::paintEvent(event);return;}
        // Never change the label's size hint or pixmap during resize/paint.
        // In particular, no feedback from the scroll area's scrollbar layout.
        QPainter painter(this); const auto area=contentsRect();
        const auto size=fit_?mmqt::fitImageSize(source_.size(),area.size()):target_;
        if(size.isEmpty())return;
        const QRect destination(QPoint(area.x()+(area.width()-size.width())/2,area.y()+(area.height()-size.height())/2),size);
        painter.setRenderHint(QPainter::SmoothPixmapTransform,false);painter.drawImage(destination,source_);
    }
private:
    QImage source_; QSize target_; bool fit_=false;
};
// A separate top-level window avoids the Wayland modal-dialog transition and
// renders the selected preview directly against a stable black background.
class FullscreenImage final : public QWidget {
public:
    FullscreenImage(const QImage &image,QWidget *parent):QWidget(parent,Qt::Window),image_(image){
        setAttribute(Qt::WA_DeleteOnClose);setFocusPolicy(Qt::StrongFocus);
        auto *escape=new QShortcut(QKeySequence(Qt::Key_Escape),this);connect(escape,&QShortcut::activated,this,&QWidget::close);
    }
protected:
    void paintEvent(QPaintEvent *) override {
        QPainter p(this);p.fillRect(rect(),Qt::black);const auto size=mmqt::fitImageSize(image_.size(),rect().size());
        if(!size.isEmpty())p.drawImage(QRect(QPoint((width()-size.width())/2,(height()-size.height())/2),size),image_);
    }
    void mouseDoubleClickEvent(QMouseEvent *) override {close();}
private:
    QImage image_;
};
// Cached peaks are computed in the preview worker, never in paintEvent.
class WaveformWidget final : public QWidget {
public:
    using QWidget::QWidget;
    void setPeaks(const QVector<float> &peaks) { peaks_=peaks; progress_=0; update(); }
    std::function<void(double)> seek;
    void setProgress(double fraction) { progress_=std::clamp(fraction,0.0,1.0); update(); }
protected:
    void mousePressEvent(QMouseEvent *e) override {if(e->button()==Qt::LeftButton&&seek)seek(std::clamp(e->position().x()/qMax(1,width()),0.0,1.0));}
    void paintEvent(QPaintEvent *) override {
        QPainter p(this); p.fillRect(rect(),palette().base());
        const int middle=height()/2; p.setPen(palette().mid().color()); p.drawLine(0,middle,width(),middle);
        if(peaks_.isEmpty()) { p.setPen(palette().text().color()); p.drawText(rect(),Qt::AlignCenter,"Waveform unavailable"); return; }
        for(int x=0;x<width();++x) {
            const auto i=qsizetype(x)*peaks_.size()/qMax(1,width());
            const int h=qRound(peaks_.at(i)*qMax(0,middle-3));
            p.setPen(x<progress_*width()?palette().highlight().color():palette().text().color());
            p.drawLine(x,middle-h,x,middle+h);
        }
    }
private:
    QVector<float> peaks_;
    double progress_=0;
};
