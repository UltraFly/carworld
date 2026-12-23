#pragma once
#include <QImage>
#include <QVector3D>
#include <QtCore>
#include <cmath>

using V = QVector3D;
using J = QJsonObject;
using A = QJsonArray;
const V up(0, 0, 1);
inline void check(bool ok, QString why) {
    if (!ok)
        throw std::runtime_error(why.toStdString());
}
struct Vertex {
    V p;
    float u, v;
};
struct Mesh {
    QVector<Vertex> verts;
    QImage image;
    void tri(Vertex a, Vertex b, Vertex c) { verts << a << b << c; }
    // Clockwise faces as seen from outside, like CarWorld.
    void quad(V a, V b, V c, V d, int tile, float t = 0, float end = 1) {
        float l = (tile + .035f) / 16, r = (tile + .965f) / 16;
        Vertex x{a, l, t}, y{b, l, end}, z{c, r, end}, w{d, r, t};
        tri(x, y, z);
        tri(x, z, w);
    }
    void box(V center, V x, V y, V z, int tile) {
        for (int i = 0; i < 3; i++) {
            for (int s : {-1, 1}) {
                V o = center + s * z, a = x * s;
                quad(o - a - y, o - a + y, o + a + y, o + a - y, tile);
            }
            std::swap(x, y);
            std::swap(y, z);
        }
    }
    void write(QString path, bool road = false) const;
};
struct Spec {
    const char *key, *label;
    double lo, hi, step;
};
extern const QVector<Spec> params;
J presets();
void validate(J project);
Mesh roadMesh(J terrain);
Mesh skyMesh(int style);
Mesh bodyMesh(J car);
Mesh wheelMesh(J car, bool rear = false);
constexpr float frontHalfWidth = .128f, rearHalfWidth = .141f;
inline bool staggered(J car) { return car["wheelProfile"] == "corsa"; }
inline double bodyOffset(J car) {
    auto model = car["model"].toObject();
    auto size = model["nativeSize"].toArray();
    return size.isEmpty() ? 0 : model["offsetY"].toDouble() * car["length"].toDouble() /
                                     size[1].toDouble();
}
void exportRoad(J terrain, QString dir);
QString vehicleStem(const J &car);
void exportCar(J car, QString dir, bool compressTextures = true);
QStringList exportPair(J terrain, J car, QString dir);
void save(QString path, QByteArray bytes);
QByteArray read(QString path);
J importModel(QString path);
Mesh decodeModel(J model);
inline V point(A a) { return V(a[0].toDouble(), a[1].toDouble(), a[2].toDouble()); }
inline V origin(J road) { return point(road["nodes"].toArray().first().toArray()); }
inline double val(J j, const char *k) { return j[k].toDouble(); }
