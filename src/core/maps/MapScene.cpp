#include "MapScene.h"
#include "core/LodReader.h"
#include <QFileInfo>
#include <QImageReader>
#include <QSet>
#include "core/MMArchBackend.h"
#include <QColor>
#include <QDir>
#include <QFile>
#include <QTemporaryDir>
#include <QProcess>
#include <QElapsedTimer>
#include <QHash>
#include <QSettings>
#include <QSaveFile>
#include <QTextStream>
#include <QtEndian>
#include <algorithm>
#include <cmath>
namespace mmqt {
namespace {
struct Source { QString path; LodIndex index; QHash<QString,int> entries; };
QVector<Source> sources(const QString &archive,const std::shared_ptr<std::atomic_bool>&cancel){
    QVector<Source> out;QDir dir(QFileInfo(archive).absolutePath());auto files=dir.entryInfoList(QDir::Files,QDir::Name|QDir::IgnoreCase|QDir::Reversed);
    // Custom archives before base, deterministic ordering as with palette lookup.
    std::stable_sort(files.begin(),files.end(),[](const QFileInfo&a,const QFileInfo&b){auto base=[](const QFileInfo&f){const auto n=f.fileName().toLower();return n=="bitmaps.lod"||n=="sprites.lod"||n=="icons.lod";};return base(a)<base(b);});
    for(const auto&f:files){if(cancel&&cancel->load())break;auto ext=f.suffix().toLower();if(ext!="lod"&&ext!="lwd")continue;auto index=readLodIndex(f.absoluteFilePath());if(!index.error.isEmpty())continue;Source s{f.absoluteFilePath(),std::move(index),{}};for(int i=0;i<s.index.entries.size();++i)s.entries.insert(s.index.entries.at(i).name.toCaseFolded(),i);out.push_back(std::move(s));}
    return out;
}
QImage findTexture(const QVector<Source>&ss,const QString &name,QString &source){
    for(const auto&s:ss){if(!s.index.kind.startsWith("bitmaps"))continue;auto i=s.entries.value(name,-1);if(i<0)continue;const auto&e=s.index.entries.at(i);auto info=readPictureInfo(s.index,readLodBytes(s.path,e,0,96),e.size);if(!info.dimensions.isValid()||info.dimensions.width()>2048||info.dimensions.height()>2048)continue;QString err;auto img=info.fullColor?decodeLwd(s.path,s.index,e,err):decodeIndexed(s.path,s.index,e);if(!img.isNull()){source=QFileInfo(s.path).fileName();return img;}}
    return {};
}
QStringList parseTiles(const QByteArray &b){if(b.size()<4)return {};auto n=qFromLittleEndian<quint32>(b.constData());if(n==0||n>65536||qint64(b.size())!=4+qint64(n)*26)return {};QStringList out;out.reserve(n);for(quint32 i=0;i<n;++i){auto x=b.mid(4+i*26,16);auto zero=x.indexOf('\0');if(zero>=0)x.truncate(zero);out<<QString::fromLatin1(x).toCaseFolded();}return out;}
QStringList tiles(const QVector<Source>&ss,const QString &archive,const QString &backend,const std::shared_ptr<std::atomic_bool>&cancel){
    QFile loose(QDir(QFileInfo(archive).absolutePath()).filePath("dtile.bin"));if(loose.open(QIODevice::ReadOnly)&&loose.size()<2*1024*1024){auto list=parseTiles(loose.readAll());if(!list.isEmpty())return list;}
    for(const auto&s:ss){if(cancel&&cancel->load())return {};auto i=s.entries.value("dtile.bin",-1);if(i<0)continue;const auto&e=s.index.entries.at(i);if(e.size>2*1024*1024)continue;auto list=parseTiles(readLodBytes(s.path,e,0,e.size));if(!list.isEmpty())return list;
        if(backend.isEmpty()||s.path.contains('*'))continue;QTemporaryDir dir;if(!dir.isValid())continue;QProcess p;p.start(backend,{"extract",s.path,dir.path(),e.name});if(!p.waitForStarted(2000))continue;QElapsedTimer timer;timer.start();while(p.state()!=QProcess::NotRunning){if((cancel&&cancel->load())||timer.elapsed()>5000){p.kill();p.waitForFinished(1000);break;}p.waitForFinished(25);}if(p.exitStatus()!=QProcess::NormalExit||p.exitCode()!=0)continue;QFile f(dir.filePath(e.name));if(f.open(QIODevice::ReadOnly)&&f.size()<2*1024*1024){list=parseTiles(f.readAll());if(!list.isEmpty())return list;}
    }return {};
}
QVector3D vec(maps::Vec v);
bool extractFiles(const QString &backend,const QString &archive,const QStringList &names,const QString &dir,const std::shared_ptr<std::atomic_bool>&cancel){
    if(backend.isEmpty()||archive.contains('*')||names.isEmpty())return false;for(const auto&n:names)if(!MMArchBackend::safeName(n)||n.contains('[')||n.contains(']'))return false;
    QProcess p;QStringList args{"extract",archive,dir};args<<names;p.start(backend,args);if(!p.waitForStarted(2000))return false;QElapsedTimer clock;clock.start();while(p.state()!=QProcess::NotRunning){if((cancel&&cancel->load())||clock.elapsed()>20000){p.kill();p.waitForFinished(1000);return false;}p.waitForFinished(25);}return p.exitStatus()==QProcess::NormalExit&&p.exitCode()==0;
}
QByteArray looseFile(const QString&path,qint64 max){QFile f(path);if(!f.open(QIODevice::ReadOnly)||f.size()>max)return {};return f.readAll();}
QByteArray resource(const Source&s,const QString&name,const QString&backend,qint64 max,const std::shared_ptr<std::atomic_bool>&cancel){auto i=s.entries.value(name.toCaseFolded(),-1);if(i<0)return {};const auto&e=s.index.entries.at(i);if(e.size>max)return {};QTemporaryDir dir;if(dir.isValid()&&extractFiles(backend,s.path,{e.name},dir.path(),cancel)){auto b=looseFile(dir.filePath(e.name),max);if(!b.isEmpty())return b;}return readLodBytes(s.path,e,0,e.size);}
QByteArray table(const QVector<Source>&ss,const QString&archive,const QString&name,const QString&backend,const std::shared_ptr<std::atomic_bool>&cancel){auto b=looseFile(QDir(QFileInfo(archive).absolutePath()).filePath(name),8*1024*1024);if(!b.isEmpty())return b;for(const auto&s:ss){if(cancel&&cancel->load())break;b=resource(s,name,backend,8*1024*1024,cancel);if(!b.isEmpty())return b;}return {};}
QString field(const QByteArray&b,int off,int len){auto t=b.mid(off,len);auto zero=t.indexOf('\0');if(zero>=0)t.truncate(zero);return QString::fromLatin1(t).toCaseFolded();}
struct Frame{QString name;float scale=1;bool centered=false;int glow=0;};
struct Dec {int frame=-1,height=0,light=0,flags=0,r=255,g=255,b=255;};
void populateSprites(MapScene&s,const maps::Geometry&g,const QVector<Source>&ss,const QString&archive,const QString&backend,const std::shared_ptr<std::atomic_bool>&cancel,qint64 &memory){
    const auto stopped=[&]{return cancel&&cancel->load();};const auto sft=table(ss,archive,"dsft.bin",backend,cancel);auto framesData=sft;if(framesData.isEmpty())framesData=table(ss,archive,"sft.bin",backend,cancel);
    QVector<Frame> frames;QHash<QString,int> groups;auto u16=[](const QByteArray&b,int p){return qFromLittleEndian<quint16>(b.constData()+p);};auto u32=[](const QByteArray&b,int p){return qFromLittleEndian<quint32>(b.constData()+p);};
    if(framesData.size()>=8){auto n=u32(framesData,0),m=u32(framesData,4);if(n<=100000&&m<=100000&&qint64(framesData.size())==8+qint64(n)*60+qint64(m)*2){frames.reserve(n);for(quint32 i=0;i<n;++i){int o=8+i*60;Frame f;f.name=field(framesData,o+12,12);auto scale=qint32(u32(framesData,o+40));f.scale=scale>0?std::clamp(float(scale)/65536.f,.05f,16.f):1.f;f.centered=(u32(framesData,o+44)&32)!=0;f.glow=u16(framesData,o+48);auto name=field(framesData,o,12);if(!name.isEmpty()&&!groups.contains(name))groups.insert(name,int(i));frames.push_back(f);}}}
    auto decData=table(ss,archive,"ddeclist.bin",backend,cancel);if(decData.isEmpty())decData=table(ss,archive,"declist.bin",backend,cancel);QHash<QString,Dec> decs;
    if(decData.size()>=4){auto n=u32(decData,0);if(n<=100000&&qint64(decData.size())==4+qint64(n)*84){for(quint32 i=0;i<n;++i){int o=4+i*84;Dec d;d.height=u16(decData,o+66);d.light=u16(decData,o+70);d.frame=u16(decData,o+72);d.flags=u16(decData,o+74);d.r=uchar(decData[o+80]);d.g=uchar(decData[o+81]);d.b=uchar(decData[o+82]);decs.insert(field(decData,o,32),d);}}}
    // Resolve each distinct sprite name once. Use mmarch's palette fixes and batch extraction.
    struct Want{int source=-1;QString name;Frame frame;QVector<QVector3D> positions;};QVector<Want>wants;QHash<QString,int> lookup;QSet<QString> absent;
    for(const auto&d:g.decorations){if(stopped())return;auto name=QString::fromStdString(d.name).toCaseFolded();auto dec=decs.value(name);auto frame=frames.value(dec.frame>=0?dec.frame:groups.value(name,-1));if(frame.name.isEmpty())frame.name=name;auto v=vec(d.position);if(dec.light>0||frame.glow>0){float radius=std::clamp(float(qMax(dec.light,frame.glow)),32.f,4096.f);if(s.lights.size()<1024)s.lights.push_back({{d.position.x,d.position.y,d.position.z+std::clamp(float(dec.height)*.6f,16.f,256.f)},radius,dec.r||dec.g||dec.b?dec.r:255,dec.r||dec.g||dec.b?dec.g:255,dec.r||dec.g||dec.b?dec.b:255});}
        if(dec.flags&(2|32))continue;int i=lookup.value(name,-1);if(i<0&&!absent.contains(name)&&wants.size()<256){for(int j=0;j<ss.size()&&i<0;++j){auto&src=ss[j];if(!src.index.kind.startsWith("sprites"))continue;for(const auto&candidate:QStringList{frame.name,frame.name+"0",frame.name+"1",name,name+"0",name+"1"}){int index=src.entries.value(candidate,-1);if(index<0)continue;auto&e=src.index.entries[index];if(!MMArchBackend::safeName(e.name)||e.size>8*1024*1024)continue;auto info=readPictureInfo(src.index,readLodBytes(src.path,e,0,32),e.size);if(!info.dimensions.isValid()||info.dimensions.width()>2048||info.dimensions.height()>2048)continue;i=wants.size();lookup.insert(name,i);wants.push_back({j,e.name,frame,{}});break;}}if(i<0)absent.insert(name);}
        if(i>=0)wants[i].positions.push_back(v);else{++s.missingSprites;if(s.markers.size()<8192)s.markers.push_back({d.position,maps::MarkerKind::MissingSprite,24,d.id});}}
    for(int j=0;j<ss.size();++j){if(stopped())return;QStringList names;for(const auto&w:wants)if(w.source==j&&!names.contains(w.name))names<<w.name;if(names.isEmpty())continue;QTemporaryDir dir;if(!dir.isValid())continue;bool ok=extractFiles(backend,ss[j].path,names,dir.path(),cancel);QHash<QString,QString> files;for(auto&f:QDir(dir.path()).entryInfoList(QDir::Files|QDir::NoSymLinks))files.insert(f.fileName().toCaseFolded(),f.absoluteFilePath());QHash<QString,QImage> cache;QList<PaletteResource> palettes;bool palettesLoaded=false;
        for(const auto&w:wants){if(w.source!=j)continue;if(stopped())return;QImage img;if(ok){auto key=w.name.toCaseFolded();if(cache.contains(key))img=cache.value(key);else{auto path=files.value(key+".bmp",files.value(key));QImageReader reader(path);auto dim=reader.size();if(dim.isValid()&&dim.width()<=2048&&dim.height()<=2048&&qint64(dim.width())*dim.height()*4+memory<=64*1024*1024){img=reader.read();if(img.format()==QImage::Format_Indexed8&&img.colorCount()>0){auto colors=img.colorTable();colors[0]=qRgba(0,0,0,0);img.setColorTable(colors);}else if(!img.isNull()&&!img.hasAlphaChannel()){ // conservative fallback: use known source palette index zero
                    auto info=readPictureInfo(ss[j].index,readLodBytes(ss[j].path,ss[j].index.entries[ss[j].entries.value(key)],0,32),ss[j].index.entries[ss[j].entries.value(key)].size);QColor background;if(!palettesLoaded){palettes=paletteResources(ss[j].path);palettesLoaded=true;}for(const auto&p:palettes)if(p.id==info.palette&&p.rgb.size()>=3)background=QColor(uchar(p.rgb[0]),uchar(p.rgb[1]),uchar(p.rgb[2]));if(background.isValid()){img=img.convertToFormat(QImage::Format_ARGB32);for(int y=0;y<img.height();++y){auto*row=reinterpret_cast<QRgb*>(img.scanLine(y));for(int x=0;x<img.width();++x)if((row[x]&0xffffff)==(background.rgb()&0xffffff))row[x]=0;}}else img=QImage();}
                    if(!img.isNull())img=img.convertToFormat(QImage::Format_RGBA8888);}cache.insert(key,img);}}
            if(img.isNull()||memory+img.sizeInBytes()>64*1024*1024){s.missingSprites+=w.positions.size();for(auto v:w.positions)if(s.markers.size()<8192)s.markers.push_back({{v.x(),v.y(),v.z()},maps::MarkerKind::MissingSprite,24,0});continue;}MapSpriteBatch batch;batch.name=w.name;batch.image=img;batch.width=img.width()*w.frame.scale;batch.height=img.height()*w.frame.scale;batch.centered=w.frame.centered;batch.positions=w.positions;s.spriteCount+=batch.positions.size();memory+=img.sizeInBytes()+qint64(batch.positions.size())*sizeof(QVector3D);s.sprites.push_back(std::move(batch));}}
    if(s.missingSprites)s.diagnostics<<QString("%1 decoration sprites unresolved; enable debug markers to locate them.").arg(s.missingSprites);
}
QImage placeholder(bool terrain,int id){QImage img(32,32,QImage::Format_RGBA8888);QColor a=terrain?QColor::fromHsv((id*29+75)%360,70,135):QColor(110,85,115);QColor b=a.darker(145);for(int y=0;y<32;++y)for(int x=0;x<32;++x)img.setPixelColor(x,y,((x/8+y/8)%2)?a:b);return img;}
QVector3D vec(maps::Vec v){return {v.x,v.y,v.z};}
}
qint64 MapScene::memoryBytes()const{qint64 n=0;for(const auto&b:batches)n+=b.texture.sizeInBytes()+qint64(b.vertices.size())*sizeof(maps::Vertex);for(const auto&b:sprites)n+=b.image.sizeInBytes()+qint64(b.positions.size())*sizeof(QVector3D);return n+qint64(lights.size()*sizeof(maps::Light)+markers.size()*sizeof(maps::Marker));}
QString MapScene::summary()const{return QString("%1 | %2 triangles | %3 materials | %4 missing | %5 | %6 sprites | %7 lights | %8 markers").arg(outdoor?"ODM":"BLV").arg(triangles).arg(batches.size()).arg(missing).arg(partyStart?"Party Start":"Map center").arg(spriteCount).arg(qulonglong(lights.size())).arg(qulonglong(markers.size()));}
std::shared_ptr<const MapScene> loadMapScene(const QByteArray&data,bool outdoor,const QString&archive,const QString&mapName,const QString&backend,QString&error,const std::shared_ptr<std::atomic_bool>&cancel){
    auto stopped=[&]{return cancel&&cancel->load();};auto g=maps::decode(std::string_view(data.constData(),size_t(data.size())),outdoor);if(!g.error.empty()){error=QString::fromStdString(g.error);return {};}
    if(stopped())return {};auto s=std::make_shared<MapScene>();s->outdoor=outdoor;s->minimum=vec(g.minimum);s->maximum=vec(g.maximum);s->start=(s->minimum+s->maximum)*0.5f;s->partyStart=g.spawn.has_value();s->vertices=g.vertices;s->facets=g.facets;s->models=g.models;
    if(g.spawn){s->start=vec(g.spawn->position)+QVector3D(0,0,128);s->yaw=float(g.spawn->direction)*360.0f/2048.0f;}
    else if(outdoor)s->start.setZ(s->maximum.z()+512);
    const bool nearby=QSettings().value("map/nearbyTextures",true).toBool();QVector<Source> ss;if(nearby)ss=sources(archive,cancel);auto tileNames=outdoor&&nearby?tiles(ss,archive,backend,cancel):QStringList{};if(outdoor&&tileNames.isEmpty())s->diagnostics<<"dtile.bin not found or unsupported; terrain uses diagnostic materials.";
    QHash<QString,int> batchIds;qint64 memory=0;constexpr qint64 budget=56*1024*1024;
    for(const auto&f:g.faces){if(stopped())return {};int tileId=f.tile>=0?maps::terrainTileId(f.tile,g.tileBase):-1;QString name=f.tile>=0?tileNames.value(tileId):QString::fromStdString(f.texture).toCaseFolded();if(name.isEmpty())name=f.tile>=0?QString("tile_%1").arg(tileId):QString("untextured");auto key=name+(f.tile>=0?"|terrain":"|model");int i=batchIds.value(key,-1);
        if(i<0){MapBatch b;b.name=name;b.texture=findTexture(ss,name,b.source);if(b.texture.isNull()||memory+b.texture.sizeInBytes()*4>budget){b.texture=placeholder(f.tile>=0,tileId);b.source.clear();++s->missing;s->diagnostics<<"Missing or budget-limited: "+name;}else b.texture=b.texture.convertToFormat(QImage::Format_RGBA8888);memory+=b.texture.sizeInBytes();i=s->batches.size();batchIds.insert(key,i);s->batches.push_back(std::move(b));}
        auto&b=s->batches[i];auto ids=f.tile>=0?std::vector<unsigned>{0,1,3,1,2,3}:maps::triangulate(f.corners);for(auto k:ids){auto v=f.corners[k];if(f.tile<0){v.u/=float(b.source.isEmpty()?128:b.texture.width());v.v/=float(b.source.isEmpty()?128:b.texture.height());}b.vertices.push_back(v);}memory+=qint64(ids.size())*sizeof(maps::Vertex);s->triangles+=int(ids.size()/3);if(memory>64*1024*1024){error="Decoded map exceeds 64 MiB limit";return {};}
    }
    s->decorationCount=g.decorationCount;s->lights=g.lights;
    if(!g.entityWarning.empty())s->diagnostics<<QString::fromStdString(g.entityWarning);
    // Read matching delta only from the same archive (or a loose companion next to it).
    const auto deltaName=QFileInfo(mapName).completeBaseName()+(outdoor?".ddm":".dlv");
    QByteArray delta;for(const auto&src:ss)if(src.path==QFileInfo(archive).absoluteFilePath()){delta=resource(src,deltaName,backend,64*1024*1024,cancel);break;}
    if(delta.isEmpty()&&!nearby){auto index=readLodIndex(archive);if(index.error.isEmpty()){Source src{QFileInfo(archive).absoluteFilePath(),std::move(index),{}};for(int i=0;i<src.index.entries.size();++i)src.entries.insert(src.index.entries[i].name.toCaseFolded(),i);delta=resource(src,deltaName,backend,64*1024*1024,cancel);}}
    if(delta.isEmpty())delta=looseFile(QDir(QFileInfo(archive).absolutePath()).filePath(deltaName),64*1024*1024);
    if(!delta.isEmpty()){s->deltaLoaded=maps::decodeDelta(g,std::string_view(delta.constData(),size_t(delta.size())));if(!s->deltaLoaded)s->diagnostics<<"Companion DLV/DDM could not be decoded.";}else s->diagnostics<<"No matching DLV/DDM; placed actors and items unavailable.";
    s->markers=g.markers;if(nearby)populateSprites(*s,g,ss,archive,backend,cancel,memory);if(stopped())return {};return s;
}
bool exportMapObj(const MapScene&s,const QString&path,QString&error){
    QFileInfo info(path);auto stem=info.completeBaseName();QDir dir(info.absolutePath());QString materialFile=stem+".mtl";QString imageDir=stem+"_textures";
    if(QFileInfo::exists(path)||QFileInfo::exists(dir.filePath(materialFile))||QFileInfo::exists(dir.filePath(imageDir))){error="Export destination already exists; choose a new filename.";return false;}
    if(!dir.mkdir(imageDir)){error="Cannot create texture directory.";return false;}QSaveFile obj(path),mtl(dir.filePath(materialFile));if(!obj.open(QIODevice::WriteOnly)||!mtl.open(QIODevice::WriteOnly)){error="Cannot create OBJ/MTL files.";return false;}QTextStream o(&obj),m(&mtl);o<<"mtllib "<<materialFile<<'\n';qint64 vertex=1;int i=0;
    for(const auto&b:s.batches){auto mat=QString("material_%1").arg(i++);auto png=mat+".png";if(!b.texture.save(dir.filePath(imageDir+"/"+png),"PNG")){error="Cannot export texture.";return false;}m<<"newmtl "<<mat<<"\nKd 1 1 1\nmap_Kd "<<imageDir<<"/"<<png<<"\n\n";o<<"usemtl "<<mat<<'\n';for(const auto&v:b.vertices)o<<"v "<<v.x<<' '<<v.y<<' '<<v.z<<"\nvt "<<v.u<<' '<<1-v.v<<'\n';for(int j=0;j+2<b.vertices.size();j+=3){o<<"f";for(int k=0;k<3;++k){o<<' '<<vertex<<'/'<<vertex;++vertex;}o<<'\n';}}
    o.flush();m.flush();if(o.status()!=QTextStream::Ok||m.status()!=QTextStream::Ok||!mtl.commit()||!obj.commit()){error="Could not complete export; partial companion files may remain.";return false;}return true;
}
}
