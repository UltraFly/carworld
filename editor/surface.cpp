#include "world.h"
#include <array>
namespace World {
Ground::Ground(const Map &m):z(N*N),paint(N*N,0){
    QImage im=m.height.isNull()?QImage():m.height.convertToFormat(QImage::Format_Grayscale16).scaled(N,N,Qt::IgnoreAspectRatio,Qt::SmoothTransformation);
    const float phase=(m.seed-41)*.37f;
    float wave[N],ridge[N],flow[N];
    for(int i=0;i<N;i++){
        float x=i-1000;
        wave[i]=sin(x*.012+phase);
        ridge[i]=sin(x*.027-phase);
        flow[i]=cos(x*.006+phase);
    }
    for(int j=0;j<N;j++){
        auto row=im.isNull()?nullptr:reinterpret_cast<const quint16*>(im.constScanLine(N-j-1));
        for(int i=0;i<N;i++){
            int k=j*N+i;
            float x=i-1000,y=j-1000;
            float mountains=ease((-x-355)/600)+ease((y-500)/620)+.65*ease((x-550)/550)+.5*ease((-y-500)/500);
            float valley=ease((std::max(fabsf(x),fabsf(y))-125)/320);
            float h=valley*(8+5*wave[i]*flow[j]+3*wave[j]+2*ridge[i]*ridge[j])
                + mountains*(102+18*wave[i]+20*flow[j]+5*ridge[i]*wave[j]);
            z[k]=m.base+(row?row[i]*m.range/65535.f:0)+h*m.relief;
            // Align field boundaries to the 31.25 m base grid.
            int field=i/125, rowId=j*4/375;
            paint[k]=mountains>.68?Rock:mountains>.13?Pasture:
                ((field+3*rowId+m.seed)%5==0?Wheat:(field+rowId)%2);
        }
    }
    for(auto s:m.strokes){
        int cx=qRound(s.p.x())+1000,cy=qRound(s.p.y())+1000,r=ceil(s.radius);
        QVector<float> before;
        if(s.mode==2)before=z;
        for(int y=qMax(0,cy-r);y<=qMin(N-1,cy+r);y++)
            for(int x=qMax(0,cx-r);x<=qMin(N-1,cx+r);x++){
                int k=y*N+x;
                float d=(P(x-1000,y-1000)-s.p).length()/s.radius;
                if(d>1)continue;
                float t=ease((1-d)*1.6f);
                if(s.mode==0)z[k]+=s.value*t;
                if(s.mode==1)z[k]=mix(z[k],s.value,t);
                if(s.mode==2){
                    float avg=0;
                    for(int a:{-3,0,3})for(int b:{-3,0,3})
                        avg+=before[qBound(0,y+a,N-1)*N+qBound(0,x+b,N-1)];
                    z[k]=mix(z[k],avg/9,t);
                }
                if(s.mode==3)paint[k]=s.mat;
            }
    }
}
float Ground::at(P p)const{
    float x=qBound(0.f,p.x()+1000,2000.f),y=qBound(0.f,p.y()+1000,2000.f);
    int i=qMin(1999,int(x)),j=qMin(1999,int(y)),k=i+N*j;
    return mix(mix(z[k],z[k+1],x-i),mix(z[k+N],z[k+N+1],x-i),y-j);
}
static P curve(const QVector<P>&pts,int i,float t){
    P a=pts[i],b=pts[i+1];
    P u=(b-pts[qMax(0,i-1)])*.5f,v=(pts[qMin(int(pts.size()-1),i+2)]-a)*.5f;
    return a+(b-a)*ease(t)+t*(1-t)*((1-t)*u-t*v);
}
QVector<P> spline(QVector<P> pts,float step){
    QVector<P> path;
    for(int i=0;i+1<pts.size();i++){
        int n=qMax(1,int(ceil((pts[i]-pts[i+1]).length()/step)));
        for(int k=0;k<n;k++)path<<curve(pts,i,float(k)/n);
    }
    if(!pts.empty())path<<pts.last();
    return path;
}
namespace {
// Distance coordinates for nested strip boundaries. Each cut uses the same
// two endpoint samples on both sides of a mesh edge, including tile seams.
constexpr int Bands=16;
struct Section {
    float half=0,bank=0,z=0;
    int core=0,n=0;
    std::array<Strip,Bands> s;
    float boundary(bool left,int b)const{
        float d=0;
        if(left)for(int i=0;i<qMax(0,core-b);i++)d+=s[i].width;
        else for(int i=n-1;i>core+b;i--)d+=s[i].width;
        return half-d;
    }
    int material(bool left,int band)const{
        int i=core+(left?-band:band);
        return (i<0 || i>=n)?-1:s[i].mat;
    }
    float level(float lateral)const{
        float x=qBound(-half,lateral,half);
        float h=z+bank*x*.01f;
        x+=half;
        for(int i=0;i<n;i++){
            if(x<=s[i].width || i==n-1)return h+s[i].height+x*s[i].slope*.01f;
            x-=s[i].width;
        }
        return h;
    }
};
Section section(const Map&m,Node a,Node b,float t,float z){
    Section c;
    auto &l=m.profiles[a.profile].strips,&r=m.profiles[b.profile].strips;
    float f=ease(t);
    c.z=z;c.bank=mix(a.bank,b.bank,f);
    c.n=qMax(l.size(),r.size());
    check(c.n<=Bands,"Maximum 16 strips per profile");
    auto widest=[](const QVector<Strip>&v){
        return int(std::max_element(v.begin(),v.end(),[](Strip a,Strip b){return a.width<b.width;})-v.begin());
    };
    int left=widest(l),right=widest(r);
    c.core=qMax(left,right);
    c.n=c.core+qMax(int(l.size())-left,int(r.size())-right);
    check(c.n<=Bands,"Transition exceeds 16 strips");
    for(int i=0;i<c.n;i++){
        int ia=i+left-c.core,ib=i+right-c.core;
        Strip a1=l.value(ia,{0,0,0,-1}),b1=r.value(ib,{0,0,0,-1});
        c.s[i]={mix(a1.width,b1.width,f)*mix(a.width,b.width,f),mix(a1.height,b1.height,f),
                mix(a1.slope,b1.slope,f),a1.mat<0 || (b1.mat>=0 && f>.5f)?b1.mat:a1.mat};
        c.half+=c.s[i].width*.5f;
    }
    return c;
}
struct Segment {
    P a,d;
    float len,start,z1,z2;
    int road;
    Section cross;
    bool bridge;
    float paintStart=0,paintEnd=0;
};
struct Hit {
    const Segment *seg=nullptr;
    float d=1e5,x=0,y=0,z=0;
    float edge(int band)const{
        return seg?d+seg->cross.half-seg->cross.boundary(x<0,band):1e5;
    }
};
struct Sample {
    Hit first,other;
    float z;
    float edge(int b)const{
        float a=first.edge(b),c=other.edge(b);
        float f=sat(1-std::abs(a-c)/10);
        return qMin(a,c)-2.5f*f*f;
    }
};
// Plane through the end of a bridge, positive towards the span.
struct Abutment {
    P origin, inward;
    float halfWidth, elevation, grade;
    int road;
    float distance(P p) const { return dot(p-origin,inward); }
};
struct Network {
    QVector<Abutment> ends;
    QVector<Segment> segs;
    QVector<QVector<int>> cells=QVector<QVector<int>>(64*64);
    int bands=1;
    static int cell(float x){return qBound(0,int((x+1000)*.032f),63);}
    Network(const Map &m,const Ground&g){
        int id=0;
        for(auto &r:m.roads){
            QVector<P> pts;
            for(auto n:r.nodes)pts<<n.p;
            float dist=0;
            for(int i=0;i+1<pts.size();i++){
                Node a=r.nodes[i],b=r.nodes[i+1];
                int n=qMax(1,int(ceil((a.p-b.p).length()/5)));
                float za=a.fixed?a.z:g.at(a.p),zb=b.fixed?b.z:g.at(b.p);
                auto level=[&](P p,float t){
                    if(a.bridge || (a.fixed && b.fixed))return mix(za,zb,t);
                    return g.at(p)+mix(za-g.at(a.p),zb-g.at(b.p),ease(t));
                };
                for(int k=0;k<n;k++){
                    float t=float(k)/n,u=float(k+1)/n;
                    P p=curve(pts,i,t),q=curve(pts,i,u);
                    float len=(q-p).length();
                    if(len<.001)continue;
                    Section c=section(m,a,b,(u+t)*.5,0);
                    bands=qMax(bands,qMax(c.core+1,c.n-c.core));
                    int idx=segs.size();
                    segs<<Segment{p,(q-p)/len,len,dist,level(p,t),level(q,u),id,c,a.bridge};
                    dist+=len;
                    float pad=45+c.half;
                    for(int y=cell(qMin(p.y(),q.y())-pad);y<=cell(qMax(p.y(),q.y())+pad);y++)
                        for(int x=cell(qMin(p.x(),q.x())-pad);x<=cell(qMax(p.x(),q.x())+pad);x++)
                            cells[x+y*64]<<idx;
                }
            }
            id++;
        }
        for(int i=0;i<segs.size();i++){
            const auto &e=segs[i];
            if(!e.bridge)continue;
            for(int side:{-1,1}){
                int j=i+side;
                if(j<0 || j>=segs.size() || segs[j].road!=e.road || segs[j].bridge)continue;
                bool first=side<0;
                ends<<Abutment{first?e.a:e.a+e.len*e.d,-side*e.d,e.cross.half,
                                first?e.z1:e.z2,side*(e.z1-e.z2)/e.len,e.road};
            }
        }
        // Stop paint at one station across the entire approach, independent
        // of the terrain triangulation or which side of the road is sampled.
        for(auto &seg:segs){
            if(seg.bridge)continue;
            auto clearance=[&](P p){
                auto s=sample(p,0);
                Hit crossing=s.first.seg && s.first.seg->road!=seg.road?s.first:s.other;
                return qMin(16.f,crossing.edge(0))-7.f;
            };
            seg.paintStart=clearance(seg.a);
            seg.paintEnd=clearance(seg.a+seg.len*seg.d);
        }
    }
    Sample sample(P p,float ground,bool includeBridge=false)const{
        Sample s{};
        s.z=ground;
        auto &a=s.first,&b=s.other;
        for(int i:cells[cell(p.x())+64*cell(p.y())]){
            auto &seg=segs[i];
            if(seg.bridge && !includeBridge)continue;
            P delta=p-seg.a;
            float y=qBound(0.f,dot(delta,seg.d),seg.len);
            float d=(delta-y*seg.d).length()-seg.cross.half;
            if(d>=b.d)continue;
            float x=dot(delta,right(seg.d));
            Hit h{&seg,d,x,y,mix(seg.z1,seg.z2,y/seg.len)};
            bool same=a.seg && a.seg->road==seg.road && std::abs(a.seg->start-seg.start)<45;
            if(d<a.d){if(!same)b=a;a=h;}
            else if(!same)b=h;
        }
        if(a.seg){
            // The profile follows the rounded pavement boundary. Extending
            // the original kerb through the fillet creates a ridge in the lane.
            float edge=s.edge(0);
            auto grade=[edge](Hit h){
                if(!h.seg)return 0.f;
                const auto &profile=h.seg->cross;
                float limit=profile.boundary(h.x<0,0)+qMax(-.001f,edge);
                float x=std::copysign(qMin(std::abs(h.x),qMax(0.f,limit)),h.x);
                return h.z+profile.level(x);
            };
            float road=mix(grade(a),grade(b),.5*ease(1-(b.d-a.d)/10));
            s.z=mix(road,ground,ease((s.edge(bands)-.25f)/22));
        }
        return s;
    }
};
struct Cut {
    P p;
    float z;
    std::array<float,Bands> edge;
    // Positive on marked approaches and on the asphalt side of a joint.
    float paint=0, paving=0;
};
static bool paved(const Hit &h){
    if(!h.seg)return false;
    int m=h.seg->cross.material(h.x<0,0);
    return m==Marked || m==Asphalt;
}
static void finish(Cut &v,const Sample &s){
    v.z=s.z;
    auto h=s.first;
    if(!h.seg || s.edge(0)>.015f)return;
    auto &e=*h.seg;
    v.paint=mix(e.paintStart,e.paintEnd,h.y/e.len);
    // Clip the end of a driveway to the adjoining forecourt or gravel
    // profile. The joint follows that boundary across the entire pavement.
    auto other=s.other;
    if(!paved(h))std::swap(h,other);
    v.paving=other.seg && !paved(other)?other.edge(0)-.2f:20.f;
    if(!paved(h))v.paving=-20;
    else if(other.seg && !paved(other))v.paving=qMin(v.paving,5.f-h.edge(0));
    if(std::abs(v.paving)<.01f)v.paving=0;
    if(std::abs(v.paint)<.01f)v.paint=0;
}
constexpr float step=2000.f/1024;
P at(int x,int y){return P(x*step-1000,y*step-1000);}
struct Builder {
    Scene &out;
    const Network &net;
    const Ground &ground;
    struct Cell{int x,y,w;};
    QVector<Cell> leaves;
    QBitArray corners=QBitArray(1025*1025);
    QHash<int,Cut> cache;
    int soil=0;
    // Small brush strokes must survive even when no coarse vertex lies
    // inside the circle. Mark the containing quad and its ancestors.
    QSet<int> detail;
    void mark(const QVector<Stroke>&strokes){
        for(auto stroke:strokes){
            int x=qBound(0,qRound((stroke.p.x()+1000)/step),1023);
            int y=qBound(0,qRound((stroke.p.y()+1000)/step),1023);
            for(int w=16;w>=2 && w*step>stroke.radius*.28f;w/=2){
                int r=qMin(5,1+int(stroke.radius/(step*w)));
                for(int i=qMax(0,x/w-r);i<=qMin(1023/w,x/w+r);i++)
                    for(int j=qMax(0,y/w-r);j<=qMin(1023/w,y/w+r);j++)
                        detail.insert(w*1048576+j*1024+i);
            }
        }
    }
    Cut sampleVertex(P p){
        Cut v{};
        v.p=p;
        auto s=net.sample(p,ground.at(p));
        finish(v,s);
        for(int b=0;b<net.bands;b++){
            float d=s.edge(b);
            v.edge[b]=std::abs(d)<.009f?0.f:d;
        }
        return v;
    }
    Cut vertex(int x,int y){
        int key=x+y*1025;
        auto it=cache.constFind(key);
        if(it!=cache.cend())return *it;
        Cut v=sampleVertex(at(x,y));
        cache.insert(key,v);
        return v;
    }
    void split(int x,int y,int w){
        int h=w/2;
        P p=at(x+h,y+h);
        float z=ground.at(p);
        auto s=net.sample(p,z,true);
        float d=s.first.d;
        bool refine=w>16 || detail.contains(w*1048576+y/w*1024+x/w) || (w>8 && d<w*step*.72+10) || (w>2 && d<w*step*.72+.8);
        // Extra samples resolve the fillet where two road envelopes meet.
        if(w==2 && d<4 && s.other.d<11)refine=true;
        if(w==2 && s.first.seg && d<4 && s.first.seg->cross.s[s.first.seg->cross.core].width<4)refine=true;
        if(w>2 && !refine){
            float avg=0;
            for(int i:{x,x+w})for(int j:{y,y+w})avg+=ground.at(at(i,j))*.25;
            refine=std::abs(avg-z)>.8;
        }
        if(refine && w>1){
            for(int i:{x,x+h})for(int j:{y,y+h})split(i,j,h);
        }else{
            leaves<<Cell{x,y,w};
            for(int i:{x,x+w})for(int j:{y,y+w})corners.setBit(i+1025*j);
        }
    }
    Cut between(Cut a,Cut b,int band){
        // Canonical inside-to-outside order gives identical shared vertices.
        if(a.edge[band]>=0)std::swap(a,b);
        if(b.edge[band]==0)return b;
        // Interpolating |lateral distance| across a centreline cuts straight
        // through a lane. Locate the actual zero on the edge instead.
        Cut c{};
        Sample s{};
        for(int iter=0;iter<9;iter++){
            float t=a.edge[band]/(a.edge[band]-b.edge[band]);
            if(iter>1)t=qBound(.15f,t,.85f);
            c.p=a.p+t*(b.p-a.p);
            s=net.sample(c.p,ground.at(c.p));
            float d=s.edge(band);
            if(std::abs(d)<.00025f)break;
            Cut &side=d<0?a:b;
            side.p=c.p;
            side.edge[band]=d;
        }
        finish(c,s);
        for(int i=band;i<net.bands;i++)
            c.edge[i]=qMin(0.f,s.edge(i)-s.edge(band));
        return c;
    }
    void emitPatch(const QVector<Cut>&poly,int band,bool paint,bool asphalt){
        if(poly.size()<3)return;
        P center;
        for(auto &v:poly)center+=v.p;
        center/=poly.size();
        auto s=net.sample(center,0);
        auto h=s.first;
        if(band==0 && paved(h)!=asphalt && s.other.seg && paved(s.other)==asphalt)h=s.other;
        int mat=band<net.bands && h.seg?h.seg->cross.material(h.x<0,band):-1;
        // A bridge approach ends at its straight cross-section. The
        // rounded cap used for free road ends must never cover the deck.

        for(const auto &end:net.ends){
            if(!h.seg || h.seg->road!=end.road)continue;
            float along=end.distance(center);
            if(along>0 && along<end.halfWidth+8 &&
               std::abs(dot(center-end.origin,right(end.inward)))<end.halfWidth+6){

                mat=soil;
                break;
            }
        }
        if(mat<0)mat=soil;
        if(mat==Marked && (!h.seg || band==net.bands || !paint))mat=Asphalt;
        auto uv=[&](const Cut &v){
            float u=(v.p.x()+1000)/31.25f-std::floor((center.x()+1000)/31.25f);
            float t=v.p.y()/23;
            if(mat==Marked){
                // Use the vertex's own station on the curve. Projecting
                // every face onto a different tangent breaks the stripes.
                auto at=net.sample(v.p,0).first;
                if(!at.seg || at.seg->road!=h.seg->road)at=h;
                auto &e=*at.seg;
                auto &c=e.cross;
                int index=c.core+(h.x<0?-band:band);
                if(index>=0 && index<c.n){
                    float left=-c.half;
                    for(int i=0;i<index;i++)left+=c.s[i].width;
                    u=(dot(v.p-e.a,right(e.d))-left)/qMax(.01f,c.s[index].width);
                }
                t=(e.start+at.y)/10;
            }
            float z=v.z;
            for(const auto &end:net.ends){
                float along=end.distance(v.p);
                if(along<=.0001f || along>=end.halfWidth+12)continue;
                float side=std::abs(dot(v.p-end.origin,right(end.inward)));
                if(side>=end.halfWidth+5)continue;
                auto near=net.sample(v.p,0).first;
                if(!near.seg || near.seg->road!=end.road)continue;
                float weight=ease((end.halfWidth+5-side)/4)*ease((end.halfWidth+12-along)/6);
                float ceiling=end.elevation+along*end.grade-.55f*along;
                z=mix(z,qMin(z,ceiling),weight);
            }
            return Vertex{xyz(v.p,z),(mat+.02f+.96f*sat(u))/32,t};
        };
        Vertex a=uv(poly.first()),b=uv(poly[1]);
        for(int i=2;i<poly.size();i++){
            Vertex c=uv(poly[i]);
            if(dot(poly[i-1].p-poly[0].p,right(poly[i].p-poly[0].p))<0)out.land.tri(a,b,c);
            b=c;
        }
    }
    // Split both sides of each material seam, including adjoining shoulders
    // and ground. No extra paint faces or T-junctions are introduced.
    void patch(const QVector<Cut>&poly,int band,int pass=0,bool paint=false){
        if(poly.size()<3)return;
        auto field=pass?&Cut::paving:&Cut::paint;
        bool neg=false,pos=false;
        for(auto &v:poly){
            neg|=v.*field<0;
            pos|=v.*field>0;
        }
        auto send=[&](const QVector<Cut>&part,bool positive){
            if(pass==0)patch(part,band,1,positive);
            else emitPatch(part,band,paint,positive);
        };
        if(!neg || !pos){send(poly,pos);return;}
        // A saddle can give a quad four crossings. Split the quad before
        // clipping so each half has at most one segment of the isoline.
        if(poly.size()>3){
            for(int i=1;i+1<poly.size();i++)
                patch({poly[0],poly[i],poly[i+1]},band,pass,paint);
            return;
        }
        QVector<Cut> left,right;
        auto prev=poly.last();
        for(auto &v:poly){
            if((prev.*field)*(v.*field)<0){
                const auto &a=prev.*field<0?prev:v;
                const auto &b=prev.*field<0?v:prev;
                float t=(a.*field)/((a.*field)-(b.*field));
                Cut x{};
                x.p=a.p+t*(b.p-a.p);
                x.z=mix(a.z,b.z,t);
                x.paving=mix(a.paving,b.paving,t);
                x.*field=0;
                left<<x;right<<x;
            }
            if(v.*field<=0)left<<v;
            if(v.*field>=0)right<<v;
            prev=v;
        }
        send(left,false);send(right,true);
    }
    void triangle(Cut a,Cut b,Cut c,int start=0){
        // Split the terrain before clipping profile bands. Re-evaluating the
        // profile on the cut keeps the stripes and verge straight to the seam.
        for(int i=start;i<net.ends.size();i++){
            const auto &end=net.ends[i];
            auto distance=[&](P p){
                float r=end.halfWidth+9;
                if((p-end.origin).lengthSquared()>r*r)return 0.f;
                float d=end.distance(p);
                return std::abs(d)<.0001f?0.f:d;
            };
            float x=distance(a.p),y=distance(b.p),z=distance(c.p);
            if(qMin(x,qMin(y,z))>=0 || qMax(x,qMax(y,z))<=0)continue;
            QVector<Cut> approach,span;
            Cut prev=c;
            float prior=z;
            for(auto &v:{a,b,c}){
                float d=distance(v.p);
                if(prior*d<0){
                    P left=prior<0?prev.p:v.p, right=prior<0?v.p:prev.p;
                    float l=end.distance(left),r=end.distance(right);
                    Cut cut=sampleVertex(left+(right-left)*(l/(l-r)));
                    approach<<cut;
                    span<<cut;
                }
                if(d<=0)approach<<v;
                if(d>=0)span<<v;
                prior=d;
                prev=v;
            }
            for(auto part:{&approach,&span})
                for(int j=2;j<part->size();j++)
                    triangle(part->first(),part->at(j-1),part->at(j),i+1);
            return;
        }
        QVector<Cut> rest{a,b,c},inside,outside;
        for(int i=0;i<net.bands && rest.size()>=3;i++){
            bool negative=false,positive=false;
            for(const auto &v:std::as_const(rest)){
                negative|=v.edge[i]<0;
                positive|=v.edge[i]>0;
            }
            if(!negative)continue;
            if(!positive){patch(rest,i);return;}
            inside.clear();outside.clear();
            // A strip can taper to zero right at a junction. Assign a
            // coincident run of edges to the outside only, otherwise both
            // fans would fill the same wedge between the two profiles.
            auto prev=rest.last();
            for(auto &v:std::as_const(rest)){
                bool wasInside=prev.edge[i]<0, isInside=v.edge[i]<0;
                if(wasInside!=isInside){
                    auto x=between(prev,v,i);
                    inside<<x;
                    if(prev.edge[i]!=0 && v.edge[i]!=0)outside<<x;
                }
                (isInside?inside:outside)<<v;
                prev=v;
            }
            patch(inside,i);
            rest.swap(outside);
        }
        patch(rest,net.bands);
    }
    void build(){
        split(0,0,1024);
        for(auto [x,y,w]:leaves){
            soil=ground.paint[ground.index(at(x,y)+P(w*step*.5,w*step*.5))];
            QVector<Cut> ring;
            auto add=[&](int i,int j){if(corners.testBit(i+1025*j))ring<<vertex(i,j);};
            for(int i=0;i<w;i++)add(x,y+i);
            for(int i=0;i<w;i++)add(x+i,y+w);
            for(int i=0;i<w;i++)add(x+w,y+w-i);
            for(int i=0;i<w;i++)add(x+w-i,y);
            if(ring.size()==4){
                triangle(ring[0],ring[1],ring[2]);triangle(ring[0],ring[2],ring[3]);
            }else{
                Cut mid=vertex(x+w/2,y+w/2);
                for(int i=0;i<ring.size();i++)triangle(mid,ring[i],ring[(i+1)%ring.size()]);
            }
        }
    }
};
}
static int bucket(P p){
    return qBound(0,int((p.x()+1000)/25),79)+80*qBound(0,int((p.y()+1000)/25),79);
}
float Scene::surface(P p,bool upper)const{
    auto height=[&](const Mesh&m,int i,float &z){
        V a=m.verts[i].p,b=m.verts[i+1].p,c=m.verts[i+2].p;
        P v=(b-a).toVector2D(),w=(c-a).toVector2D(),r=p-a.toVector2D();
        float det=dot(v,right(w));
        if(std::abs(det)<1e-10)return false;
        float u=dot(r,right(w))/det,t=dot(v,right(r))/det;
        if(u<-.00001 || t<-.00001 || t+u>1.00001)return false;
        z=a.z()+(b.z()-a.z())*u+(c.z()-a.z())*t;
        return true;
    };
    float z=0;
    if(upper)for(int i=0;i<deck.verts.size();i+=3)if(height(deck,i,z))return z;
    for(int i:buckets[bucket(p)])if(height(land,i,z))return z;
    return 0;
}
static void bridges(Scene &s,const Network &net){
    QVector<Vertex> previous;
    float pier=0;
    for(int i=0;i<net.segs.size();i++){
        auto &e=net.segs[i];
        if(!e.bridge){previous.clear();pier=0;continue;}
        bool end=i+1==net.segs.size() || !net.segs[i+1].bridge || net.segs[i+1].road!=e.road;
        auto row=[&](bool last,bool seam){
            P p=e.a+(last?e.len*e.d:P());
            QVector<Vertex> vertices;
            float x=-e.cross.half;
            for(int j=0;j<e.cross.n;j++){
                auto strip=e.cross.s[j];
                for(int k:{0,1}){
                    P q=p+right(e.d)*x;
                    float z=(last?e.z2:e.z1)+e.cross.level(x);
                    if(seam)z=s.surface(q);
                    vertices<<Vertex{xyz(q,z),(strip.mat+.02f+.96f*k)/32,(e.start+(last?e.len:0))/10};
                    if(!k)x+=strip.width;
                }
            }
            return vertices;
        };
        auto a=previous.isEmpty()?row(false,true):previous;
        auto b=row(true,end);
        if(a.size()!=b.size())a=row(false,false);
        for(int j=0;j<a.size();j+=2){
            s.deck.tri(a[j],b[j],b[j+1]);s.deck.tri(a[j],b[j+1],a[j+1]);
        }
        for(int k:{0,int(a.size()-1)}){
            V x=a[k].p,y=b[k].p;
            for(float h:{.45f,.85f})s.props.box((x+y)*.5+up*h,(x-y)*.51,xyz(right(e.d))*.09,up*.07,Metal);
            s.props.box(x+up*.45,xyz(e.d)*.09,xyz(right(e.d))*.09,up*.47,Metal);
            s.props.quad(x,y,y-up*.65,x-up*.65,Concrete);
        }
        pier+=e.len;
        P p=e.a+e.d*e.len;
        float z=s.surface(p);
        if(pier>=23 && e.z2-z>2 && net.sample(p,z).first.d>4){
            s.props.box(xyz(p,(e.z2+z)*.5-.55),xyz(e.d)*.85,xyz(right(e.d))*1.6,up*((e.z2-z)*.5),Concrete);
            s.props.box(xyz(p,e.z2-.92),xyz(e.d)*1.3,xyz(right(e.d))*(e.cross.half-.25),up*.4,Concrete);
            pier=0;
        }
        previous=end?QVector<Vertex>():b;
    }
}
Scene generate(const Map&m){
    Ground ground(m);
    Network net(m,ground);
    Scene s;
    Builder builder{s,net,ground,{},QBitArray(1025*1025),{},0,{}};
    builder.mark(m.strokes);
    builder.build();
    s.buckets.resize(6400);
    for(int i=0;i<s.land.verts.size();i+=3){
        P lo(1001,1001),hi=-lo;
        for(int j=0;j<3;j++)for(int k=0;k<2;k++){
            float v=s.land.verts[i+j].p[k];
            lo[k]=qMin(lo[k],v);hi[k]=qMax(hi[k],v);
        }
        for(int y=bucket(lo)/80;y<=bucket(hi)/80;y++)
            for(int x=bucket(lo)%80;x<=bucket(hi)%80;x++)s.buckets[y*80+x]<<i;
    }
    bridges(s,net);
    s.atlas=atlas(m);
    populate(s,m,[&](P p){return net.sample(p,0,true).edge(net.bands);});
    return s;
}
}
