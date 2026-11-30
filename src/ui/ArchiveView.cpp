#include "ArchiveView.h"
#include <QDragEnterEvent>
#include <QMimeData>
#include <QUrl>
#include <QHeaderView>
#include <QFileInfo>
#include <QStyledItemDelegate>
#include <QPainter>
#include <QApplication>
#include <QStyle>

namespace {
class ThumbnailDelegate final : public QStyledItemDelegate {
public:
    explicit ThumbnailDelegate(QListView *view):QStyledItemDelegate(view),view_(view) {}
    QSize sizeHint(const QStyleOptionViewItem &,const QModelIndex &) const override { return view_->gridSize(); }
    void paint(QPainter *p,const QStyleOptionViewItem &option,const QModelIndex &index) const override {
        QStyleOptionViewItem opt(option); initStyleOption(&opt,index);
        p->save(); p->setClipRect(opt.rect);
        auto *style=opt.widget?opt.widget->style():QApplication::style();
        style->drawPrimitive(QStyle::PE_PanelItemViewItem,&opt,p,opt.widget);
        const QRect cell=opt.rect.adjusted(4,4,-4,-4);
        const int textHeight=opt.fontMetrics.height()+4;
        const QRect label(cell.left(),cell.bottom()-textHeight+1,cell.width(),textHeight);
        const QRect area(cell.left(),cell.top(),cell.width(),qMax(0,label.top()-cell.top()-3));
        const QSize imageSize=view_->iconSize().boundedTo(area.size());
        if(imageSize.isValid()) {
            const QRect imageRect(QPoint(area.center().x()-imageSize.width()/2,area.center().y()-imageSize.height()/2),imageSize);
            const auto icon=opt.icon.isNull()?QIcon::fromTheme("image-x-generic"):opt.icon;
            icon.paint(p,imageRect,Qt::AlignCenter,QIcon::Normal);
        }
        p->setFont(opt.font); p->setPen(opt.palette.color(opt.state.testFlag(QStyle::State_Selected)?QPalette::HighlightedText:QPalette::Text));
        p->drawText(label,Qt::AlignCenter,opt.fontMetrics.elidedText(opt.text,Qt::ElideMiddle,label.width()));
        p->restore();
    }
private:
    QListView *view_;
};
}
ArchiveView::ArchiveView(QWidget *parent) : QTableView(parent) {
    setAcceptDrops(true); viewport()->setAcceptDrops(true);
    setDragDropMode(QAbstractItemView::DragDrop); setDragEnabled(true);
    setDropIndicatorShown(false); setDefaultDropAction(Qt::CopyAction);
    setSelectionBehavior(QAbstractItemView::SelectRows);
    setSelectionMode(QAbstractItemView::ExtendedSelection);
    setEditTriggers(QAbstractItemView::NoEditTriggers);
    setAlternatingRowColors(true); setSortingEnabled(true);
    verticalHeader()->hide();
}
static QStringList localFiles(const QMimeData *data) {
    QStringList files;
    for (const auto &url : data->urls()) {
        if (!url.isLocalFile() || !QFileInfo(url.toLocalFile()).isFile()) return {};
        files << url.toLocalFile();
    }
    return files;
}
void ArchiveView::dragEnterEvent(QDragEnterEvent *event) {
    if (qobject_cast<ArchiveGrid*>(event->source()) || event->source() == this || event->source() == viewport() || localFiles(event->mimeData()).isEmpty()) { event->ignore(); return; }
    event->setDropAction(Qt::CopyAction); event->accept();
}
void ArchiveView::dragMoveEvent(QDragMoveEvent *event) {
    if (qobject_cast<ArchiveGrid*>(event->source()) || event->source() == this || event->source() == viewport() || localFiles(event->mimeData()).isEmpty()) { event->ignore(); return; }
    event->setDropAction(Qt::CopyAction); event->accept();
}
void ArchiveView::dropEvent(QDropEvent *event) {
    if (qobject_cast<ArchiveGrid*>(event->source()) || event->source() == this || event->source() == viewport()) { event->ignore(); return; }
    const auto files = localFiles(event->mimeData());
    if (files.isEmpty()) { event->ignore(); return; }
    event->setDropAction(Qt::CopyAction); event->accept();
    emit filesDropped(files);
}

void ArchiveView::startDrag(Qt::DropActions) { emit dragRequested(); }

ArchiveGrid::ArchiveGrid(QWidget *parent):QListView(parent) {
    setViewMode(QListView::IconMode); setMovement(QListView::Static); setResizeMode(QListView::Adjust);
    setWrapping(true); setUniformItemSizes(false); setGridSize(QSize(112,122)); setIconSize(QSize(88,88));
    setItemDelegate(new ThumbnailDelegate(this)); setWordWrap(false); setSpacing(0);
    setSelectionMode(QAbstractItemView::ExtendedSelection); setEditTriggers(QAbstractItemView::NoEditTriggers);
    setAcceptDrops(true); viewport()->setAcceptDrops(true); setDragEnabled(true); setDragDropMode(QAbstractItemView::DragDrop);
    setDropIndicatorShown(false); setDefaultDropAction(Qt::CopyAction);
}
void ArchiveGrid::startDrag(Qt::DropActions) { emit dragRequested(); }
void ArchiveGrid::dragEnterEvent(QDragEnterEvent *event) {
    if(qobject_cast<ArchiveGrid*>(event->source()) || qobject_cast<ArchiveView*>(event->source()) || localFiles(event->mimeData()).isEmpty()) {event->ignore(); return;}
    event->setDropAction(Qt::CopyAction); event->accept();
}
void ArchiveGrid::dragMoveEvent(QDragMoveEvent *event) {
    if(qobject_cast<ArchiveGrid*>(event->source()) || qobject_cast<ArchiveView*>(event->source()) || localFiles(event->mimeData()).isEmpty()) {event->ignore(); return;}
    event->setDropAction(Qt::CopyAction); event->accept();
}
void ArchiveGrid::dropEvent(QDropEvent *event) {
    if(qobject_cast<ArchiveGrid*>(event->source()) || qobject_cast<ArchiveView*>(event->source())) {event->ignore(); return;}
    const auto files=localFiles(event->mimeData()); if(files.isEmpty()) {event->ignore(); return;}
    event->setDropAction(Qt::CopyAction); event->accept(); emit filesDropped(files);
}
