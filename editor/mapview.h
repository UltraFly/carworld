#pragma once
#include "world.h"
#include <QOpenGLWidget>
#include <QOpenGLFunctions>
#include <QMouseEvent>
#include <QPainter>
#include <QMatrix4x4>
namespace World {
class Canvas:public QOpenGLWidget {
    QMatrix4x4 camera;
    GLuint texture=0,backdrop=0;
    bool refresh=true;
    QPoint last;
    QVector<quint32> colors;
    void paintGL()override;
    void mousePressEvent(QMouseEvent*)override;
    void mouseMoveEvent(QMouseEvent*)override;
    void mouseReleaseEvent(QMouseEvent*)override;
    void wheelEvent(QWheelEvent*)override;
    void overlay();
    void clamp(){center.setX(qBound(-1000.f,center.x(),1000.f));center.setY(qBound(-1000.f,center.y(),1000.f));}
public:
    Scene scene;
    Map map;
    bool top=false;
    float span=380,zoom=135,yaw=12,pitch=22,radius=24;
    P center{0,57},cursor;
    int mode=0,index=0,node=0;
    std::function<void(P,int,bool)> edit;
    std::function<void(QString)> report;
    Canvas(){setMouseTracking(true);setMinimumSize(360,300);}
    ~Canvas(){if(texture && context()){makeCurrent();glDeleteTextures(1,&texture);glDeleteTextures(1,&backdrop);doneCurrent();}}
    void rebuild();
    void overview(){top=true;span=2080*qMax(1.f,float(height())/width());center={};update();}
    void focus(P p){center=p;span=280;zoom=135;update();}
    P world(QPointF p)const{return center+P(p.x()-width()*.5,height()*.5-p.y())*(span/height());}
    QPointF screen(P p)const{return {width()*.5+(p.x()-center.x())*height()/span,height()*.5-(p.y()-center.y())*height()/span};}
};
}
