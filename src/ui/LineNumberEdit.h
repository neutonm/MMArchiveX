#pragma once
#include <QPlainTextEdit>
#include <QPainter>
#include <QTextBlock>
#include <QResizeEvent>
#include <QPaintEvent>
#include <QPalette>
class LineNumberEdit final : public QPlainTextEdit {
    class Gutter final : public QWidget {
        LineNumberEdit *edit_;
    public:
        explicit Gutter(LineNumberEdit *e):QWidget(e),edit_(e){}
        void paintEvent(QPaintEvent *event)override{edit_->paintNumbers(event);}
    };
    Gutter *gutter_=nullptr;
    int gutterWidth()const{return 12+fontMetrics().horizontalAdvance(QLatin1Char('9'))*QString::number(qMax(1,blockCount())).size();}
    void layoutGutter(){const int w=gutterWidth();if(viewportMargins().left()!=w)setViewportMargins(w,0,0,0);auto r=contentsRect();gutter_->setGeometry(r.left(),r.top(),w,r.height());gutter_->update();}
    void paintNumbers(QPaintEvent*event){QPainter p(gutter_);p.fillRect(event->rect(),palette().alternateBase());p.setPen(palette().color(QPalette::Text));auto block=firstVisibleBlock();int number=block.blockNumber();int top=qRound(blockBoundingGeometry(block).translated(contentOffset()).top());while(block.isValid()&&top<=event->rect().bottom()){int h=qRound(blockBoundingRect(block).height());if(block.isVisible()&&top+h>=event->rect().top())p.drawText(0,top,gutter_->width()-6,fontMetrics().height(),Qt::AlignRight|Qt::AlignVCenter,QString::number(number+1));block=block.next();top+=h;++number;}}
protected:
    void resizeEvent(QResizeEvent *event)override{QPlainTextEdit::resizeEvent(event);if(gutter_)layoutGutter();}
    void changeEvent(QEvent *event)override{QPlainTextEdit::changeEvent(event);if(gutter_&&(event->type()==QEvent::FontChange||event->type()==QEvent::PaletteChange))layoutGutter();}
public:
    explicit LineNumberEdit(QWidget *parent=nullptr):QPlainTextEdit(parent){gutter_=new Gutter(this);
        connect(this,&QPlainTextEdit::blockCountChanged,this,[this]{layoutGutter();});connect(this,&QPlainTextEdit::updateRequest,this,[this](const QRect&r,int dy){if(dy)gutter_->scroll(0,dy);else gutter_->update(0,r.y(),gutter_->width(),r.height());});layoutGutter();}
};
