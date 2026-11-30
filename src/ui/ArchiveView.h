#pragma once
#include <QTableView>
#include <QListView>
class QDragEnterEvent;
class QDragMoveEvent;
class QDropEvent;
class ArchiveView final : public QTableView {
    Q_OBJECT
public:
    explicit ArchiveView(QWidget *parent = nullptr);
signals:
    void dragRequested();
    void filesDropped(const QStringList &files);
protected:
    void startDrag(Qt::DropActions supportedActions) override;
    void dragEnterEvent(QDragEnterEvent *event) override;
    void dragMoveEvent(QDragMoveEvent *event) override;
    void dropEvent(QDropEvent *event) override;
};

class ArchiveGrid final : public QListView {
    Q_OBJECT
public:
    explicit ArchiveGrid(QWidget *parent = nullptr);
signals:
    void dragRequested();
    void filesDropped(const QStringList &files);
protected:
    void startDrag(Qt::DropActions) override;
    void dragEnterEvent(QDragEnterEvent *event) override;
    void dragMoveEvent(QDragMoveEvent *event) override;
    void dropEvent(QDropEvent *event) override;
};
