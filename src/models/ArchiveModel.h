#pragma once
#include <QAbstractTableModel>
#include <QStringList>
#include <QHash>
#include <QIcon>
#include "core/ArchiveBackend.h"
class ArchiveModel final : public QAbstractTableModel {
    Q_OBJECT
public:
    using QAbstractTableModel::QAbstractTableModel;
    int rowCount(const QModelIndex &parent = {}) const override;
    int columnCount(const QModelIndex &parent = {}) const override;
    QVariant data(const QModelIndex &index, int role = Qt::DisplayRole) const override;
    QVariant headerData(int section, Qt::Orientation orientation, int role) const override;
    Qt::ItemFlags flags(const QModelIndex &index) const override;
    void setEntries(QStringList entries, QHash<QString,QString> extensions = {}, QHash<QString,mmqt::ResourceStats> stats = {});
    bool hasThumbnail(const QString &name) const;
    void setThumbnail(const QString &name, const QIcon &icon);
    void clearThumbnails();
    void setReadableSizes(bool enabled);
    void setMiBSizes(bool enabled);
private:
    bool readableSizes_=false, mibSizes_=true;
    QHash<QString,QIcon> thumbs_;
    QStringList thumbOrder_;
    QStringList entries_;
    QHash<QString,int> rowsByName_;
    QHash<QString,QString> extensions_;
    QHash<QString,mmqt::ResourceStats> stats_;
};
