#pragma once
#include "MapGeometry.h"
#include <QByteArray>
#include <QImage>
#include <QString>
#include <QStringList>
#include <QVector3D>
#include <QVector>
#include <memory>
#include <atomic>
namespace mmqt {
struct MapBatch { QString name, source; QImage texture; QVector<maps::Vertex> vertices; };
struct MapSpriteBatch { QString name; QImage image; QVector<QVector3D> positions; float width=0,height=0; bool centered=false; };
struct MapScene {
    bool outdoor=false, partyStart=false;
    QVector3D minimum, maximum, start;
    float yaw=0;
    int vertices=0, facets=0, models=0, triangles=0, missing=0;
    QStringList diagnostics;
    QVector<MapBatch> batches;
    QVector<MapSpriteBatch> sprites;
    std::vector<maps::Light> lights;
    std::vector<maps::Marker> markers;
    int decorationCount=0, spriteCount=0, missingSprites=0;
    bool deltaLoaded=false;
    qint64 memoryBytes()const;
    QString summary()const;
};
std::shared_ptr<const MapScene> loadMapScene(const QByteArray &data,bool outdoor,const QString &archive,const QString &name,const QString &backend,QString &error,const std::shared_ptr<std::atomic_bool>& cancel={});
bool exportMapObj(const MapScene &scene,const QString &path,QString &error);
}
