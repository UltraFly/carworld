#include "mapview.h"
namespace World {
void Canvas::rebuild(){
    scene=generate(map);
    colors.clear();
    for(auto mesh:{&scene.land,&scene.deck,&scene.props}){
        auto v=mesh->verts.constData();
        for(int i=0;i<mesh->verts.size();i+=3){
            V n=V::normal(v[i].p,v[i+2].p,v[i+1].p);
            if(n.z()<0 && mesh!=&scene.props)n=-n;
            int c=qBound(100,int(179+65*n.z()-42*n.y()-34*n.x()),255);
            for(int j=0;j<3;j++)colors<<quint32(0xff000000|c*0x010101);
        }
    }
    refresh=true;update();
}
void Canvas::paintGL(){
    glClearColor(.55,.73,.85,1);
    if(top)glClearColor(.1,.14,.17,1);
    glClear(GL_COLOR_BUFFER_BIT|GL_DEPTH_BUFFER_BIT);
    glEnable(GL_DEPTH_TEST);
    glDisable(GL_CULL_FACE);glDisable(GL_LIGHTING);glDisable(GL_BLEND);
    glEnable(GL_TEXTURE_2D);
    if(!texture){glGenTextures(1,&texture);refresh=true;}
    glBindTexture(GL_TEXTURE_2D,texture);
    if(refresh){
        auto im=scene.atlas.convertToFormat(QImage::Format_RGBA8888);
        glTexImage2D(GL_TEXTURE_2D,0,GL_RGBA,im.width(),im.height(),0,GL_RGBA,GL_UNSIGNED_BYTE,im.constBits());
        context()->functions()->glGenerateMipmap(GL_TEXTURE_2D);
        glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_LINEAR_MIPMAP_LINEAR);
        // Keep distant mip samples inside the horizontal material swatch.
        glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAX_LEVEL,2);
        glTexEnvf(GL_TEXTURE_FILTER_CONTROL,GL_TEXTURE_LOD_BIAS,-.65f);
        glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_LINEAR);
        refresh=false;
    }
    float ratio=float(width())/height();
    camera.setToIdentity();
    if(top){
        float h=span*.5f;
        camera.ortho(-ratio*h,ratio*h,-h,h,-5000,5000);
        camera.translate(-xyz(center));
    }else{
        camera.perspective(55,ratio,.45f,4500);
        float a=qDegreesToRadians(yaw),b=qDegreesToRadians(pitch);
        V target=xyz(center,scene.surface(center)+2);
        camera.lookAt(target+zoom*V(sin(a)*cos(b),-cos(a)*cos(b),sin(b)),target,up);
    }
    glMatrixMode(GL_PROJECTION);glLoadMatrixf(camera.constData());
    glMatrixMode(GL_MODELVIEW);glLoadIdentity();
    if(!top){
        // Use the same mountain cylinder and UVs as the exported background.
        static const Mesh sky=skyMesh(0);
        if(!backdrop){
        glGenTextures(1,&backdrop);
        glBindTexture(GL_TEXTURE_2D,backdrop);
        static const QImage im=sky.image.convertToFormat(QImage::Format_RGBA8888);
        glTexImage2D(GL_TEXTURE_2D,0,GL_RGBA,im.width(),im.height(),0,GL_RGBA,GL_UNSIGNED_BYTE,im.constBits());
        glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_LINEAR);
        }else glBindTexture(GL_TEXTURE_2D,backdrop);
        glDisable(GL_DEPTH_TEST);
        glColor3f(1,1,1);
        glPushMatrix();
        float a=qDegreesToRadians(yaw),b=qDegreesToRadians(pitch);
        V eye=xyz(center,scene.surface(center)+2)+zoom*V(sin(a)*cos(b),-cos(a)*cos(b),sin(b));
        glTranslatef(eye.x(),eye.y(),eye.z());
        glScalef(500,500,500);
        glBegin(GL_TRIANGLES);
        for(auto v:sky.verts){
            glTexCoord2f(v.u,v.v);glVertex3f(v.p.x(),v.p.y(),v.p.z());
        }
        glEnd();
        glPopMatrix();
        glEnable(GL_DEPTH_TEST);

        glBindTexture(GL_TEXTURE_2D,texture);
    }
    glEnableClientState(GL_VERTEX_ARRAY);glEnableClientState(GL_TEXTURE_COORD_ARRAY);glEnableClientState(GL_COLOR_ARRAY);
    int offset=0;
    for(auto mesh:{&scene.land,&scene.deck,&scene.props}){
        auto v=mesh->verts.constData();
        if(mesh->verts.empty())continue;
        glVertexPointer(3,GL_FLOAT,sizeof(Vertex),v);
        glTexCoordPointer(2,GL_FLOAT,sizeof(Vertex),&v->u);
        glColorPointer(4,GL_UNSIGNED_BYTE,0,colors.constData()+offset);
        glDrawArrays(GL_TRIANGLES,0,mesh->verts.size());
        offset+=mesh->verts.size();
    }
    glDisableClientState(GL_COLOR_ARRAY);glDisableClientState(GL_TEXTURE_COORD_ARRAY);glDisableClientState(GL_VERTEX_ARRAY);
    glDisable(GL_TEXTURE_2D);glDisable(GL_DEPTH_TEST);
    if(top)overlay();
}
void Canvas::overlay(){
    QPainter p(this);p.setRenderHint(QPainter::Antialiasing);
    QColor mint("#7affd0"),gold("#ffd970");
    auto path=[&](QVector<P> pts,bool selected,bool area){
        QPolygonF line;
        for(auto q:area?pts:spline(pts,4))line<<screen(q);
        p.setPen(QPen(selected?gold:QColor(220,244,244,130),selected?2:1));
        if(area){p.setBrush(QColor(255,230,130,38));p.drawPolygon(line);}
        else p.drawPolyline(line);
        for(int i=0;i<pts.size();i++){
            p.setBrush(selected && node==i?gold:selected?mint:QColor("#eaf1f5"));
            p.setPen(QPen(QColor("#162331"),1.5));
            int r=selected?5:3;p.drawEllipse(screen(pts[i]),r,r);
        }
        p.setBrush(Qt::NoBrush);
    };
    if(mode==1)for(int i=0;i<map.roads.size();i++){
        QVector<P> pts;
        for(auto n:map.roads[i].nodes)pts<<n.p;
        path(pts,i==index,false);
    }
    if(mode==2)for(int i=0;i<map.groups.size();i++){
        auto &g=map.groups[i];path(g.path,i==index,g.mode==2);
    }
    if(mode==0){
        p.setPen(QPen(mint,2));p.setBrush(QColor(70,240,205,28));
        float r=radius*height()/span;p.drawEllipse(screen(cursor),r,r);
    }
    p.translate(screen(map.start));p.rotate(map.heading);
    p.setBrush(mint);p.setPen(QPen(QColor("#162331"),2));
    p.drawPolygon(QPolygonF{{0,-12},{8,9},{0,5},{-8,9}});
    p.resetTransform();
    int metres=span>500?100:span>100?20:5;
    float len=metres*height()/span;
    p.fillRect(QRectF(12,height()-40,len+30,31),QColor(18,30,39,200));
    p.setPen(Qt::white);p.drawText(24,height()-23,QString::number(metres)+" m");
    p.drawLine(24,height()-16,24+len,height()-16);
}
void Canvas::mousePressEvent(QMouseEvent*e){
    last=e->pos();cursor=world(last);
    if(top && e->button()==Qt::LeftButton)edit(cursor,0,e->modifiers()&Qt::ShiftModifier);
}
void Canvas::mouseMoveEvent(QMouseEvent*e){
    QPoint delta=e->pos()-last;last=e->pos();
    if(e->buttons()&(Qt::RightButton|Qt::MiddleButton)){
        float a=qDegreesToRadians(yaw);
        P d=top?P(0,1):P(-sin(a),cos(a));
        center+=(d*delta.y()-right(d)*delta.x())*((top?span:zoom)/height());clamp();
    }else if(top){
        cursor=world(last);
        if(e->buttons()&Qt::LeftButton)edit(cursor,1,false);
        report(QString("E %1    N %2    Z %3 m").arg(cursor.x(),0,'f',1).arg(cursor.y(),0,'f',1).arg(scene.surface(cursor),0,'f',2));
    }else if(e->buttons()&Qt::LeftButton){
        yaw-=delta.x()*.38f;pitch=qBound(3.f,pitch+delta.y()*.34f,88.f);
    }else return;
    update();
}
void Canvas::mouseReleaseEvent(QMouseEvent*e){
    if(top && e->button()==Qt::LeftButton)edit(cursor,2,false);
}
void Canvas::wheelEvent(QWheelEvent*e){
    float k=pow(.82,e->angleDelta().y()/120.);
    if(top){
        P before=world(e->position());
        span=qBound(12.f,span*k,4000.f);
        center+=before-world(e->position());clamp();
    }else zoom=qBound(5.f,zoom*k,3000.f);
    update();
}
}
