#include "MapGeometry.h"
#include <algorithm>
#include <cmath>
#include <limits>
#include <stdexcept>
namespace mmqt::maps {
namespace {
using Size=std::size_t;
struct Reader {
    std::string_view b;
    void require(Size p,Size n) const {if(p>b.size()||n>b.size()-p)throw std::runtime_error("Truncated or unsupported MM7 map structure");}
    unsigned u8(Size p)const{require(p,1);return static_cast<unsigned char>(b[p]);}
    unsigned u16(Size p)const{return u8(p)|(u8(p+1)<<8);}
    uint32_t u32(Size p)const{return u16(p)|(uint32_t(u16(p+2))<<16);}
    int i16(Size p)const{auto v=u16(p);return v>=32768?int(v)-65536:int(v);}
    int32_t i32(Size p)const{auto v=u32(p);return v>=0x80000000u?int32_t(int64_t(v)-4294967296ll):int32_t(v);}
    Size count(Size p,Size limit)const{auto n=u32(p);if(n>limit)throw std::runtime_error("Map count exceeds safety limit");return n;}
    std::string name(Size p,Size n)const{require(p,n);auto s=b.substr(p,n);auto zero=s.find('\0');if(zero!=s.npos)s=s.substr(0,zero);return std::string(s);}
};
void bounds(Geometry &g,const Vec &v){g.minimum.x=std::min(g.minimum.x,v.x);g.minimum.y=std::min(g.minimum.y,v.y);g.minimum.z=std::min(g.minimum.z,v.z);g.maximum.x=std::max(g.maximum.x,v.x);g.maximum.y=std::max(g.maximum.y,v.y);g.maximum.z=std::max(g.maximum.z,v.z);}
Vertex vert(const Vec &v,float u,float w){return {v.x,v.y,v.z,u,w};}
Vec pos32(const Reader&r,Size p){return {float(r.i32(p)),float(r.i32(p+4)),float(r.i32(p+8))};}
Vec pos16(const Reader&r,Size p){return {float(r.i16(p)),float(r.i16(p+2)),float(r.i16(p+4))};}
Size decorations(Geometry &g,const Reader &r,Size p){
    auto n=r.count(p,100000);p+=4;r.require(p,n*64);const auto names=p+n*32;g.decorationCount=int(n);
    for(Size i=0;i<n;++i){auto name=r.name(names+i*32,32);auto o=p+i*32;auto v=pos32(r,o+4);if(name=="Party Start"){if(!g.spawn)g.spawn=Spawn{v,r.i32(o+16)};continue;}if(!name.empty()&&g.decorations.size()<4096)g.decorations.push_back({v,std::move(name),int(r.u16(o)),r.i32(o+16),int(r.u16(o+2))});}
    return p+n*64;
}
Size spawns(Geometry &g,const Reader&r,Size p){auto n=r.count(p,100000);p+=4;r.require(p,n*24);for(Size i=0;i<n&&g.markers.size()<4096;++i){auto o=p+i*24;auto k=r.u16(o+14);if(k!=2&&k!=3)continue;g.markers.push_back({pos32(r,o),k==3?MarkerKind::MonsterSpawn:MarkerKind::ItemSpawn,float(r.u16(o+12)),int(r.u16(o+16))});}return p+n*24;}
void indoorEntities(Geometry &g,const Reader&r,Size p){p=decorations(g,r,p);auto n=r.count(p,100000);p+=4;r.require(p,n*16);for(Size i=0;i<n&&g.lights.size()<1024;++i){auto o=p+i*16;auto radius=r.i16(o+6);if(radius>0&&!(r.u16(o+12)&8))g.lights.push_back({pos16(r,o),float(radius),int(r.u8(o+8)),int(r.u8(o+9)),int(r.u8(o+10))});}p+=n*16;auto nodes=r.count(p,1000000);p+=4;r.require(p,nodes*8);p+=nodes*8;spawns(g,r,p);}
void indoor(Geometry &g,const Reader&r){
    // MM7 BLV: 136-byte header, counted vertices and 96-byte facet records.
    Size p=136,n=r.count(p,1000000);p+=4;r.require(p,n*6);std::vector<Vec> v;v.reserve(n);
    for(Size i=0;i<n;++i){Vec a{float(r.i16(p)),float(r.i16(p+2)),float(r.i16(p+4))};v.push_back(a);bounds(g,a);p+=6;}
    g.vertices=int(n);auto f=r.count(p,200000);p+=4;g.facets=int(f);r.require(p,f*96);const auto records=p;p+=f*96;
    const auto arraySize=r.count(104,64*1024*1024);r.require(p,arraySize);const auto arraysEnd=p+arraySize;const auto names=arraysEnd;r.require(names,f*10);
    const auto dataCountPos=names+f*10;auto extras=r.count(dataCountPos,200001);const auto extrasPos=dataCountPos+4;r.require(extrasPos,extras*36);
    Size cornerCount=0;
    for(Size i=0;i<f;++i){auto o=records+i*96;auto k=r.u8(o+93);if(k>104)throw std::runtime_error("Invalid BLV facet vertex count");cornerCount+=k;if(cornerCount>2000000)throw std::runtime_error("BLV corner count exceeds safety limit");auto step=(k+1)*2;if(p>arraysEnd||6*step>arraysEnd-p)throw std::runtime_error("Invalid BLV facet arrays");
        auto flags=r.u32(o+44);auto extra=r.u16(o+72);if(extra>=extras)throw std::runtime_error("Invalid BLV extra facet index");auto du=r.i16(extrasPos+extra*36+20),dv=r.i16(extrasPos+extra*36+22);
        Face face;face.texture=r.name(names+i*10,10);
        for(unsigned j=0;j<k;++j){auto id=r.u16(p+j*2);if(id>=v.size())throw std::runtime_error("Invalid BLV vertex index");face.corners.push_back(vert(v[id],float(r.i16(p+4*step+j*2)+du),float(r.i16(p+5*step+j*2)+dv)));}
        // Vanilla BLVs may contain line/degenerate facets. Consume all six arrays
        // and retain the original facet count for DLV indexing, but emit no mesh.
        // Portal and invisible surfaces are not solid visible geometry.
        if(k>=3&&!(flags&1u)&&!(flags&0x2000u)&&!face.texture.empty())g.faces.push_back(std::move(face));
        p+=6*step;
    }
    if(p!=arraysEnd)throw std::runtime_error("BLV facet array size mismatch");
    // Extra-facet names, room structures + their variable data, door count, decorations.
    // Some editors vary ancillary sections; failure here must not discard valid geometry.
    try{auto roomsPos=extrasPos+extras*36+extras*10;auto rooms=r.count(roomsPos,100000);auto decor=roomsPos+4+rooms*116+r.count(108,64*1024*1024)+r.count(112,64*1024*1024)+4;indoorEntities(g,r,decor);}catch(const std::exception&e){g.entityWarning=e.what();}
}
void outdoor(Geometry&g,const Reader&r){
    // 176-byte MM7 header; three 128x128 byte maps, normal metadata and normals.
    constexpr Size height=176,tile=height+16384,normalCount=176+3*16384;
    r.require(0,normalCount+4);for(int i=0;i<4;++i)g.tileBase[i]=r.u16(162+i*4);
    auto point=[&](int x,int y){return Vec{float((x-64)*512),float((64-y)*512),float(r.u8(height+y*128+x)*32)};};
    for(int y=0;y<128;++y)for(int x=0;x<128;++x)bounds(g,point(x,y));
    auto normals=r.count(normalCount,1000000);Size p=normalCount+4+128*128*12+normals*12;
    auto models=r.count(p,4096);p+=4;auto headers=p;r.require(p,models*188);p+=models*188;g.models=int(models);
    Size cornerCount=0;
    for(Size i=0;i<models;++i){auto h=headers+i*188;auto nv=r.count(h+68,1000000),nf=r.count(h+76,200000);if(g.vertices+nv>1000000||g.facets+nf>200000)throw std::runtime_error("Outdoor geometry exceeds limits");g.vertices+=int(nv);g.facets+=int(nf);
        r.require(p,nv*12);std::vector<Vec> v;v.reserve(nv);for(Size j=0;j<nv;++j){Vec a{float(r.i32(p)),float(r.i32(p+4)),float(r.i32(p+8))};v.push_back(a);bounds(g,a);p+=12;}
        r.require(p,nf*320);const auto names=p+nf*310;
        for(Size j=0;j<nf;++j){auto o=p+j*308;auto k=r.u8(o+302);if(k<3||k>20)throw std::runtime_error("Invalid ODM facet vertex count");cornerCount+=k;if(cornerCount>2000000)throw std::runtime_error("ODM corner count exceeds safety limit");auto flags=r.u32(o+28);Face face;face.texture=r.name(names+j*10,10);
            // Model U and V are stored as signed pixel coordinates; separate offsets.
            auto du=r.i16(o+274),dv=r.i16(o+276);
            for(unsigned a=0;a<k;++a){auto id=r.u16(o+32+a*2);if(id>=v.size())throw std::runtime_error("Invalid ODM vertex index");face.corners.push_back(vert(v[id],float(r.i16(o+72+a*2)+du),float(r.i16(o+112+a*2)+dv)));}
            if(!(flags&1u)&&!(flags&0x2000u)&&!face.texture.empty())g.faces.push_back(std::move(face));
        }p+=nf*320;
    }
    try{p=decorations(g,r,p);auto ids=r.count(p,4000000);p+=4;r.require(p,ids*2+65536);p+=ids*2+65536;spawns(g,r,p);
        // Outdoor random spawns with Z=0 are ground-relative. Preserve nonzero heights.
        for(auto &m:g.markers)if(m.position.z==0){float x=m.position.x/512.f+64,y=64-m.position.y/512.f;if(x>=0&&x<127&&y>=0&&y<127){int ix=int(x),iy=int(y);float a=x-ix,b=y-iy;auto p0=point(ix,iy).z,p1=point(ix+1,iy).z,p2=point(ix,iy+1).z,p3=point(ix+1,iy+1).z;m.position.z=a+b<=1?p0+a*(p1-p0)+b*(p2-p0):p3+(1-a)*(p2-p3)+(1-b)*(p1-p3);}}
    }catch(const std::exception&e){g.entityWarning=e.what();}
    for(int y=0;y<127;++y)for(int x=0;x<127;++x){Face f;f.tile=int(r.u8(tile+y*128+x));f.corners={vert(point(x,y),0,0),vert(point(x+1,y),1,0),vert(point(x+1,y+1),1,1),vert(point(x,y+1),0,1)};g.faces.push_back(std::move(f));}
}
}
Geometry decode(std::string_view bytes,bool isOutdoor){Geometry g;g.outdoor=isOutdoor;auto inf=std::numeric_limits<float>::infinity();g.minimum={inf,inf,inf};g.maximum={-inf,-inf,-inf};try{if(bytes.size()>64*1024*1024)throw std::runtime_error("Map exceeds 64 MiB limit");Reader r{bytes};if(isOutdoor)outdoor(g,r);else indoor(g,r);if(g.faces.empty())throw std::runtime_error("No visible map geometry");}catch(const std::exception&e){g.faces.clear();g.error=e.what();}return g;}
bool decodeDelta(Geometry &g,std::string_view bytes){
    // MM7 DLV/DDM: 40 byte header, visibility bitmap, facet attributes, decoration flags,
    // counted 0x344-byte actors and 0x70-byte placed objects. No game state mutation.
    try{if(bytes.size()>64*1024*1024)return false;Reader r{bytes};if(g.decorationCount<0||g.facets<0)return false;Size p=40+(g.outdoor?1936:875)+Size(g.facets)*4+Size(g.decorationCount)*2;auto n=r.count(p,10000);p+=4;r.require(p,n*836);std::vector<Marker> m;
        for(Size i=0;i<n&&m.size()<2048;++i){auto o=p+i*836;auto id=r.u16(o+0x86);auto radius=r.u16(o+0x88),height=r.u16(o+0x8a);auto v=pos16(r,o+0x8e);v.z+=std::clamp(float(height)*.5f,16.f,128.f);m.push_back({v,MarkerKind::Monster,std::clamp(float(radius),16.f,96.f),int(id)});}p+=n*836;
        auto objects=r.count(p,10000);p+=4;r.require(p,objects*112);for(Size i=0;i<objects&&m.size()<4096;++i){auto o=p+i*112;auto id=r.i32(o+36);if(id<=0)continue;auto v=pos32(r,o+4);v.z+=16;m.push_back({v,MarkerKind::Item,16,id});}p+=objects*112;r.require(p,4); // following chest count
        if(r.u32(p)>10000)return false;
        g.markers.insert(g.markers.end(),m.begin(),m.end());return true;
    }catch(const std::exception&){return false;}
}
int terrainTileId(int local,const std::array<int,4>& bases){if(local<90)return local;if(local<234){int group=(local-90)/36;return bases[group]+(local-90)%36;}return local;}
// Project to dominant plane and ear clip. Degenerate/non-simple polygons fall back to a fan.
std::vector<unsigned> triangulate(const std::vector<Vertex>&p){std::vector<unsigned> out;if(p.size()<3)return out;if(p.size()==3)return {0,1,2};
    double nx=0,ny=0,nz=0;for(Size i=0;i<p.size();++i){auto&a=p[i];auto&b=p[(i+1)%p.size()];nx+=(a.y-b.y)*(a.z+b.z);ny+=(a.z-b.z)*(a.x+b.x);nz+=(a.x-b.x)*(a.y+b.y);}int axis=std::abs(nx)>std::abs(ny)?0:1;if(std::abs(nz)>std::abs(axis==0?nx:ny))axis=2;
    auto xy=[&](unsigned i){const auto&v=p[i];return axis==0?std::array<double,2>{v.y,v.z}:axis==1?std::array<double,2>{v.x,v.z}:std::array<double,2>{v.x,v.y};};
    auto cross=[&](unsigned a,unsigned b,unsigned c){auto A=xy(a),B=xy(b),C=xy(c);return (B[0]-A[0])*(C[1]-A[1])-(B[1]-A[1])*(C[0]-A[0]);};double area=0;std::vector<unsigned> ids;for(unsigned i=0;i<p.size();++i){ids.push_back(i);auto A=xy(i),B=xy((i+1)%p.size());area+=A[0]*B[1]-A[1]*B[0];}double sign=area>=0?1:-1;
    while(ids.size()>3){bool found=false;for(Size i=0;i<ids.size();++i){auto a=ids[(i+ids.size()-1)%ids.size()],b=ids[i],c=ids[(i+1)%ids.size()];if(cross(a,b,c)*sign<=1e-7)continue;bool inside=false;for(auto d:ids)if(d!=a&&d!=b&&d!=c&&cross(a,b,d)*sign>=0&&cross(b,c,d)*sign>=0&&cross(c,a,d)*sign>=0){inside=true;break;}if(inside)continue;out.insert(out.end(),{a,b,c});ids.erase(ids.begin()+i);found=true;break;}if(!found){out.clear();for(unsigned i=1;i+1<p.size();++i)out.insert(out.end(),{0,i,i+1});return out;}}
    out.insert(out.end(),ids.begin(),ids.end());return out;
}
}
