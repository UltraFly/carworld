#pragma once
// Top, side and end projections with separate islands for overlapping geometry.
#include <QGuiApplication>
#include <QImage>
#include <QPainter>
#include <QVector3D>
#include <array>
#include <cmath>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <map>
#include <numeric>
#include <sstream>
using namespace std;
using P = QPointF;
using V = QVector3D;
using Key = array<float, 3>;
const int W = 4096;
struct Face {
    V p[3];
    P uv[3], source[3];
    string xyz[3];
    double area, depth;
    int proj, mat, layer = 0;
};
vector<Face> fs;
double cross(P a, P b) { return a.x() * b.y() - a.y() * b.x(); }
P project(int dir, V p) {
    switch (dir) {
    case 0:
        return P(p.y(), p.x());
    case 1:
        return P(-p.y(), -p.z());
    case 2:
        return P(p.y(), -p.z());
    case 3:
        return P(-p.x(), -p.z());
    case 4:
        return P(p.x(), -p.z());
    default:
        return P(p.y(), -p.x());
    }
}
void direction(Face &f) {
    auto n = V::crossProduct(f.p[2] - f.p[0], f.p[1] - f.p[0]);
    f.area = n.length() / 2;
    n.normalize();
    auto m = (f.p[0] + f.p[1] + f.p[2]) / 3;
    float x = abs(m.x()), y = abs(m.y()), z = m.z();
    double nx = abs(n.x()), ny = abs(n.y()), nz = abs(n.z());
    int side = m.x() > 0 ? 2 : 1, bumper = m.y() > 0 ? 3 : 4;
    int d = nx > ny && nx > nz ? side : ny > nz ? bumper : (n.z() > 0 ? 0 : 5);
    f.proj = d;
    for (int k = 0; k < 3; k++)
        f.uv[k] = project(d, f.p[k]);
    f.depth = (d == 0 ? m.z() : d <= 2 ? x : y);
    if (d == 5 || (z < .23 && nz > .75))
        f.layer = 1;
}
bool hits(const Face &a, const Face &b) {
    for (auto t : {&a, &b}) {
        const Face &v = t == &a ? b : a;
        auto p = t->uv;
        double sign = cross(p[1] - p[0], p[2] - p[0]) > 0 ? 1 : -1;
        for (int k = 0; k < 3; k++) {
            P edge = p[(k + 1) % 3] - p[k];
            bool sep = true;
            for (P pt : v.uv)
                if (cross(edge, pt - p[k]) * sign > 1e-12) {
                    sep = false;
                    break;
                }
            if (sep)
                return false;
        }
    }
    return true;
}
struct Buckets {
    map<pair<int, int>, vector<int>> cells;
    bool place(int i, double scale, bool checkOnly = false) {
        Face &f = fs[i];
        auto p = f.uv;
        double x0 = p[0].x(), x1 = x0, y0 = p[0].y(), y1 = y0;
        for (auto q : f.uv) {
            x0 = min(x0, q.x());
            y0 = min(y0, q.y());
            x1 = max(x1, q.x());
            y1 = max(y1, q.y());
        }
        for (int a = floor(x0 * scale); a <= floor(x1 * scale); a++)
            for (int b = floor(y0 * scale); b <= floor(y1 * scale); b++)
                for (auto j : cells[{a, b}])
                    if (hits(f, fs[j]))
                        return false;
        for (int a = floor(x0 * scale); a <= floor(x1 * scale); a++)
            for (int b = floor(y0 * scale); b <= floor(y1 * scale); b++)
                cells[{a, b}].push_back(i);
        return true;
    }
};
struct Island {
    vector<int> ids;
    double minx = 1.e6, maxx = -1.e6, miny = 1.e6, maxy = -1.e6;
    int w, h, x, y;
    void add(int i) {
        ids.push_back(i);
        for (auto pt : fs[i].uv) {
            minx = min(minx, pt.x());
            maxx = max(maxx, pt.x());
            miny = min(miny, pt.y());
            maxy = max(maxy, pt.y());
        }
    }
};
void layout(double maxX, double maxY, double maxZ) {
    vector<int> order(fs.size());
    iota(order.begin(), order.end(), 0);
    sort(order.begin(), order.end(), [](int a, int b) {
        auto score = [](const Face &f) {
            return (f.mat == 11 || f.mat == 7 ? 10. : 0.) + f.depth + sqrt(f.area) * .28;
        };
        return score(fs[a]) > score(fs[b]);
    });
    map<pair<int, int>, Buckets> layers;
    vector<int> parent(fs.size());
    iota(parent.begin(), parent.end(), 0);
    auto root = [&](int a) {
        while (a != parent[a])
            a = parent[a] = parent[parent[a]];
        return a;
    };
    map<tuple<int, int, int, Key, Key>, int> edges;
    double area = 0, aux = 0;
    for (int i : order) {
        auto &f = fs[i];
        while (!layers[{f.proj, f.layer}].place(i, 32))
            ++f.layer;
        area += f.area;
        if (f.layer) {
            aux += f.area;
            for (int j = 0; j < 3; j++) {
                auto key = [](V v) { return Key{v.x(), v.y(), v.z()}; };
                auto a = key(f.p[j]), b = key(f.p[(j + 1) % 3]);
                if (a > b)
                    swap(a, b);
                auto it = edges.emplace(make_tuple(f.proj, f.layer, f.mat, a, b), i);
                if (!it.second)
                    parent[root(i)] = root(it.first->second);
            }
        }
    }
    cout << aux << " / " << area << " m² auxiliary\n";
    map<int, Island> groups;
    P bases[] = {P(1540, 710), P(1540, 2290), P(1540, 3180), P(770, 4080), P(2310, 4080)};
    for (int i : order) {
        auto &f = fs[i];
        if (!f.layer) {
            for (auto &u : f.uv)
                u = bases[f.proj] +
                    u * min(550., min(850. / maxZ, min(1380. / maxX, 1515. / maxY)));
        } else
            groups[root(i)].add(i);
    }
    vector<Island *> parts;
    for (auto &[idx, g] : groups)
        parts.push_back(&g);
    sort(parts.begin(), parts.end(),
         [](Island *a, Island *b) { return a->maxy - a->miny > b->maxy - b->miny; });
    int scale = 650;
    for (; scale >= 10; scale -= 5) {
        int x = 3090, y = 32, row = 0;
        bool ok = true;
        for (auto g : parts) {
            g->w = ceil((g->maxx - g->minx) * scale) + 9;
            g->h = ceil((g->maxy - g->miny) * scale) + 9;
            if (x + g->w > 4072) {
                x = 3090;
                y += row;
                row = 0;
            }
            if (x + g->w > 4072 || y + g->h > 4064) {
                ok = false;
                break;
            }
            g->x = x + 4;
            g->y = y + 4;
            x += g->w;
            row = max(row, g->h);
        }
        if (ok)
            break;
    }
    cout << "Extra islands " << groups.size() << " density " << scale << endl;
    if (scale < 10)
        exit(2);
    for (auto g : parts)
        for (int i : g->ids)
            for (auto &u : fs[i].uv)
                u = P(g->x, g->y) + scale * (u - P(g->minx, g->miny));
}
