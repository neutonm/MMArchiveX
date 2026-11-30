#include "MapPreviewWidget.h"
#include <QOpenGLWidget>
#include <QOpenGLFunctions>
#include <QOpenGLContext>
#include <QOpenGLShaderProgram>
#include <QOpenGLBuffer>
#include <QOpenGLVertexArrayObject>
#include <QOpenGLTexture>
#include <QSurfaceFormat>
#include <QMatrix4x4>
#include <QTimer>
#include <QElapsedTimer>
#include <QKeyEvent>
#include <QMouseEvent>
#include <QWheelEvent>
#include <QFocusEvent>
#include <QHideEvent>
#include <QShowEvent>
#include <QDebug>
#include <QPainter>
#include <QSet>
#include <QLabel>
#include <QPushButton>
#include <QHBoxLayout>
#include <QVBoxLayout>
#include <QDialog>
#include <QFileDialog>
#include <QMessageBox>
#include <QSettings>
#include <QApplication>
#include <QWindow>
#include <QShortcut>
#include <QPointer>
#include <QSignalBlocker>
#include <QDir>
#include <QCursor>
#include <QGuiApplication>
#include <QVector2D>
#include <QVector4D>
#include "RelativeMouse.h"
#include <algorithm>
#include <cmath>
#include <vector>
#include <cstddef>
class MapViewport final : public QOpenGLWidget,protected QOpenGLFunctions {
    std::shared_ptr<const mmqt::MapScene> scene_;
    struct Draw {int first,count,lineFirst,lineCount;std::unique_ptr<QOpenGLTexture> texture;};
    std::vector<Draw> draws_;
    struct SpriteDraw {int first=0,count=0;QVector2D size;bool centered=false;std::unique_ptr<QOpenGLTexture> texture;};
    struct MarkerDraw {int first=0,count=0;QVector4D color;};
    std::vector<SpriteDraw> spriteDraws_;std::vector<MarkerDraw> markerDraws_;
    RelativeMouse relative_;bool relativeActive_=false,warp_=false;
    bool sprites_=true,lights_=true,entities_=false,cullBackfaces_=false;
    QVector3D right()const{return QVector3D::crossProduct(forward(),{0,0,1}).normalized();}
    void rotate(float dx,float dy){yaw_=std::remainder(yaw_-dx*.18f,360.f);pitch_=std::clamp(pitch_-dy*.18f,-89.f,89.f);update();}
    void recenter(){auto center=rect().center();last_=center;QCursor::setPos(mapToGlobal(center));}
    QOpenGLBuffer buffer_{QOpenGLBuffer::VertexBuffer};
    QOpenGLVertexArrayObject vao_;
    std::unique_ptr<QOpenGLShaderProgram> program_,sky_;
    QTimer motion_;QElapsedTimer elapsed_;QSet<int> keys_;
    bool navigating_=false,dirty_=true,wire_=false,textured_=true,valid_=false;
    QPointF last_;QVector3D position_;float yaw_=0,pitch_=0,speed_=512;QString error_,glInfo_;
    QPointer<QLabel> status_;
    void reportStatus(){
        if(!status_)return;
        if(!scene_||!isVisible()){status_->clear();status_->hide();return;}
        if(!error_.isEmpty())status_->setText(error_);
        else if(!isValid())status_->setText("OpenGL context unavailable. Try MMQT_GL_API=gles or QT_QPA_PLATFORM=xcb when launching MMArchiveX.");
        else {status_->clear();status_->hide();setToolTip(glInfo_);return;}
        status_->show();
    }
    void bindMeshAttributes(){
        buffer_.bind();program_->enableAttributeArray(0);program_->setAttributeBuffer(0,GL_FLOAT,offsetof(mmqt::maps::Vertex,x),3,sizeof(mmqt::maps::Vertex));
        program_->enableAttributeArray(1);program_->setAttributeBuffer(1,GL_FLOAT,offsetof(mmqt::maps::Vertex,u),2,sizeof(mmqt::maps::Vertex));
    }
    QVector3D forward() const {const float y=yaw_*0.01745329252f,p=pitch_*0.01745329252f;return {std::cos(y)*std::cos(p),std::sin(y)*std::cos(p),std::sin(p)};}
    void releaseNavigation(){if(!navigating_)return;navigating_=false;relative_.stop();relativeActive_=false;warp_=false;motion_.stop();keys_.clear();if(mouseGrabber()==this)releaseMouse();unsetCursor();}
    void tick(){if(!navigating_||!isVisible()){releaseNavigation();return;}relative_.poll();float dt=std::clamp(float(elapsed_.restart())/1000.f,0.f,0.1f);auto f=forward(),right=QVector3D::crossProduct(f,{0,0,1}).normalized();QVector3D move;auto held=[&](int k){return keys_.contains(k);};if(held(Qt::Key_Left))rotate(-dt*600,0);if(held(Qt::Key_Right))rotate(dt*600,0);if(held(Qt::Key_Up))rotate(0,-dt*600);if(held(Qt::Key_Down))rotate(0,dt*600);if(held(Qt::Key_W))move+=f;if(held(Qt::Key_S))move-=f;if(held(Qt::Key_D))move+=right;if(held(Qt::Key_A))move-=right;if(held(Qt::Key_E))move.setZ(move.z()+1);if(held(Qt::Key_Q))move.setZ(move.z()-1);if(!move.isNull()){position_+=move.normalized()*speed_*dt*(held(Qt::Key_Shift)?4.f:1.f);update();}}
    void clearGpu(){draws_.clear();spriteDraws_.clear();markerDraws_.clear();if(buffer_.isCreated())buffer_.destroy();if(vao_.isCreated())vao_.destroy();}
    void cleanup(){if(!context()||!context()->isValid())return;makeCurrent();clearGpu();program_.reset();sky_.reset();doneCurrent();valid_=false;dirty_=true;}
    void upload(){clearGpu();dirty_=false;if(!scene_||!valid_)return;std::vector<mmqt::maps::Vertex> vertices;size_t count=0;for(const auto&b:scene_->batches)count+=size_t(b.vertices.size());vertices.reserve(count*3);for(const auto&b:scene_->batches){Draw d;d.first=int(vertices.size());d.count=int(b.vertices.size());vertices.insert(vertices.end(),b.vertices.begin(),b.vertices.end());d.lineFirst=int(vertices.size());for(int j=0;j+2<b.vertices.size();j+=3){for(int k=0;k<3;++k){vertices.push_back(b.vertices[j+k]);vertices.push_back(b.vertices[j+(k+1)%3]);}}d.lineCount=int(vertices.size())-d.lineFirst;d.texture=std::make_unique<QOpenGLTexture>(b.texture);d.texture->setWrapMode(QOpenGLTexture::Repeat);d.texture->setMinificationFilter(QOpenGLTexture::NearestMipMapLinear);d.texture->setMagnificationFilter(QOpenGLTexture::Nearest);draws_.push_back(std::move(d));}
        for(const auto&b:scene_->sprites){if(b.image.isNull())continue;SpriteDraw d;d.first=int(vertices.size());d.size={b.width,b.height};d.centered=b.centered;for(const auto&p:b.positions)for(const auto&uv:std::array<QVector2D,6>{QVector2D(0,0),QVector2D(0,1),QVector2D(1,1),QVector2D(0,0),QVector2D(1,1),QVector2D(1,0)})vertices.push_back({p.x(),p.y(),p.z(),uv.x(),uv.y()});d.count=int(vertices.size())-d.first;d.texture=std::make_unique<QOpenGLTexture>(b.image);d.texture->setWrapMode(QOpenGLTexture::ClampToEdge);d.texture->setMinificationFilter(QOpenGLTexture::Nearest);d.texture->setMagnificationFilter(QOpenGLTexture::Nearest);spriteDraws_.push_back(std::move(d));}
        const std::array<QVector4D,5> colors={QVector4D(1,.2,.2,1),QVector4D(1,.8,.1,1),QVector4D(1,.5,.1,1),QVector4D(.2,1,.35,1),QVector4D(.8,.3,1,1)};
        size_t drawn=0;for(int kind=0;kind<5;++kind){MarkerDraw d;d.first=int(vertices.size());d.color=colors[kind];for(const auto&m:scene_->markers){if(int(m.kind)!=kind||drawn>=4096)continue;++drawn;float r=std::clamp(m.radius,8.f,512.f);auto p=m.position;for(int plane=0;plane<3;++plane)for(int k=0;k<12;++k)for(int endpoint=0;endpoint<2;++endpoint){float a=float(k+endpoint)*6.28318530718f/12.f,x=r*std::cos(a),y=r*std::sin(a);vertices.push_back({p.x+(plane==2?0:x),p.y+(plane==0?y:plane==2?x:0),p.z+(plane==0?0:y),0,0});}}d.count=int(vertices.size())-d.first;if(d.count)markerDraws_.push_back(d);}
        vao_.create();if(vao_.isCreated())vao_.bind();
        if(!buffer_.create()||!buffer_.bind()){error_="Cannot allocate OpenGL mesh buffer.";valid_=false;QTimer::singleShot(0,this,[this]{reportStatus();});if(vao_.isCreated())vao_.release();return;}
        buffer_.setUsagePattern(QOpenGLBuffer::StaticDraw);buffer_.allocate(vertices.data(),int(vertices.size()*sizeof(mmqt::maps::Vertex)));buffer_.release();if(vao_.isCreated())vao_.release();}
protected:
    void initializeGL()override{
        initializeOpenGLFunctions();
        connect(context(),&QOpenGLContext::aboutToBeDestroyed,this,[this]{cleanup();},Qt::DirectConnection);
        error_.clear();const bool es=context()->isOpenGLES();const auto fmt=context()->format();
        const int major=fmt.majorVersion(),minor=fmt.minorVersion();const bool modern=major>=3;
        const auto renderer=reinterpret_cast<const char*>(glGetString(GL_RENDERER));
        const auto versionString=reinterpret_cast<const char*>(glGetString(GL_VERSION));
        glInfo_=QString("%1 %2.%3 | %4").arg(es?"OpenGL ES":"OpenGL").arg(major).arg(minor).arg(QString::fromLatin1(renderer?renderer:"Unknown renderer"));
        qInfo().noquote()<<"Map viewport:"<<glInfo_<<"driver:"<<(versionString?versionString:"unknown");
        QByteArray version;
        if(es)version=modern?"#version 300 es\nprecision highp float;\n":"#version 100\nprecision mediump float;\n";
        else if(major>3||(major==3&&minor>=2))version="#version 150\n";
        else if(major==3)version=minor>=1?"#version 140\n":"#version 130\n";
        else version="#version 110\n";
        program_=std::make_unique<QOpenGLShaderProgram>();sky_.reset();
        const QByteArray vertexVersion=(es&&!modern)?QByteArray("#version 100\nprecision highp float;\n"):version;
        const QByteArray varying=es&&!modern?"varying mediump vec2 tex;":"varying vec2 tex;";
        const QByteArray vertex=modern
            ? version+"in vec3 p;in vec2 uv;uniform mat4 mvp;uniform bool billboard;uniform vec3 cameraRight;uniform vec2 billboardSize;uniform bool billboardCentered;out vec2 tex;out vec3 pos;void main(){tex=uv;pos=p;if(billboard)pos+=cameraRight*((uv.x-.5)*billboardSize.x)+vec3(0.,0.,(1.-uv.y-(billboardCentered?.5:0.))*billboardSize.y);gl_Position=mvp*vec4(pos,1.0);}"
            : vertexVersion+"attribute vec3 p;attribute vec2 uv;uniform mat4 mvp;uniform bool billboard;uniform vec3 cameraRight;uniform vec2 billboardSize;uniform bool billboardCentered;"+varying+"void main(){tex=uv;vec3 pos=p;if(billboard)pos+=cameraRight*((uv.x-.5)*billboardSize.x)+vec3(0.,0.,(1.-uv.y-(billboardCentered?.5:0.))*billboardSize.y);gl_Position=mvp*vec4(pos,1.0);}";
        const QByteArray fragment=modern
            ? version+"in vec2 tex;in vec3 pos;uniform sampler2D image;uniform bool textured;uniform bool wire;uniform bool billboard;uniform vec4 debugColor;uniform int lightCount;uniform vec4 lightPosRadius[8];uniform vec3 lightColors[8];out vec4 color;void main(){if(wire){color=debugColor;return;}vec4 sampleColor=textured?texture(image,tex):vec4(.73,.75,.78,1.);if(billboard){if(sampleColor.a<.5)discard;color=vec4(sampleColor.rgb,1.);return;}vec3 n=normalize(cross(dFdx(pos),dFdy(pos)));float shade=0.65+0.35*abs(dot(n,normalize(vec3(.3,.4,1.0))));vec3 illumination=vec3(shade);for(int i=0;i<8;++i){if(i<lightCount){float a=max(0.,1.-length(pos-lightPosRadius[i].xyz)/max(1.,lightPosRadius[i].w));illumination+=lightColors[i]*a*a*1.4;}}color=vec4(sampleColor.rgb*illumination,1.0);}"
            : version+varying+"uniform sampler2D image;uniform bool textured;uniform bool wire;uniform bool billboard;uniform vec4 debugColor;void main(){if(wire){gl_FragColor=debugColor;return;}vec4 sampleColor=textured?texture2D(image,tex):vec4(.73,.75,.78,1.);if(billboard&&sampleColor.a<.5)discard;gl_FragColor=vec4(sampleColor.rgb,1.0);}";
        valid_=program_->addShaderFromSourceCode(QOpenGLShader::Vertex,vertex)&&program_->addShaderFromSourceCode(QOpenGLShader::Fragment,fragment);
        if(valid_){program_->bindAttributeLocation("p",0);program_->bindAttributeLocation("uv",1);valid_=program_->link();}
        if(!valid_){error_="OpenGL shader initialization failed: "+program_->log();qWarning().noquote()<<error_;}
        // The fullscreen triangle needs gl_VertexID (GL/ES 3+). Older contexts
        // still render the map, using the blue clear color for outdoor sky.
        if(modern){sky_=std::make_unique<QOpenGLShaderProgram>();
            const auto sv=version+"out vec2 uv;void main(){vec2 p=vec2((gl_VertexID<<1)&2,gl_VertexID&2);uv=p;gl_Position=vec4(p*2.0-1.0,0,1);}";
            const auto sf=version+"in vec2 uv;out vec4 color;void main(){color=vec4(mix(vec3(.65,.78,.87),vec3(.24,.47,.73),clamp(uv.y,0.0,1.0)),1);}";
            if(!sky_->addShaderFromSourceCode(QOpenGLShader::Vertex,sv)||!sky_->addShaderFromSourceCode(QOpenGLShader::Fragment,sf)||!sky_->link())sky_.reset();
        }
        dirty_=true;QTimer::singleShot(0,this,[this]{reportStatus();});
    }
    void showEvent(QShowEvent*e)override{QOpenGLWidget::showEvent(e);QTimer::singleShot(0,this,[this]{reportStatus();});}
    void paintGL()override{glDepthMask(GL_TRUE);glDisable(GL_BLEND);glClearColor(scene_&&scene_->outdoor?.43f:0.f,scene_&&scene_->outdoor?.65f:0.f,scene_&&scene_->outdoor?.85f:0.f,1);glClear(GL_COLOR_BUFFER_BIT|GL_DEPTH_BUFFER_BIT);if(dirty_)upload();if(!valid_||!scene_||draws_.empty()){if(!error_.isEmpty()){QPainter p(this);p.setPen(Qt::white);p.drawText(rect().adjusted(12,12,-12,-12),Qt::TextWordWrap,error_);}return;}glDisable(GL_CULL_FACE);if(vao_.isCreated())vao_.bind();if(scene_->outdoor&&sky_){glDisable(GL_DEPTH_TEST);sky_->bind();glDrawArrays(GL_TRIANGLES,0,3);sky_->release();}glEnable(GL_DEPTH_TEST);glDepthFunc(GL_LEQUAL);QMatrix4x4 projection,view;projection.perspective(75.f,float(width())/std::max(1,height()),8.f,scene_->outdoor?180000.f:60000.f);view.lookAt(position_,position_+forward(),{0,0,1});program_->bind();bindMeshAttributes();program_->setUniformValue("mvp",projection*view);program_->setUniformValue("image",0);program_->setUniformValue("textured",int(textured_&&!wire_));program_->setUniformValue("wire",int(wire_));program_->setUniformValue("billboard",0);program_->setUniformValue("debugColor",QVector4D(.85,.9,1.,1.));
        if(program_->uniformLocation("lightCount")>=0){std::array<QVector4D,8> pr{};std::array<QVector3D,8> rgb{};std::vector<std::pair<float,size_t>> near; if(lights_&&!wire_){for(size_t i=0;i<scene_->lights.size();++i){const auto&l=scene_->lights[i];near.emplace_back((QVector3D(l.position.x,l.position.y,l.position.z)-position_).lengthSquared(),i);}auto n=std::min<size_t>(8,near.size());std::partial_sort(near.begin(),near.begin()+n,near.end());for(size_t i=0;i<n;++i){const auto&l=scene_->lights[near[i].second];pr[i]={l.position.x,l.position.y,l.position.z,l.radius};rgb[i]={l.r/255.f,l.g/255.f,l.b/255.f};}}program_->setUniformValue("lightCount",int(std::min<size_t>(8,near.size())));program_->setUniformValueArray("lightPosRadius",pr.data(),8);program_->setUniformValueArray("lightColors",rgb.data(),8);}
        // Only world triangles are culled. The sky, sprite billboards and
        // debug/wireframe lines must remain independent of this option.
        if(cullBackfaces_&&!wire_){glFrontFace(GL_CCW);glCullFace(GL_BACK);glEnable(GL_CULL_FACE);}
        for(auto&d:draws_){d.texture->bind(0);if(wire_){glDrawArrays(GL_LINES,d.lineFirst,d.lineCount);}else glDrawArrays(GL_TRIANGLES,d.first,d.count);d.texture->release();}
        glDisable(GL_CULL_FACE);
        if(sprites_&&!wire_){program_->setUniformValue("billboard",1);program_->setUniformValue("textured",1);program_->setUniformValue("cameraRight",right());for(auto&d:spriteDraws_){program_->setUniformValue("billboardSize",d.size);program_->setUniformValue("billboardCentered",int(d.centered));d.texture->bind(0);glDrawArrays(GL_TRIANGLES,d.first,d.count);d.texture->release();}program_->setUniformValue("billboard",0);}
        if(entities_){program_->setUniformValue("wire",1);for(const auto&d:markerDraws_){program_->setUniformValue("debugColor",d.color);glDrawArrays(GL_LINES,d.first,d.count);}}
        program_->disableAttributeArray(0);program_->disableAttributeArray(1);buffer_.release();program_->release();if(vao_.isCreated())vao_.release();glDisable(GL_DEPTH_TEST);
        QPainter p(this);p.setPen(Qt::white);p.fillRect(QRect(6,6,qMin(width()-12,360),42),QColor(0,0,0,150));p.drawText(12,21,QString("X %1  Y %2  Z %3 | Speed %4").arg(qRound(position_.x())).arg(qRound(position_.y())).arg(qRound(position_.z())).arg(qRound(speed_)));p.drawText(12,39,"Hold RMB + WASD / Q E | Shift boost");}
    void mousePressEvent(QMouseEvent*e)override{if(valid_&&scene_&&e->button()==Qt::RightButton&&rect().contains(e->position().toPoint())){setFocus(Qt::MouseFocusReason);navigating_=true;last_=e->position();keys_.clear();setCursor(Qt::BlankCursor);grabMouse();warp_=!QGuiApplication::platformName().startsWith("wayland");relativeActive_=!warp_&&relative_.start([this](double dx,double dy){if(navigating_)rotate(float(dx),float(dy));});if(warp_)recenter();else if(!relativeActive_)qWarning()<<"Native Wayland relative mouse unavailable; use RMB + arrow keys or launch with QT_QPA_PLATFORM=xcb.";elapsed_.start();motion_.start(16);e->accept();return;}QOpenGLWidget::mousePressEvent(e);}
    void mouseMoveEvent(QMouseEvent*e)override{if(!navigating_){QOpenGLWidget::mouseMoveEvent(e);return;}if(!(e->buttons()&Qt::RightButton)){releaseNavigation();return;}if(!relativeActive_){auto delta=e->position()-last_;last_=e->position();rotate(float(delta.x()),float(delta.y()));if(warp_&&!rect().adjusted(12,12,-12,-12).contains(e->position().toPoint()))recenter();}e->accept();}
    void mouseReleaseEvent(QMouseEvent*e)override{if(e->button()==Qt::RightButton){releaseNavigation();e->accept();return;}QOpenGLWidget::mouseReleaseEvent(e);}
    void keyPressEvent(QKeyEvent*e)override{if(e->key()==Qt::Key_Escape&&navigating_){releaseNavigation();e->accept();return;}if(navigating_){keys_.insert(e->key());e->accept();return;}if(e->key()==Qt::Key_R){resetCamera();e->accept();return;}QOpenGLWidget::keyPressEvent(e);}
    void keyReleaseEvent(QKeyEvent*e)override{if(navigating_){if(!e->isAutoRepeat())keys_.remove(e->key());e->accept();return;}QOpenGLWidget::keyReleaseEvent(e);}
    void wheelEvent(QWheelEvent*e)override{if(navigating_){speed_=std::clamp(speed_*std::pow(1.2f,e->angleDelta().y()/120.f),32.f,65536.f);update();e->accept();return;}e->ignore();}
    void focusOutEvent(QFocusEvent*e)override{releaseNavigation();QOpenGLWidget::focusOutEvent(e);}
    void hideEvent(QHideEvent*e)override{releaseNavigation();QOpenGLWidget::hideEvent(e);}
    bool event(QEvent*e)override{if(e->type()==QEvent::WindowDeactivate||e->type()==QEvent::UngrabMouse)releaseNavigation();if(e->type()==QEvent::ShortcutOverride&&navigating_){
        auto *key=static_cast<QKeyEvent*>(e);
        // Allow the viewport's own shortcuts even during RMB navigation.
        if(key->modifiers()==Qt::NoModifier&&(key->key()==Qt::Key_C||key->key()==Qt::Key_F4))return QOpenGLWidget::event(e);
        e->accept();return true;
    }return QOpenGLWidget::event(e);}
public:
    explicit MapViewport(QWidget *parent=nullptr):QOpenGLWidget(parent){setFocusPolicy(Qt::StrongFocus);QSurfaceFormat f=QSurfaceFormat::defaultFormat();f.setDepthBufferSize(24);setFormat(f);setMinimumSize(160,120);motion_.setTimerType(Qt::PreciseTimer);connect(&motion_,&QTimer::timeout,this,[this]{tick();});}
    void setStatusLabel(QLabel *label){status_=label;reportStatus();}
    ~MapViewport()override{releaseNavigation();if(context())disconnect(context(),nullptr,this,nullptr);cleanup();}
    void setScene(std::shared_ptr<const mmqt::MapScene>s){if(scene_==s)return;releaseNavigation();scene_=std::move(s);dirty_=true;if(!scene_&&isValid()){makeCurrent();clearGpu();doneCurrent();}resetCamera();QTimer::singleShot(0,this,[this]{reportStatus();});}
    void resetCamera(){if(scene_){position_=scene_->start;yaw_=scene_->yaw;pitch_=scene_->partyStart?0.f:scene_->outdoor?-35.f:0.f;speed_=scene_->outdoor?2048.f:256.f;}update();}
    void stopNavigation(){releaseNavigation();}
    void setBackfaceCulling(bool b){cullBackfaces_=b;update();}
    void setWire(bool b){wire_=b;update();}void setTextured(bool b){textured_=b;update();}
    void setSprites(bool b){sprites_=b;update();}void setLights(bool b){lights_=b;update();}void setEntities(bool b){entities_=b;update();}
    void copyCamera(const MapViewport &other){position_=other.position_;yaw_=other.yaw_;pitch_=other.pitch_;speed_=other.speed_;wire_=other.wire_;textured_=other.textured_;sprites_=other.sprites_;lights_=other.lights_;entities_=other.entities_;cullBackfaces_=other.cullBackfaces_;update();}
};
MapPreviewWidget::MapPreviewWidget(QWidget *parent):QWidget(parent){
    auto*l=new QVBoxLayout(this);l->setContentsMargins(0,0,0,0);
    auto*bar=new QHBoxLayout;
    auto*reset=new QPushButton("Reset camera",this);
    auto*obj=new QPushButton("Export OBJ",this);
    view_=new MapViewport(this);
    auto addToggle=[&](QHBoxLayout*row,const QString&name,bool checked,auto setter,const QString&hint){
        auto*b=new QPushButton(name,this);b->setCheckable(true);b->setChecked(checked);b->setToolTip(hint);
        (view_->*setter)(checked);
        row->addWidget(b);toggles_.append(b);connect(b,&QPushButton::toggled,view_,setter);return b;
    };
    bar->addWidget(reset);
    addToggle(bar,"Textures",true,&MapViewport::setTextured,"Show map textures");
    addToggle(bar,"Wireframe",false,&MapViewport::setWire,"Show triangle edges");
    auto*cull=addToggle(bar,"Cull",QSettings().value("map/cullBackfaces",false).toBool(),&MapViewport::setBackfaceCulling,"Backface culling (C): hide back-facing world triangles");
    connect(cull,&QPushButton::toggled,this,[](bool checked){QSettings().setValue("map/cullBackfaces",checked);});
    bar->addWidget(obj);bar->addStretch();l->addLayout(bar);
    auto*overlays=new QHBoxLayout;
    addToggle(overlays,"Sprites",true,&MapViewport::setSprites,"Static camera-facing decoration sprites");
    addToggle(overlays,"Lights",true,&MapViewport::setLights,"Approximate colored lighting: nearest eight lights (modern GL)");
    addToggle(overlays,"Entities",false,&MapViewport::setEntities,"Red: monster spawn; yellow: item spawn; orange: actor; green: item; purple: missing sprite");
    overlays->addStretch();
    fullscreenButton_=new QPushButton("Fullscreen",this);fullscreenButton_->setToolTip("Toggle fullscreen (F4)");
    overlays->addWidget(fullscreenButton_);l->addLayout(overlays);
    l->addWidget(view_,1);status_=new QLabel(this);status_->setWordWrap(true);l->addWidget(status_);view_->setStatusLabel(status_);
    connect(reset,&QPushButton::clicked,view_,&MapViewport::resetCamera);
    connect(obj,&QPushButton::clicked,this,[this]{if(!scene_)return;auto p=QFileDialog::getSaveFileName(this,"Export map mesh",QDir::homePath()+"/map.obj","Wavefront OBJ (*.obj)");if(p.isEmpty())return;if(!p.endsWith(".obj",Qt::CaseInsensitive))p+=".obj";QString err;if(!mmqt::exportMapObj(*scene_,p,err))QMessageBox::warning(this,"Map export",err);});
    connect(fullscreenButton_,&QPushButton::clicked,this,&MapPreviewWidget::toggleFullscreen);
    auto*f4=new QShortcut(QKeySequence(Qt::Key_F4),this);f4->setContext(Qt::WidgetWithChildrenShortcut);f4->setAutoRepeat(false);
    connect(f4,&QShortcut::activated,this,&MapPreviewWidget::toggleFullscreen);
    auto*c=new QShortcut(QKeySequence(Qt::Key_C),this);c->setContext(Qt::WidgetWithChildrenShortcut);c->setAutoRepeat(false);
    connect(c,&QShortcut::activated,cull,&QPushButton::click);
}
void MapPreviewWidget::setScene(std::shared_ptr<const mmqt::MapScene>s){
    // The fullscreen window is a snapshot of the current map; do not keep it
    // open after the main preview changes to another scene.
    if(fullscreenDialog_&&scene_!=s)fullscreenDialog_->reject();
    scene_=std::move(s);view_->setScene(scene_);fullscreenButton_->setEnabled(bool(scene_));
}
void MapPreviewWidget::copyViewFrom(const MapPreviewWidget &other){
    view_->copyCamera(*other.view_);
    for(int i=0;i<toggles_.size();++i){const QSignalBlocker blocker(toggles_[i]);toggles_[i]->setChecked(other.toggles_[i]->isChecked());}
}
void MapPreviewWidget::toggleFullscreen(){
    if(fullscreenHost_){view_->stopNavigation();fullscreenHost_->accept();return;}
    if(!scene_||fullscreenDialog_)return;
    view_->stopNavigation();
    // Keep the embedded widget in its original window/context. A dedicated
    // fullscreen context avoids reparenting QOpenGLWidget across windows,
    // which can destroy the original context on some platforms.
    auto*d=new QDialog(this);fullscreenDialog_=d;
    d->setAttribute(Qt::WA_DeleteOnClose);d->setWindowModality(Qt::WindowModal);
    d->setWindowTitle("Map preview — F4 / Escape to close");
    auto*l=new QVBoxLayout(d);l->setContentsMargins(0,0,0,0);
    auto*full=new MapPreviewWidget(d);full->fullscreenHost_=d;
    full->fullscreenButton_->setText("Exit fullscreen");
    full->fullscreenButton_->setToolTip("Exit fullscreen (F4 / Escape)");
    l->addWidget(full);full->setScene(scene_);full->copyViewFrom(*this);
    connect(d,&QDialog::finished,this,[this,full](int){
        full->view_->stopNavigation();
        if(scene_==full->scene_)copyViewFrom(*full);
        fullscreenDialog_.clear();
        if(isVisible())view_->setFocus(Qt::OtherFocusReason);
    });
    d->showFullScreen();full->view_->setFocus(Qt::OtherFocusReason);
}
