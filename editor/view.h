#pragma once
#include "design.h"
#include <GL/gl.h>
#include <QApplication>
#include <QCheckBox>
#include <QColorDialog>
#include <QComboBox>
#include <QDoubleSpinBox>
#include <QFileDialog>
#include <QFormLayout>
#include <QLabel>
#include <QMainWindow>
#include <QMatrix4x4>
#include <QMessageBox>
#include <QMouseEvent>
#include <QOpenGLWidget>
#include <QOpenGLFunctions>
#include <QPainter>
#include <QPainterPath>
#include <QPushButton>
#include <QScrollArea>
class View : public QOpenGLWidget {
    QPoint last;
    V target;
    double yaw = 0, pitch = 0, dist = 0;
    struct Layer {
        Mesh mesh;
        GLuint id = 0;
        bool changed = true;
    };
    Layer road, car, wheel, rearWheel;
    J config;
    bool isolated = false;
    void draw(Layer &layer, V offset = {}) {
        auto &m = layer.mesh;
        if (m.verts.isEmpty())
            return;
        if (!layer.id)
            glGenTextures(1, &layer.id);
        glBindTexture(GL_TEXTURE_2D, layer.id);
        if (layer.changed) {
            QImage tex = m.image.convertToFormat(QImage::Format_RGBA8888);
            glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, tex.width(), tex.height(), 0, GL_RGBA,
                         GL_UNSIGNED_BYTE, tex.constBits());
            context()->functions()->glGenerateMipmap(GL_TEXTURE_2D);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
            layer.changed = false;
        }
        glPushMatrix();
        glTranslatef(offset.x(), offset.y(), offset.z());
        glBegin(GL_TRIANGLES);
        auto &v = m.verts;
        for (int i = 0; i < v.size(); i += 3) {
            V n = V::normal(v[i].p, v[i + 2].p, v[i + 1].p);
            float light = .65f + .3f * n.z() - .16f * n.y() + .08f * n.x();
            glColor3f(light, light, light);
            for (int j = i; j < i + 3; j++) {
                auto a = v[j];
                glTexCoord2f(a.u, a.v);
                glVertex3f(a.p.x(), a.p.y(), a.p.z());
            }
        }
        glEnd();
        glPopMatrix();
    }
    void initializeGL() override {
        glEnable(GL_DEPTH_TEST);
        glEnable(GL_TEXTURE_2D);
        glClearColor(.105, .145, .2, 1);
        for (auto l : {&road, &car, &wheel, &rearWheel}) {
            l->id = 0;
            l->changed = true;
        }
    }
    void paintGL() override {
        glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
        QMatrix4x4 projection, view;
        projection.perspective(44, float(width()) / qMax(1, height()), qMax(.03, dist / 1500),
                               dist + 6000);
        view.lookAt(target + dist * V(cos(pitch) * sin(yaw), -cos(pitch) * cos(yaw), sin(pitch)),
                    target, up);
        glMatrixMode(GL_PROJECTION);
        glLoadMatrixf(projection.constData());
        glMatrixMode(GL_MODELVIEW);
        glLoadMatrixf(view.constData());
        if (isolated) {
            glDisable(GL_TEXTURE_2D);
            glBegin(GL_LINES);
            int step = dist < 35 ? 1 : 20, n = dist < 35 ? 15 : 55;
            glColor3f(.17, .22, .28);
            for (int i = -n; i <= n; i++) {
                float z = isolated ? -.04 : -2;
                glVertex3f(step * i, -step * n, z);
                glVertex3f(step * i, step * n, z);
                glVertex3f(-step * n, step * i, z);
                glVertex3f(step * n, step * i, z);
            }
            glEnd();
            glEnable(GL_TEXTURE_2D);
        }
        glPolygonMode(GL_FRONT_AND_BACK, wire ? GL_LINE : GL_FILL);
        if (!isolated)
            draw(road);
        draw(car, V(0, bodyOffset(config), 0));
        for (int s : {-1, 1})
            for (int a : {-1, 1})
                draw(a < 0 && staggered(config) ? rearWheel : wheel, V(s * val(config, "track") / 2, a * val(config, "base") / 2,
                              val(config, "radius")));
        glPolygonMode(GL_FRONT_AND_BACK, GL_FILL);
    }
    void mousePressEvent(QMouseEvent *e) override { last = e->pos(); }
    void mouseMoveEvent(QMouseEvent *e) override {
        auto d = e->pos() - last;
        last = e->pos();
        if (e->buttons() & Qt::LeftButton) {
            yaw -= d.x() * .008;
            pitch = qBound(-1.5, pitch + d.y() * .008, 1.569);
        } else {
            V x(cos(yaw), sin(yaw), 0),
                y(-sin(yaw) * sin(pitch), cos(yaw) * sin(pitch), cos(pitch));
            target += (-d.x() * x + d.y() * y) * (dist / height() * .8);
        }
        update();
    }
    void wheelEvent(QWheelEvent *e) override {
        dist = qBound(.45, dist * exp(-e->angleDelta().y() * .0014), 6000.);
        update();
    }

  public:
    bool wire = false;
    ~View() {
        if (context()) {
            makeCurrent();
            for (auto l : {&road, &car, &wheel, &rearWheel})
                glDeleteTextures(1, &l->id);
            doneCurrent();
        }
    }
    void setRoad(J r) {
        road.mesh = roadMesh(r);
        road.changed = true;
        update();
    }
    void setCar(J c) {
        config = c;
        car.mesh = bodyMesh(c);
        wheel.mesh = wheelMesh(c);
        if (staggered(c)) {
            rearWheel.mesh = wheelMesh(c, true);
            rearWheel.changed = true;
        }
        car.changed = wheel.changed = true;
        update();
    }
    void focus(int mode) {
        isolated = mode == 2;
        target = V(0, 0, .8);
        dist = mode == 2 ? 7.2 : 10;
        yaw = mode == 2 ? 2.45 : .62;
        pitch = .36;
        if (mode == 1 && !road.mesh.verts.isEmpty()) {
            V lo = road.mesh.verts.first().p, hi = lo;
            for (auto v : road.mesh.verts)
                if (v.u < 1.f / 16)
                    for (int j = 0; j < 3; j++) {
                        lo[j] = qMin(lo[j], v.p[j]);
                        hi[j] = qMax(hi[j], v.p[j]);
                    }
            target = (hi + lo) / 2;
            dist = 1.5 * qMax((hi - lo).y(), (hi - lo).x() * height() / qMax(width(), 1));
            yaw = 0;
            pitch = 1.565;
        }
        update();
    }
};

