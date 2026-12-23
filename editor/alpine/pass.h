// Switchback Pass uses the stock single-texture world block. Keep full-height
// material strips for distance-based wrapping and separate islands for props.
namespace alpine {
static QImage asset(const char *name) {
    QImage im(QStringLiteral(STUDIO_ROOT "/editor/alpine/") + name);
    check(!im.isNull(), QString("Missing Alpine material: ") + name);
    return im;
}

static QImage panorama() {
    auto sky = asset("valley.png").scaled(2048, 1024, Qt::IgnoreAspectRatio, Qt::SmoothTransformation);
    QImage im(4096, 1024, QImage::Format_RGB32);
    QPainter p(&im);
    p.drawImage(0, 0, sky);
    p.drawImage(2048, 0, sky.flipped(Qt::Horizontal));
    return im;
}

enum Material { Asphalt, Rock, Grass, Stone, Fir, Timber, Roof, Steel, Post, Arrow };
static const QRect tiles[] = {
    {0,0,1024,2048}, {1024,0,768,2048}, {1792,0,768,2048}, {2560,0,512,2048},
    {3072,0,512,1024}, {3072,1024,512,512}, {3072,1536,512,512},
    {3584,0,512,256}, {3584,256,512,256}, {3584,512,512,512}
};
static QImage materials() {
    QImage im(4096,2048,QImage::Format_RGB32);
    im.fill(0x546240);
    auto ground = asset("surfaces.png");
    auto detail = asset("details.png");
    QPainter p(&im);
    p.setRenderHint(QPainter::SmoothPixmapTransform);
    for (int k = Asphalt; k <= Stone; ++k) {
        auto tile = ground.copy(6 + k%2*627, 6 + k/2*627, 615,615);
        auto rect = tiles[k];
        rect.setHeight(k == Stone ? 512 : 1024);
        for (int y=0; y<2048; y+=rect.height()) {
            p.drawImage(rect.translated(0,y),tile);
            tile = tile.flipped(Qt::Vertical);
        }
    }
    p.fillRect(tiles[Asphalt], QColor(73,76,80,144));
    p.fillRect(tiles[Grass], QColor(107,117,63,70));
    // Weathered paint and static patches of shade in the road diffuse map.
    p.fillRect(25,0,15,2048,QColor(252,248,232,218));
    p.fillRect(984,0,15,2048,QColor(252,248,232,218));
    for (int y : {200,1224})
        p.fillRect(505,y,14,380,QColor(255,251,238,215));
    QRandomGenerator random(481);
    p.setPen(Qt::NoPen);
    for (int i=0; i<2700; ++i) {
        double x=random.generateDouble()*820;
        double y=530+sin(x*.012)*80+x*.68+random.generateDouble()*390;
        p.setBrush(QColor(13,25,48,random.bounded(12,44)));
        p.drawEllipse(QPointF(x,y), random.bounded(5,32),random.bounded(4,17));
    }
    p.drawImage(tiles[Fir],detail.copy(0,0,627,1254));
    p.drawImage(tiles[Timber],detail.copy(631,4,619,619));
    p.drawImage(tiles[Roof],detail.copy(631,631,619,619));
    p.setCompositionMode(QPainter::CompositionMode_Screen);
    p.fillRect(tiles[Timber], QColor(100,77,51,155));
    p.fillRect(tiles[Rock], QColor(99,89,82,106));
    p.setCompositionMode(QPainter::CompositionMode_SourceOver);
    QLinearGradient metal(0,0,0,256);
    metal.setColorAt(0,Qt::white);
    metal.setColorAt(.16,QColor("#b9c3cf"));
    metal.setColorAt(.48,QColor("#606973"));
    metal.setColorAt(.62,Qt::white);
    metal.setColorAt(1,QColor("#808992"));
    p.fillRect(tiles[Steel],metal);
    p.fillRect(tiles[Post],QColor("#abb1af"));
    p.fillRect(tiles[Arrow],QColor("#15181c"));
    p.setBrush(Qt::white);
    p.drawPolygon(QPolygon{{3930,530},{3754,530},{3608,768},{3754,1006},{3930,1006},{3784,768}});
    p.fillRect(3584,1024,512,1024,QColor("#9a9da0"));
    p.end();
    // Opaque branch cards: extend dark foliage into gaps along the cut edges.
    for (int y=0;y<1024;y++)
        for (int x=3072;x<3584;x++) {
            auto &pix = reinterpret_cast<QRgb*>(im.scanLine(y))[x];
            if (qBlue(pix)>136 && qRed(pix)>150)
                pix=qRgb(37,53+random.bounded(23),23);
        }
    return im;
}

static Vertex uv(V pos, Material mat, float x, float y) {
    QRect r=tiles[mat];
    return {pos, (r.x()+2+x*(r.width()-4))/4096.f,
            mat<=Stone ? y : (r.y()+2+y*(r.height()-4))/2048.f};
}
static void face(Mesh &m,V a,V b,V c,V d,Material mat,float start=1,float end=0) {
    auto l=uv(a,mat,0,start), h=uv(c,mat,1,end);
    m.tri(l,uv(b,mat,0,end),h);
    m.tri(l,h,uv(d,mat,1,start));
}
static void pine(Mesh &m,V base,float height,float angle) {
    // Two intersecting profiles with stepped boughs, no alpha test required.
    for (int plane=0;plane<2;plane++,angle+=M_PI/2) {
        V axis(cos(angle),sin(angle),0);
        if (axis.y() > axis.x()*.66f) axis = -axis;
        auto at=[&](float t,float w) {
            return uv(base+height*(up*(1-t)+axis*w*.5),Fir,.5+w,t);
        };
        auto left=at(0,-.005),right=at(0,.005);
        for (int j=1;j<=26;j++) {
            float t=j*.034f, w=.012f+t*(j%2 ? .42f : .50f)+.024f*sin(40*t+angle);
            auto a=at(t,-w),b=at(t,w);
            m.tri(a,left,right);
            m.tri(a,right,b);
            left=a;
            right=b;
        }
        m.tri(at(1,-.04),at(.85,-.04),at(.85,.04));
        m.tri(at(1,-.04),at(.85,.04),at(1,.04));
    }
}
static void chalet(Mesh &m,V o,V x) {
    x.setZ(0);
    x.normalize();
    V y=V::crossProduct(up,x);
    for (int i=0;i<4;i++) {
        V a=o-x*5-y*5,b=a+x*10;
        face(m,a-up*7,a,b,b-up*7,Stone,1,0);
        face(m,a,a+up*6,b+up*6,b,Timber);
        if (i%2==0) {
            m.tri(uv(a+up*6,Roof,0,1),uv(o-y*5+up*8.5,Roof,.5,0),uv(b+up*6,Roof,1,1));
            V ridge=o+up*8.5;
            face(m,ridge-x*6-y*6-up*3,ridge-y*6,ridge+y*6,ridge-x*6+y*6-up*3,Roof);
        }
        x=V::crossProduct(up,x);
        y=V::crossProduct(up,x);
    }
}

static Mesh build(const QVector<Sample> &rows) {
    Mesh m;
    static const auto atlas=materials();
    m.image=atlas;
    float length=rows.last().dist;
    float floor=-480;
    for (auto &row:rows)
        floor=std::min(floor,row.pos.z()-480);
    auto edge=[length](Sample row,int side,int band) {
        float t=row.dist==length ? 0 : row.dist;
        float wave=sin(.095*t)+.5*sin(.42*t)+.28*cos(1.43*t);
        float rise=std::clamp(std::min(t, 75-t)/12.f,0.f,1.f);
        float summit=4.2+1.1*wave+rise*1.6;
        float d[]={0,.75,1.35f+.2f*wave,4.6f+.8f*wave,9,16};
        float left[]={0,-.04,.42f+.18f*wave,summit,summit+1.2f,summit+4};
        float right[]={0,-.04,-.26,-2.4,-7,-13};
        return row.pos+row.right*(side*(row.half+d[band]))+up*(side<0?left[band]:right[band]);
    };
    // First-hit wheel contacts depend on the complete road preceding scenery.
    for (int i=1;i<rows.size();i++) {
        auto a=rows[i-1],b=rows[i];
        face(m,edge(a,-1,0),edge(b,-1,0),edge(b,1,0),edge(a,1,0),Asphalt,
             a.dist/length*round(length/18),b.dist/length*round(length/18));
    }
    QRandomGenerator rng(671), verge(194);
    for (int i=1;i<rows.size();i++) {
        auto a=rows[i-1],b=rows[i];
        for (int side:{-1,1}) {
            for (int j=0;j<5;j++) {
                int l=j+(side<0),r=j+(side>0);
                Material mat=side<0 && j==2 ? (a.dist>20 && a.dist<38 ? Stone:Rock):Grass;
                float scale=mat==Stone?14:mat==Rock?12:9;
                face(m,edge(a,side,l),edge(b,side,l),edge(b,side,r),edge(a,side,r),mat,
                     a.dist/scale,b.dist/scale);
            }
            V p=edge(a,side,5),q=edge(b,side,5);
            V u=p+a.right*side*15,v=q+b.right*side*15;
            u.setZ(floor);
            v.setZ(floor);
            if(side>0) face(m,p,q,v,u,Rock,a.dist/16,b.dist/16);
            else face(m,u,v,q,p,Rock,a.dist/16,b.dist/16);
        }
        // Broken rock along the toe of the cutting, with a different
        // silhouette and texture patch on each outcrop.
        if (verge.bounded(3) != 0) {
            V center=edge(a,-1,2)-up*.22;
            float radius=.35f+verge.generateDouble()*.93f;
            V peak=center+up*radius*1.35-a.right*.23;
            auto rim=[&](int k) {
                double angle=(k%7)*2*M_PI/7;
                float r=radius*(.91f+.1f*sin(3*angle));
                return uv(center+V(.62*cos(angle)*r,sin(angle)*r,-.32),
                          Rock,.5+.42*cos(angle),.5+.23*sin(angle));
            };
            for(int j=0;j<7;j++)
                m.tri(rim(j+1),rim(j),uv(peak,Rock,.5,.5));
        }
        // Corrugated beam, support posts and chevrons along the drop.
        V p=edge(a,1,1),q=edge(b,1,1);
        V x=a.right, y=V::crossProduct(up,x);
        face(m,p+up*.48,p+up*.82,q+up*.82,q+up*.48,Steel);
        face(m,p+up*.82,q+up*.82,q+up*.82+b.right*.12,p+up*.82+x*.12,Post);
        auto post=[&](V o,float h) {
            for (V axis : {x,y})
                face(m,o-axis*.067,o-axis*.067+up*h,o+axis*.067+up*h,o+axis*.067,Post);
        };
        post(p+x*.09,.8);
        if ((i%3==0 && V::dotProduct(b.right-a.right,y)>.025) || i==6 || i==10) {
            V o=p+x*.24;
            post(o,2);
            o-=y*.07;
            face(m,o-x*.5+up*1.2,o-x*.5+up*2.2,o+x*.5+up*2.2,o+x*.5+up*1.2,Arrow);
        }
        if (a.dist<29 && b.dist>=29)
            chalet(m,edge(a,-1,4)+up*1.2,x*.94+y*.34);
        if (a.dist>1 && a.dist<16)
            pine(m,edge(a,-1,4)-up*.8,10+i,1.3f*i);
        if ((a.dist<16 || a.dist>39) && rng.bounded(4)!=0)
            pine(m,edge(a,-1,rng.bounded(3,6))-up*.65,rng.bounded(7,16),rng.generateDouble());
        if (rng.bounded(4)==0)
            pine(m,edge(a,1,5)-up*.5,rng.bounded(9,20),rng.generateDouble());
    }
    V base=up*floor;
    float extent=length*.5f+60;
    face(m,base+V(-extent,-extent,0),base+V(-extent,extent,0),
         base+V(extent,extent,0),base+V(extent,-extent,0),Grass,0,120);
    return m;
}
} // namespace alpine
