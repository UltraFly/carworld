#include "world.h"
#include <QPainter>
#include <QPolygonF>
namespace World {
static QImage palette(){
    QStringList colors={"92a555","728b45","d4ad54","986d43","938875","ae9d85","c2b9a2","505355","505355",
        "bb8866","ae4926","f1d49f","386075","88949a","e64522","694225","285634","537425","244558","fff4d9","d79639","30738a","34333a","2961a4","958f80","798832"};
    QImage im(4096,256,QImage::Format_RGB32);im.fill(Qt::white);
    QRandomGenerator rng(2026);
    for(int k=0;k<colors.size();k++){
        QColor color("#"+colors[k]);
        for(int y=0;y<256;y++)for(int x=0;x<128;x++){
            int noise=rng.bounded(21)-10;
            if(k<6 || k==Pine || k==Leaf)noise=noise*2+5*sin(x*.13+y*.06)+3*sin(y*.28-x*.07);
            if(k==Wheat && x%6<2)noise-=16;
            if(k==Roof || k==Stone || k==Brick){
                int w=k==Roof?9:24,h=k==Stone?32:16;
                if((x+(y/h%2)*w/2)%w<2 || y%h<2)noise-=24;
            }
            if(k==Shutter && y%8<2)noise-=25;
            im.setPixelColor(k*128+x,y,color.lighter(100+noise));
        }
    }
    QPainter p(&im);
    for(int x:{6,118})p.fillRect(128*Marked+x,0,3,256,QColor("#fff6d8"));
    p.fillRect(128*Marked+62,48,4,103,QColor("#fff6d8"));
    for(int i:{Window,Glass}){
        p.fillRect(128*i+2,8,124,11,QColor("#35454e"));
        p.fillRect(128*i+8,124,112,7,QColor("#8c9fa2"));
        p.fillRect(128*i+61,0,6,256,QColor("#adc2bb"));
    }
    return im;
}
QImage atlas(const Map&m){
    static const QImage base=palette();
    QImage im=base;
    if(!m.imports.empty()){
        QPainter p(&im);p.setRenderHint(QPainter::SmoothPixmapTransform);
        for(int i=0;i<m.imports.size();i++)p.drawImage(QRect(128*(26+i),0,128,256),decodeModel(m.imports[i]).image);
    }
    return im;
}
// Local +Y is the depth of a building, front doors face south.
void place(Mesh &mesh,int model,P p,float z,float angle,float scale){
    float a=qDegreesToRadians(angle);
    V X(cos(a),sin(a),0),Y(-sin(a),cos(a),0);
    X*=scale;Y*=scale;
    V Z=up*scale,O=xyz(p,z);
    auto at=[&](float x,float y,float h){return O+X*x+Y*y+Z*h;};
    auto box=[&](float x,float y,float h,float w,float d,float height,int mat){
        mesh.box(at(x,y,h),X*w*.5,Y*d*.5,Z*height*.5,mat);
    };
    auto crown=[&](float r,float base,float top,int mat,int count=6){
        for(int i=0;i<count;i++){
            float a=6.2831853*i/count,b=6.2831853*(i+1)/count;
            mesh.tri({at(r*cos(a),r*sin(a),base),(mat+.1f)/16,.03f},
                     {at(0,0,top),(mat+.5f)/16,.95f},
                     {at(r*cos(b),r*sin(b),base),(mat+.9f)/16,.03f});
        }
    };
    auto wall=[&](float w,float h,float y,int mat){
        mesh.quad(at(-w,y,h),at(-w,y,h+2.6),at(w,y,h+2.6),at(w,y,h),mat);
    };
    int begin=mesh.verts.size();
    if(model<=3){
        bool shed=model==3;
        float w=shed?12:6,d=shed?8:4.7,h=model==1?4:6.5;
        box(0,0,h*.5-1.25,2*w,2*d,h+2.5,model==1?Ochre:Stucco);
        box(0,0,.2,2*w+.2,2*d+.2,1.3,Stone);
        if(shed){
            box(0,0,h,2*w+1,2*d+1,.65,Metal);
            for(int i:{-8,0,8})box(i,-d-.13,2.4,6,.22,4.8,Shutter);
            box(0,-d-.1,h-1,2*w+.3,.3,.5,Signal);
        }else{
            for(int k:{-1,1}){
                float edge=k*(w+.6);
                mesh.quad(at(edge,k*(d+.6),h),at(edge,0,h+2.7),at(-edge,0,h+2.7),at(-edge,k*(d+.6),h),Roof);
                mesh.tri({at(w*k,-d,h),.69,.2},{at(w*k,0,h+2.7),.71,.7},{at(w*k,d,h),.72,.2});
                for(float b=1.6;b<h;b+=3){
                    for(int i:{-4,4})box(i,k*(d+.09),b,1.75,.2,1.9,Window);
                    for(int i:{-2,2})box(k*(w+.07),i,b,.18,1.6,1.9,Window);
                }
            }
            wall(1.05,0,-d-.16,Bark);
            box(3,1,h+1.6,.9,.9,3.8,Brick);
            if(model==2){
                box(0,-4,8,4,4,18,White);
                for(int k:{-1,1}){
                    box(0,-4+k*2.02,14,1.5,.15,3,Dark);
                    box(k*2.02,-4,14,.15,1.5,3,Dark);
                }
                box(0,-4,17,4.6,4.6,.55,Ochre);
                O-=4*Y;crown(3.2,17,23,Roof,4);box(0,0,23,.18,.18,2,Metal);box(0,0,23.4,1.3,.18,.2,Metal);
            }
        }
    }else if(model==4){
        for(int k:{-6,6})box(0,k,2.6,.55,.55,5.6,Metal);
        box(0,0,5.4,11,19,.9,White);box(0,0,5.55,11.1,19.1,.42,Signal);
        box(0,0,5.85,11.15,19.15,.12,White);
        box(0,0,.13,1.5,15,.26,Concrete);
    }else if(model==5){
        box(0,0,1,.95,1.3,1.8,Signal);box(0,0,1.6,1.04,1.4,.75,White);
        box(0,0,1.68,1.1,1,.32,Dark);
    }else if(model==6 || model==10){
        box(0,0,1.9,.18,.18,4,Metal);
        if(model==6){box(0,0,3.6,.6,2.6,2,Signal);box(0,0,3.1,.64,2.7,.34,White);}
        else{box(0,0,2,2,.15,1.55,White);for(int k:{-1,1})
            mesh.box(at(0,0,2+k*.32),X*.45+Z*(k*.32),Y*.11,Z*.16,Signal);}
    }else if(model==7){
        box(0,0,3.5,.14,.14,7.6,Metal);box(0,-.8,7.25,.18,1.65,.18,Metal);box(0,-1.7,7.1,.55,1,.28,White);
    }else if(model==8 || model==9){
        int mat=model==8?Bark:Metal;
        box(0,0,.45,.17,.17,1.7,mat);box(0,0,.92,5.1,.14,.25,mat);
        if(model==8)box(0,0,.45,5.1,.12,.17,mat);
    }else if(model<=14){
        if(model!=14)box(0,0,1.4,.54,.54,4,Bark);
        if(model==11){crown(1.45,2,12,Pine);crown(1.45,2,.9,Pine);}
        if(model==12){crown(3.8,1.4,9,Pine);crown(2.8,4.2,12,Leaf);}
        if(model==13){
            crown(4,5.8,10,Olive,8);crown(4,5.8,2,Leaf,8);
            O+=X*2-Y*1.6;
            crown(2.9,5.3,8.2,Leaf);crown(2.9,5.3,2.4,Pine);
        }
        if(model==14){crown(3.5,.1,3,Rock,5);crown(3.5,.1,-1.5,Stone,5);}
    }else if(model==15){
        box(0,0,.7,1.8,4.3,.8,Blue);box(0,.35,1.33,1.64,2.7,.62,Glass);
        box(0,.35,1.67,1.72,2.8,.12,Blue);
        for(int k:{-1,1})for(int l:{-1,1})box(k*.8,l*1.36,.37,.35,.72,.74,Dark);
    }else if(model==16){
        for(int k:{-2,2})for(int l:{-2,2})box(k,l,6,.5,.5,14,Metal);
        box(0,0,14,6,6,5,White);box(0,0,15,6.1,6.1,1,Signal);crown(4.5,16.5,19,Metal,4);
    }else if(model==17)box(0,0,.65,2.6,1.4,1.5,Wheat);
    else box(0,0,.45,5.15,.55,2.3,Stone);
    for(int i=begin;i<mesh.verts.size();i++)mesh.verts[i].u*=.5f;
}
// Enclose the entire model, including roof overhangs and tree crowns, at any yaw.
static float clearanceRadius(int model){
    static const auto radii=[]{
        QVector<float> r(objects.size(),0);
        for(int id:{0,1,2,3,6,10,11,12,13,14,16,17}){
            Mesh prototype;
            place(prototype,id,P(),0,0,1);
            for(const auto &v:prototype.verts)
                r[id]=qMax(r[id],v.p.toVector2D().length());
        }
        r[7]=.1f; // Lamp arms can overhang the pavement.
        return r;
    }();
    return radii.value(model);
}
void populate(Scene&s,const Map&m,std::function<float(P)> distance){
    QVector<Mesh> imports;
    for(auto j:m.imports)imports<<decodeModel(j);
    for(auto &g:m.groups){
        if(g.path.empty())continue;
        QRandomGenerator rng(g.seed);
        auto add=[&](P p,float angle){
            if(qAbs(p.x())>1000 || qAbs(p.y())>1000)return;
            float z=s.surface(p);
            if(g.mode==2){
                if(distance(p)<5)return;
                float dx=s.surface(p+P(1,0))-z,dy=s.surface(p+P(0,1))-z;
                if(hypot(dx,dy)>g.slope)return;
            }
            float size=g.scale*(1+g.variation*(2*rng.generateDouble()-1));
            float radius=clearanceRadius(g.model);
            if(radius>0 && distance(p)<radius*size+.5f){
                if(g.mode!=2)qInfo()<<"Road clearance: skipped"<<objects[g.model]<<p;
                return;
            }
            int k=g.model-objects.size();
            check(s.props.verts.size()+(k>=0?imports[k].verts.size():1000)<2400000,"Too much scenery. Increase spacing");
            if(k<0)place(s.props,g.model,p,z+g.offset,angle,size);
            else{
                auto &mesh=imports[k];
                float a=qDegreesToRadians(angle);
                for(auto v:mesh.verts){
                    V q=v.p*size;
                    v.p=xyz(p,z+g.offset)+V(q.x()*cos(a)-q.y()*sin(a),q.x()*sin(a)+q.y()*cos(a),q.z());
                    v.u=(26+k+.02f+.96f*sat(v.u))/32;
                    s.props.verts<<v;
                }
            }
            s.instances++;
        };
        if(g.mode==0)add(g.path.first(),g.angle);
        else if(g.mode==1){
            auto path=spline(g.path,2);
            float next=0;
            for(int i=1;i<path.size();i++){
                P d=path[i]-path[i-1];
                float len=d.length();
                while(next<len){add(path[i-1]+d*(next/len),g.angle+qRadiansToDegrees(atan2(d.y(),d.x())));next+=g.spacing;}
                next-=len;
            }
        }else if(g.path.size()>=3){
            QPolygonF poly;
            for(auto p:g.path)poly<<p.toPointF();
            auto r=poly.boundingRect();
            check(r.width()*r.height()/g.spacing/g.spacing<250000,"Increase area spacing");
            for(double x=r.left();x<r.right();x+=g.spacing)for(double y=r.top();y<r.bottom();y+=g.spacing){
                if(rng.generateDouble()>g.density)continue;
                QPointF q(x+g.spacing*rng.generateDouble(),y+g.spacing*rng.generateDouble());
                if(poly.containsPoint(q,Qt::OddEvenFill))add(P(q),g.angle+360*rng.generateDouble());
            }
        }
    }
}
}