class Map : public QWidget {
    QTransform transform;
    bool dragging = false;
    void paintEvent(QPaintEvent *) override {
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing);
        p.fillRect(rect(), QColor("#101820"));
        if (nodes.isEmpty())
            return;
        QPolygonF pts;
        for (auto n : nodes)
            pts << point(n.toArray()).toPointF();
        if (!dragging) {
            auto bounds = pts.boundingRect();
            double scale = qMin((width() - 36) / qMax(1., bounds.width()),
                                (height() - 36) / qMax(1., bounds.height()));
            transform.reset();
            transform.translate(width() / 2, height() / 2);
            transform.scale(scale, -scale);
            transform.translate(-bounds.center().x(), -bounds.center().y());
        }
        pts = transform.map(pts);
        QPainterPath path(pts[0]);
        int n = pts.size();
        for (int i = 0; i < n; i++) {
            int next = (i + 1) % n;
            path.cubicTo(pts[i] + (pts[next] - pts[(i + n - 1) % n]) / 6,
                         pts[next] - (pts[(i + 2) % n] - pts[i]) / 6, pts[next]);
        }
        p.setPen(QPen(QColor("#405367"), 9));
        p.drawPath(path);
        p.setPen(QPen(QColor("#7be1c8"), 1.5));
        p.drawPath(path);
        for (int i = 0; i < n; i++) {
            p.setBrush(i == selected ? QColor("#ffbc60")
                       : i           ? QColor("#cfdbe4")
                                     : QColor("#50e1aa"));
            p.setPen(Qt::NoPen);
            int r = i == selected ? 7 : 4;
            p.drawEllipse(pts[i], r, r);
        }
    }
    void mousePressEvent(QMouseEvent *e) override {
        for (int i = 0; i < nodes.size(); i++)
            if (QLineF(transform.map(point(nodes[i].toArray()).toPointF()), e->position())
                    .length() < 10) {
                selected = i;
                dragging = true;
                changed(false);
                update();
                return;
            }
    }
    void mouseMoveEvent(QMouseEvent *e) override {
        if (dragging) {
            QPointF pos = transform.inverted().map(e->position());
            A a = nodes[selected].toArray();
            a[0] = qBound(-2000., pos.x(), 2000.);
            a[1] = qBound(-2000., pos.y(), 2000.);
            nodes[selected] = a;
            update();
        }
    }
    void mouseReleaseEvent(QMouseEvent *) override {
        if (dragging) {
            dragging = false;
            changed(true);
            update();
        }
    }
    void mouseDoubleClickEvent(QMouseEvent *e) override {
        if (nodes.size() >= 256)
            return;
        auto p = transform.inverted().map(e->position());
        A a = nodes[selected].toArray();
        a[0] = p.x();
        a[1] = p.y();
        nodes.insert(++selected, a);
        changed(true);
        update();
    }

  public:
    A nodes;
    int selected = 0;
    std::function<void(bool)> changed;
};
