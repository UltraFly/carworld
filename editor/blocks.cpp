#include "world.h"
#include <map>
#include <array>
namespace World {
namespace {
struct Block {
    std::map<std::array<float,5>,int> lookup;
    QByteArray points,faces;
    int count=0;
    int index(Vertex v){
        std::array<float,5> key{v.p.x(),v.p.y(),v.p.z(),v.u,v.v};
        auto [it,newVertex]=lookup.emplace(key,int(lookup.size()));
        if(newVertex){
            for(float x:key){
                check(std::isfinite(x),"Non-finite mesh coordinate");
                points+=QByteArray::number(x,'g',9)+' ';
            }
            points.back()='\n';
        }
        return it->second;
    }
    QByteArray file()const{
        return QByteArray::number(int(lookup.size()))+" "+QByteArray::number(count)+"\n"+points+faces+"0 0 0\n0 1 0\n0 0 1\n";
    }
};
}
void Scene::write(const Map&m,QString dir,int tile)const{
    check(tile>=25 && tile<=4000,"Invalid tile size");
    check(!QFileInfo::exists(dir),"Choose a new export folder");
    auto parent=QFileInfo(dir).absoluteDir();
    check(parent.mkpath("."),"Cannot create parent folder");
    QTemporaryDir tmp(parent.filePath(".cwmap-XXXXXX"));
    check(tmp.isValid(),"Cannot stage export");
    QStorageInfo disk(tmp.path());
    auto size=land.verts.size()+props.verts.size()+deck.verts.size();
    check(!disk.isValid() || disk.bytesAvailable()>size*75+32*1024*1024,"Insufficient space to safely export");
    auto path=[&](QString f){return tmp.filePath(f);};
    QStringList names;
    V start=xyz(m.start,surface(m.start,m.upper));
    float angle=qDegreesToRadians(m.heading);
    P forward(sin(angle),cos(angle));
    for(auto mesh:{&deck,&land,&props}){
        QMap<QPair<int,int>,QVector<int>> tiles;
        for(int i=0;i<mesh->verts.size();i+=3){
            auto v=mesh->verts.data()+i;
            V p=(v[0].p+v[1].p+v[2].p)/3;
            QPair<int,int> key(qFloor((p.x()+1000)/tile),qFloor((p.y()+1000)/tile));
            tiles[key]<<i;
        }
        auto writeBlock=[&](QString name,const QVector<int>&indices){
            Block b;
            for(int i:indices){
                for(int j=0;j<3;j++){
                    Vertex v=mesh->verts[i+j];
                    V p=v.p-start;
                    v.p=V(dot(p.toVector2D(),right(forward)),dot(p.toVector2D(),forward),p.z());
                    b.faces+=QByteArray::number(b.index(v))+' ';
                }
                b.faces+="1\n";b.count++;
            }
            names<<name+".txt";
            // These files are already staged under a temporary directory.
            QFile file(path(names.last()));
            auto bytes=b.file();
            check(file.open(QIODevice::WriteOnly) && file.write(bytes)==bytes.size() && file.flush(),
                  "Cannot write "+names.last());
        };
        QString prefix=mesh==&deck?"deck":mesh==&land?"terrain":"objects";
        for(auto it=tiles.cbegin();it!=tiles.cend();it++){
            auto [x,y]=it.key();
            QString name=QString("%1_%2_%3").arg(prefix).arg(x).arg(y);
            // Dense junctions add many short edges. Keep distant triangles
            // out of the wheel search without subdividing open countryside.
            // Retain the whole-map setting for the benchmark control.
            if(mesh!=&land || tile<50 || tile>=2000 || it.value().size()<=1200){
                writeBlock(name,it.value());
                continue;
            }
            QVector<int> quadrants[4];
            for(int i:it.value()){
                auto v=mesh->verts.constData()+i;
                V p=(v[0].p+v[1].p+v[2].p)/3;
                int q=(p.x()+1000>=(x+.5f)*tile)+2*(p.y()+1000>=(y+.5f)*tile);
                quadrants[q]<<i;
            }
            for(int q=0;q<4;q++)
                if(!quadrants[q].empty())writeBlock(name+"_"+QString::number(q),quadrants[q]);
        }
    }
    check(atlas.save(path("CWRoad.png")),"Cannot write terrain atlas");
    skyMesh(0).write(path("Background.off"));
    save(path("landscape.txt"),QString::number(names.size()).toUtf8()+"\n"+names.join("\n").toUtf8()+"\n");
    check(QDir().rename(tmp.path(),dir),"Unable to publish export");
    tmp.setAutoRemove(false);
    qInfo()<<names.size()<<"blocks,"<<size/3<<"triangles,"<<instances<<"objects";
}
}
