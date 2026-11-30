#pragma once
#include <array>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>
namespace mmqt::maps {
struct Vec { float x=0,y=0,z=0; };
struct Vertex { float x,y,z,u,v; }; // UVs in texture pixels unless terrain
struct Face { std::string texture; std::vector<Vertex> corners; int tile=-1; };
struct Spawn { Vec position; int direction=0; };
struct Decoration { Vec position; std::string name; int id=0, direction=0, flags=0; };
struct Light { Vec position; float radius=0; int r=255,g=255,b=255; };
enum class MarkerKind { MonsterSpawn, ItemSpawn, Monster, Item, MissingSprite };
struct Marker { Vec position; MarkerKind kind; float radius=32; int id=0; };
struct Geometry {
    bool outdoor=false; std::string error;
    std::vector<Face> faces;
    std::optional<Spawn> spawn;
    std::vector<Decoration> decorations;
    std::vector<Light> lights;
    std::vector<Marker> markers;
    int decorationCount=0;
    std::string entityWarning;
    std::array<int,4> tileBase{};
    int vertices=0, facets=0, models=0;
    Vec minimum{}, maximum{};
};
Geometry decode(std::string_view bytes,bool outdoor);
bool decodeDelta(Geometry &geometry,std::string_view bytes);
std::vector<unsigned> triangulate(const std::vector<Vertex>& polygon);
int terrainTileId(int local,const std::array<int,4>& bases);
}
