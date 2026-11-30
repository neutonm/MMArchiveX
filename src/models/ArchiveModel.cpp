#include "ArchiveModel.h"
#include <QFileInfo>
#include <utility>
#include "core/Animation.h"
int ArchiveModel::rowCount(const QModelIndex &parent) const { return parent.isValid() ? 0 : entries_.size(); }
int ArchiveModel::columnCount(const QModelIndex &parent) const { return parent.isValid() ? 0 : 5; }
QVariant ArchiveModel::data(const QModelIndex &index, int role) const {
    if (!index.isValid() || index.row() >= entries_.size()) return {};
    const auto &name = entries_.at(index.row());
    if (role == Qt::UserRole) return name;
    if(role==Qt::DecorationRole) return index.column()==0?QVariant::fromValue(thumbs_.value(name)):QVariant();
    if(index.column()==0) {
        if(role==Qt::DisplayRole||role==Qt::UserRole+1||role==Qt::ToolTipRole)return name;
        return {};
    }
    if(role==Qt::TextAlignmentRole)return index.column()>=2?QVariant(int(Qt::AlignRight|Qt::AlignVCenter)):QVariant();
    if(role!=Qt::DisplayRole&&role!=Qt::UserRole+1&&role!=Qt::ToolTipRole)return {};
    const auto folded=name.toCaseFolded();
    const auto ext=QFileInfo(name).suffix().toUpper();
    const auto type=ext.isEmpty()?extensions_.value(folded,QStringLiteral("—")):ext;
    const auto stats=stats_.value(folded);
    const double ratio=stats.expanded>0 && stats.stored>=0?100.0*stats.stored/stats.expanded:-1.0;
    if(role==Qt::UserRole+1) {
        switch(index.column()) {case 0:return name;case 1:return type;case 2:return stats.stored;case 3:return stats.expanded;case 4:return ratio;default:return {};}
    }
    if(role==Qt::TextAlignmentRole && index.column()>=2) return int(Qt::AlignRight|Qt::AlignVCenter);
    if (role == Qt::ToolTipRole) {
        const auto inferred=extensions_.value(folded);
        if(index.column()==1 && !inferred.isEmpty()) return QString("%1 — inferred resource type; stored name: %2").arg(inferred,name);
        if(index.column()==2) return QString("Stored resource bytes in archive (including resource headers when present): %1").arg(stats.stored<0?QStringLiteral("unknown"):QString::number(stats.stored));
        if(index.column()==3) return QString("Expanded container bytes where known (not exported BMP/WAV size): %1").arg(stats.expanded<0?QStringLiteral("unknown"):QString::number(stats.expanded));
        if(index.column()==4) return QString("Stored / expanded × 100; 100% means no container compression. — means unknown.");
        return name;
    }
    if (role != Qt::DisplayRole) return {};
    if (index.column() == 0) return name;
    if(index.column()==1) return type;
    if(index.column()==4) return ratio<0?QStringLiteral("—"):QString::number(ratio,'f',1)+"%";
    const auto size=index.column()==2?stats.stored:stats.expanded;
    return size<0?QStringLiteral("—"):mibSizes_?(size<1048576?QString::number(double(size)/1024.0,'f',2)+" KiB":QString::number(double(size)/1048576.0,'f',2)+" MiB"):readableSizes_?mmqt::readableSize(size):QString::number(size);
}
QVariant ArchiveModel::headerData(int section, Qt::Orientation orientation, int role) const {
    if (orientation != Qt::Horizontal || role != Qt::DisplayRole) return {};
    return QStringList{"Filename","Extension",(readableSizes_||mibSizes_)?QStringLiteral("Stored"):QStringLiteral("Stored (B)"),(readableSizes_||mibSizes_)?QStringLiteral("Expanded"):QStringLiteral("Expanded (B)"),"Packed %"}.value(section);
}
void ArchiveModel::setEntries(QStringList entries, QHash<QString,QString> extensions, QHash<QString,mmqt::ResourceStats> stats) {
    beginResetModel(); thumbs_.clear(); thumbOrder_.clear(); entries_ = std::move(entries); rowsByName_.clear();for(int i=0;i<entries_.size();++i)rowsByName_.insert(entries_.at(i),i); extensions_ = std::move(extensions); stats_=std::move(stats); endResetModel();
}

Qt::ItemFlags ArchiveModel::flags(const QModelIndex &index) const {
    auto f = QAbstractTableModel::flags(index);
    if (index.isValid()) f |= Qt::ItemIsDragEnabled;
    return f;
}

bool ArchiveModel::hasThumbnail(const QString &name) const {return thumbs_.contains(name);}
void ArchiveModel::setThumbnail(const QString &name,const QIcon &icon) {
    const int row=rowsByName_.value(name,-1); if(row<0) return;
    if(!thumbs_.contains(name)) thumbOrder_<<name;
    thumbs_.insert(name,icon);
    while(thumbOrder_.size()>512) {const auto old=thumbOrder_.takeFirst(); thumbs_.remove(old); const int r=rowsByName_.value(old,-1); if(r>=0) emit dataChanged(index(r,0),index(r,0),{Qt::DecorationRole});}
    emit dataChanged(index(row,0),index(row,0),{Qt::DecorationRole});
}
void ArchiveModel::clearThumbnails() {
    thumbs_.clear(); thumbOrder_.clear(); if(rowCount()) emit dataChanged(index(0,0),index(rowCount()-1,0),{Qt::DecorationRole});
}

void ArchiveModel::setReadableSizes(bool enabled) {
    if(readableSizes_==enabled) return; readableSizes_=enabled;
    emit headerDataChanged(Qt::Horizontal,2,3);
    if(rowCount()) emit dataChanged(index(0,2),index(rowCount()-1,3),{Qt::DisplayRole});
}

void ArchiveModel::setMiBSizes(bool enabled){if(mibSizes_==enabled)return;mibSizes_=enabled;emit headerDataChanged(Qt::Horizontal,2,3);if(rowCount())emit dataChanged(index(0,2),index(rowCount()-1,3),{Qt::DisplayRole});}
