#include "MapGeometry.h"
#include <fstream>
#include <iostream>
#include <iterator>
#include <cmath>
#include <stdexcept>
#include <algorithm>
using namespace mmqt::maps;
void check(bool condition,const char *message){if(!condition)throw std::runtime_error(message);}
int main(int argc,char**argv){try{
    check(!decode("",false).error.empty(),"empty indoor must fail");
    check(!decode(std::string(136,'\0'),false).error.empty(),"truncated indoor must fail");
    check(!decode(std::string(50000,'\0'),true).error.empty(),"truncated outdoor must fail");
    // A vanilla BLV can contain non-renderable two-vertex facets. They still
    // occupy full directory records and six variable-length arrays.
    {
        std::string b(136, '\0');
        auto put32=[&](size_t at,uint32_t value){for(unsigned j=0;j<4;++j)b[at+j]=char((value>>(8*j))&255);};
        auto append32=[&](uint32_t value){auto at=b.size();b.resize(at+4);put32(at,value);};
        auto append16=[&](unsigned value){b.push_back(char(value&255));b.push_back(char((value>>8)&255));};
        put32(104,12*(3+4)); // 2 + 1 and 3 + 1 array entries per facet
        append32(3);
        for(auto v:std::vector<Vec>{{0,0,0},{64,0,0},{0,64,0}}){append16(unsigned(v.x));append16(unsigned(v.y));append16(unsigned(v.z));}
        append32(2);const auto records=b.size();b.resize(records+2*96,'\0');
        b[records+93]=2;b[records+96+93]=3;
        const auto arrays=b.size();
        for(unsigned k:{2u,3u})for(unsigned a=0;a<6;++a)for(unsigned j=0;j<=k;++j)append16(a==0&&j<k?j:0);
        b.append("line",4);b.append(6,'\0');b.append("triangle",8);b.append(2,'\0');
        append32(1);b.append(36,'\0');b.append(10,'\0');
        auto g=decode(b,false);check(g.error.empty()&&g.facets==2&&g.faces.size()==1&&g.faces[0].texture=="triangle"&&g.faces[0].corners.size()==3,"degenerate BLV facet array alignment");
        auto invalid=b;invalid[records+93]=char(105);check(!decode(invalid,false).error.empty(),"excessive BLV corner count");
        invalid=b;invalid[arrays]=3;check(!decode(invalid,false).error.empty(),"invalid index in degenerate facet");
    }
    check(terrainTileId(89,{90,126,270,414})==89,"direct tile");
    check(terrainTileId(162,{90,126,270,414})==270,"tileset mapping");
    std::vector<Vertex> p{{0,0,0,0,0},{4,0,0,0,0},{4,4,0,0,0},{2,2,0,0,0},{0,4,0,0,0}};
    auto t=triangulate(p);check(t.size()==9,"concave triangle count");double area=0;for(size_t i=0;i<t.size();i+=3){for(int j=0;j<3;++j)check(t[i+j]<p.size(),"triangle index");auto a=p[t[i]],b=p[t[i+1]],c=p[t[i+2]];area+=std::abs((b.x-a.x)*(c.y-a.y)-(b.y-a.y)*(c.x-a.x))*0.5;}
    check(std::abs(area-12)<1e-6,"concave triangle area");
    for(int i=1;i<argc;++i){std::string name=argv[i];std::ifstream f(name,std::ios::binary);check(bool(f),"sample open");std::string data((std::istreambuf_iterator<char>(f)),{});bool outdoor=name.size()>=4&&name.substr(name.size()-4)==".odm";auto g=decode(data,outdoor);if(!g.error.empty())throw std::runtime_error(g.error);size_t triangles=0;for(auto &face:g.faces){auto tri=triangulate(face.corners);for(auto index:tri)check(index<face.corners.size(),"sample index");triangles+=tri.size()/3;}
        std::cout<<name<<": "<<g.vertices<<" model vertices, "<<g.facets<<" facets, "<<g.models<<" models, "<<triangles<<" triangles";if(g.spawn)std::cout<<", Party Start "<<g.spawn->position.x<<","<<g.spawn->position.y<<","<<g.spawn->position.z<<", direction "<<g.spawn->direction;std::cout<<'\n';
        if(name.find("d01.blv")!=std::string::npos){check(g.vertices==5507&&g.facets==4277&&triangles==10890,"vanilla d01 geometry");}
        if(name.find("hub.blv")!=std::string::npos){check(g.vertices==206&&g.facets==132&&g.spawn&&g.spawn->position.x==-17&&g.spawn->direction==1017,"hub sample geometry/spawn");}
        if(name.find("amber-east.odm")!=std::string::npos){check(g.vertices==10377&&g.facets==6620&&g.models==124&&g.spawn&&g.spawn->position.x==-22255&&g.spawn->direction==2046,"outdoor sample geometry/spawn");}
        auto count=[&](MarkerKind kind){return std::count_if(g.markers.begin(),g.markers.end(),[&](auto&m){return m.kind==kind;});};
        if(name.find("hub.blv")!=std::string::npos){check(g.decorationCount==22&&count(MarkerKind::MonsterSpawn)==1,"hub decorations/spawns");
            // Inject an explicit MM7 light into a copy of the sample, before its BSP records.
            auto u32=[&](size_t p){return uint32_t(uint8_t(data[p]))|uint32_t(uint8_t(data[p+1]))<<8|uint32_t(uint8_t(data[p+2]))<<16|uint32_t(uint8_t(data[p+3]))<<24;};
            size_t p=140+u32(136)*6;p+=4+u32(p)*106+u32(104);p+=4+u32(p)*46;p+=4+u32(p)*116+u32(108)+u32(112)+4;p+=4+u32(p)*64;check(u32(p)==0,"sample light section");auto lit=data;lit[p]=1;std::string record(16,'\0');record[0]=10;record[2]=20;record[4]=30;record[6]=char(128);record[8]=char(255);record[9]=char(64);record[10]=char(32);lit.insert(p+4,record);auto lg=decode(lit,false);check(lg.error.empty()&&lg.lights.size()==1&&lg.lights[0].position.x==10&&lg.lights[0].radius==128&&lg.lights[0].g==64,"synthetic colored indoor light");
        }
        if(name.find("amber-east.odm")!=std::string::npos)check(g.decorationCount==780&&count(MarkerKind::MonsterSpawn)==79,"outdoor decorations/spawns");
        check(!decodeDelta(g,""),"empty delta must fail");
        std::ifstream companion(name.substr(0,name.size()-4)+(outdoor?".ddm":".dlv"),std::ios::binary);
        if(companion){std::string d((std::istreambuf_iterator<char>(companion)),{});check(!decodeDelta(g,std::string_view(d).substr(0,20)),"truncated delta");check(decodeDelta(g,d),"sample delta");std::cout<<"  Decorations "<<g.decorationCount<<", lights "<<g.lights.size()<<", spawn markers "<<count(MarkerKind::MonsterSpawn)<<", item spawns "<<count(MarkerKind::ItemSpawn)<<", actors "<<count(MarkerKind::Monster)<<", items "<<count(MarkerKind::Item)<<'\n';if(name.find("amber-east.odm")!=std::string::npos)check(count(MarkerKind::Monster)==11&&count(MarkerKind::Item)==72,"outdoor actor and item counts");}
        for(size_t cut:{size_t(0),size_t(135),size_t(512)})check(!decode(std::string_view(data).substr(0,cut),outdoor).error.empty(),"sample truncation");
    }
    std::cout<<"Map geometry tests passed\n";return 0;
}catch(const std::exception&e){std::cerr<<e.what()<<'\n';return 1;}}
