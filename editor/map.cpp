#include "world.h"
namespace World {
const QStringList materials={"Meadow","Pasture","Wheat","Soil","Rock","Gravel","Concrete","Asphalt","Marked road","Brick"};
const QStringList objects={"House","Farmhouse","Church","Workshop","Canopy","Pump","Fuel sign","Lamp","Fence","Guardrail","Chevron","Cypress","Pine","Oak","Boulder","Parked car","Water tower","Hay bale","Wall"};
QByteArray Map::json() const {
    A ps,rs,gs,ss,ms;
    for(auto &p:profiles){
        A a;
        for(auto s:p.strips)a.append(A{s.width,s.height,s.slope,s.mat});
        ps.append(J{{"name",p.name},{"strips",a}});
    }
    for(auto &r:roads){
        A a;
        for(auto n:r.nodes)a.append(A{xy(n.p),n.z,n.fixed,n.bridge,n.width,n.bank,n.profile});
        rs.append(J{{"name",r.name},{"nodes",a}});
    }
    for(auto &g:groups){
        A a;
        for(auto p:g.path)a.append(xy(p));
        gs.append(J{{"model",g.model},{"mode",g.mode},{"path",a},{"angle",g.angle},{"scale",g.scale},
            {"spacing",g.spacing},{"density",g.density},{"slope",g.slope},{"variation",g.variation},
            {"offset",g.offset},{"seed",g.seed}});
    }
    for(auto s:strokes)ss.append(A{xy(s.p),s.radius,s.value,s.mode,s.mat});
    for(auto j:imports)ms.append(j);
    QByteArray png;
    QBuffer b(&png);b.open(QIODevice::WriteOnly);
    if(!height.isNull())check(height.save(&b,"PNG"),"Heightmap encoding failed");
    return QJsonDocument(J{{"cwmap",1},{"seed",seed},{"relief",relief},{"range",range},{"base",base},
        {"start",xy(start)},{"heading",heading},{"upper",upper},{"heightmap",QString::fromLatin1(png.toBase64())},
        {"profiles",ps},{"roads",rs},{"placements",gs},{"brushes",ss},{"models",ms}}).toJson(QJsonDocument::Compact);
}
Map Map::load(QByteArray bytes){
    J j=QJsonDocument::fromJson(bytes).object();
    check(j["cwmap"]==1,"Expected a CarWorld Studio map v1");
    Map m;
    m.seed=j["seed"].toInt();m.relief=val(j,"relief");m.range=val(j,"range");m.base=val(j,"base");
    m.start=pos(j["start"]);m.heading=val(j,"heading");m.upper=j["upper"].toBool();
    auto png=j["heightmap"].toString();
    if(!png.isEmpty())check(m.height.loadFromData(QByteArray::fromBase64(png.toLatin1()),"PNG"),"Invalid heightmap");
    for(auto v:j["models"].toArray()){decodeModel(v.toObject());m.imports<<v.toObject();}
    check(m.imports.size()<=6,"Atlas full");
    for(auto v:j["profiles"].toArray()){
        Profile p{v.toObject()["name"].toString(),{}};
        for(auto w:v.toObject()["strips"].toArray()){
            auto a=w.toArray();
            Strip s{float(a[0].toDouble()),float(a[1].toDouble()),float(a[2].toDouble()),a[3].toInt()};
            check(s.width>=.049 && s.width<=100 && s.mat>=0 && s.mat<materials.size(),"Invalid strip");
            p.strips<<s;
        }
        check(!p.strips.empty(),"Empty profile");m.profiles<<p;
    }
    check(!m.profiles.empty(),"Missing profiles");
    for(auto v:j["roads"].toArray()){
        Road r{v.toObject()["name"].toString(),{}};
        for(auto w:v.toObject()["nodes"].toArray()){
            auto a=w.toArray();
            Node n{pos(a[0]),float(a[1].toDouble()),a[2].toBool(),a[3].toBool(),float(a[4].toDouble()),float(a[5].toDouble()),a[6].toInt()};
            check(n.profile>=0 && n.profile<m.profiles.size() && n.width>0 && n.width<=10 && n.p.length()<1500,"Invalid road node");
            r.nodes<<n;
        }
        m.roads<<r;
    }
    for(auto v:j["brushes"].toArray()){
        auto a=v.toArray();
        Stroke s{pos(a[0]),float(a[1].toDouble()),float(a[2].toDouble()),a[3].toInt(),a[4].toInt()};
        check(s.radius>0 && s.radius<=500 && s.mat>=0 && s.mat<materials.size(),"Invalid brush");
        m.strokes<<s;
    }
    for(auto v:j["placements"].toArray()){
        J a=v.toObject();
        Group g;
        g.model=a["model"].toInt();g.mode=a["mode"].toInt();g.seed=a["seed"].toInt();
        g.angle=val(a,"angle");g.scale=val(a,"scale");g.spacing=val(a,"spacing");g.density=val(a,"density");
        g.slope=val(a,"slope");g.variation=val(a,"variation");g.offset=val(a,"offset");
        for(auto w:a["path"].toArray())g.path<<pos(w);
        check(g.model>=0 && g.model<objects.size()+m.imports.size() && g.spacing>=.5 && g.scale>0,"Invalid placement");
        m.groups<<g;
    }
    return m;
}


Map valley(bool empty){
    if(!empty)return Map::load(read(QString(STUDIO_ROOT)+"/pack/Valdora.cwmap"));
    Map m;
    m.profiles={{"County",{{1,-.03,3,Gravel},{8,0,0,Marked},{1,0,-3,Gravel}}},
        {"Pass",{{.65,-.0325,5,Earth},{6,0,0,Marked},{.65,0,-5,Earth}}},
        {"Village",{{1.8,.12,0,Brick},{.3,.12,-40,Concrete},{7,0,0,Marked},{.3,0,40,Concrete},{1.8,.12,0,Brick}}},
        {"Farm lane",{{.6,0,0,Earth},{5,0,0,Gravel},{.6,0,0,Earth}}},
        {"Apron",{{14,0,0,Concrete}}},{"Street",{{6,0,0,Asphalt}}}};
    return m;
}
}
