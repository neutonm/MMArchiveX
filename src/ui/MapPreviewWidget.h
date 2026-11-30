#pragma once
#include "core/maps/MapScene.h"
#include <QWidget>
#include <QPointer>
#include <QList>
#include <memory>
class QLabel;
class QPushButton;
class QDialog;
class MapViewport;
class MapPreviewWidget final: public QWidget {
    std::shared_ptr<const mmqt::MapScene> scene_;
    MapViewport *view_;
    QLabel *status_;
    QList<QPushButton*> toggles_;
    QPushButton *fullscreenButton_ = nullptr;
    QPointer<QDialog> fullscreenDialog_;
    QDialog *fullscreenHost_ = nullptr; // Non-owning, set only for the fullscreen instance.
    void copyViewFrom(const MapPreviewWidget &other);
public:
    explicit MapPreviewWidget(QWidget *parent=nullptr);
    void setScene(std::shared_ptr<const mmqt::MapScene> scene);
    void toggleFullscreen();
};
