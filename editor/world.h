#pragma once
#include "design.h"
#include <QVector2D>
namespace World {
using P = QVector2D;
inline V xyz(P p,float z=0){return V(p,z);}
inline P right(P d){return {d.y(),-d.x()};}
inline float dot(P a,P b){return P::dotProduct(a,b);}
inline float sat(float x){return std::clamp(x,0.f,1.f);}
inline float ease(float x){x=sat(x);return x*x*(3-2*x);}
inline float mix(float a,float b,float t){return a+(b-a)*t;}
inline A xy(P p){return {p.x(),p.y()};}
inline P pos(QJsonValue v){return point(v.toArray()).toVector2D();}
enum Material {Meadow,Pasture,Wheat,Earth,Rock,Gravel,Concrete,Asphalt,Marked,Brick,Roof,Stucco,
    Window,Metal,Signal,Bark,Pine,Leaf,Glass,White,Ochre,Shutter,Dark,Blue,Stone,Olive};
extern const QStringList materials,objects;
struct Strip {float width=1,height=0,slope=0; int mat=Gravel;};
struct Profile {QString name; QVector<Strip> strips;};
struct Node {P p; float z=0;bool fixed=false,bridge=false; float width=1,bank=0;int profile=0;};
struct Road {QString name; QVector<Node> nodes;};
struct Stroke {P p;float radius=20,value=2;int mode=0,mat=0;};
struct Group {
    int model=0,mode=0;
    QVector<P> path;
    float angle=0,scale=1,spacing=10,density=1,slope=.6,variation=0,offset=0;
    int seed=1;
};
struct Map {
    int seed=41;
    float relief=1,range=100,base=0;
    P start;
    float heading=0;
    bool upper=false;
    QImage height;
    QVector<Profile> profiles;
    QVector<Road> roads;
    QVector<Stroke> strokes;
    QVector<Group> groups;
    QVector<J> imports;
    QByteArray json() const;
    static Map load(QByteArray data);
};
Map valley(bool empty=false);
QVector<P> spline(QVector<P> pts,float step=5);
struct Ground {
    static constexpr int N=2001;
    QVector<float> z;
    QByteArray paint;
    Ground(const Map &m);
    int index(P p) const{return qBound(0,qRound(p.x())+1000,2000)+N*qBound(0,qRound(p.y())+1000,2000);}
    float at(P p) const;
};
struct Scene {
    Mesh deck,land,props;
    QImage atlas;
    QVector<QVector<int>> buckets;
    int instances=0;
    float surface(P,bool upper=false) const;
    void write(const Map&,QString dir,int tile=125) const;
};
Scene generate(const Map&);
QImage atlas(const Map&);
void populate(Scene&,const Map&,std::function<float(P)> distance);
void place(Mesh&,int model,P,float z,float angle,float scale);
int run(QStringList args);
void open();
}
