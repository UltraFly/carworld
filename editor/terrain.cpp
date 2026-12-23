#include "design.h"
#include <QPainter>

static QImage atlas(int style) {
    QImage im(2048, 256, QImage::Format_RGB32);
    QColor soil[] = {"#789258", "#659457", "#c68750", "#939993"};
    QColor paint[] = {"#51575c", "#373e48", "#a26541", "#58616c"};
    QColor colors[] = {paint[style], soil[style], "#e0e5e0", "#e14331", "#494540", "#264e40",
                       "#397356",    "#f99431",   "#f9d24a", "#384855", "#94a7b3", "#ecf1f2",
                       "#af582e",    "#893e29",   "#8cae62", "#606c7b"};
    QRandomGenerator rand(385);
    for (int y = 0; y < 256; y++)
        for (int x = 0; x < 2048; x++) {
            int k = x / 128;
            int noise = rand.bounded(k == 1 || style == 2 ? 37 : 16);
            im.setPixelColor(x, y,
                             colors[k].lighter(100 + noise - (k == 1 || style == 2 ? 18 : 8)));
        }
    QPainter p(&im);
    if (style == 2) {
        p.fillRect(22, 0, 13, 256, QColor(100, 50, 21, 55));
        p.fillRect(93, 0, 13, 256, QColor(100, 50, 21, 55));
    } else {
        for (int x : {6, 120})
            p.fillRect(x, 0, 2, 256, Qt::white);
        if (style != 1)
            p.fillRect(63, 0, 2, 105, style == 0 ? QColor("#ffc351") : Qt::white);
    }
    return im;
}
static QImage alpineSky();
Mesh skyMesh(int style) {
    Mesh m;
    m.image = QImage(1024, 512, QImage::Format_RGB32);
    QPainter p(&m.image);
    QLinearGradient g(0, 0, 0, 310);
    g.setColorAt(0, QColor("#336397"));
    g.setColorAt(.65, QColor("#91c9ef"));
    g.setColorAt(1, style == 2 ? QColor("#ffe1b9") : QColor("#f9f1dc"));
    p.fillRect(m.image.rect(), g);
    for (int k = 0; k < 3; k++) {
        p.setPen(QColor::fromRgb((style == 2 ? 0xd09068 : 0x7d9bb2) - k * 0x14100b));
        for (int i = 0; i < 1024; i++) {
            double a = i * M_PI / 512;
            int h = 250 + 18 * k -
                    (style == 1 ? 10 : 29) *
                        std::abs(sin(a * 6 + k) + .45 * sin(a * 22) + .12 * sin(a * 87 + k));
            p.drawLine(i, h, i, 511);
        }
    }
    p.end();
    if (style == 0) m.image = alpineSky();
    for (int i = 0; i < 48; i++) {
        auto edge = [style](int j, float z) {
            double a = j * M_PI / 24;
            if (style == 0) a -= 1.36;
            return V(sin(a), cos(a), style == 0 ? z * 1.12f - .065f : z);
        };
        Vertex a{edge(i, 1), i / 48.f, 0}, b{edge(i + 1, 1), (i + 1) / 48.f, 0},
            c{edge(i + 1, -1), (i + 1) / 48.f, 1}, d{edge(i, -1), i / 48.f, 1};
        m.tri(a, b, c);
        m.tri(a, c, d);
    }
    return m;
}
struct Sample {
    V pos, right;
    float half, dist;
};
static double cubic(double a, double b, double c, double d, double t) {
    return b + .5 * t * (c - a + t * (2 * a - 5 * b + 4 * c - d + t * (3 * (b - c) + d - a)));
}
static QVector<Sample> path(J r) {
    A nodes = r["nodes"].toArray();
    int n = nodes.size();
    QVector<Sample> sections;
    auto at = [&](int i) { return nodes[(i + n) % n].toArray(); };
    V start = origin(r), f = point(at(1)) - point(at(-1));
    f.setZ(0);
    check(f.length() > 1, "The start needs a clear heading");
    f.normalize();
    V side = V::crossProduct(f, up);
    for (int i = 0; i < n; i++) {
        double len = (point(at(i + 1)) - point(at(i))).length();
        check(len > 1 && len < 800, "Space adjacent points 1–800 m apart");
        int steps = std::max(5, int(ceil(len / (val(r, "style") >= 2 ? 2.5 : 4.5))));
        for (int j = 0; j < steps; j++) {
            double t = double(j) / steps;
            auto curve = [&](int k, double u) {
                return cubic(at(i - 1)[k].toDouble(), at(i)[k].toDouble(), at(i + 1)[k].toDouble(),
                             at(i + 2)[k].toDouble(), u);
            };
            auto pos = [&](double u) {
                V p = V(curve(0, u), curve(1, u), curve(2, u)) - start;
                return V(V::dotProduct(p, side), V::dotProduct(p, f), p.z());
            };
            V p = pos(t), right = V::crossProduct(pos(t + .001) - pos(t - .001), up).normalized();
            check(right.length() > .5, "Road reverses at a point");
            right.setZ(tan(curve(4, t) * M_PI / 180));
            float dist =
                sections.isEmpty() ? 0 : sections.last().dist + (sections.last().pos - p).length();
            if (val(r, "style") == 2 && dist > 24 && i < n - 1)
                p += up * (.105 * sin(dist * .68) + .17 * sin(dist * .28));
            if (val(r, "style") == 3) {
                if (dist > 48 && dist < 72)
                    p += up * (1.15 * (1 - cos((dist - 48) * M_PI / 12)));
                if (i == 6 || i == 7)
                    p += up * (.095 * (1 - cos(32 * M_PI * t)));
            }
            sections.append({p, right, float(qBound(4., curve(3, t), 32.) / 2), dist});
            check(sections.size() < 6000, "Shorten the course or reduce the number of points");
        }
    }
    auto end = sections.first();
    end.dist = sections.last().dist + sections.last().pos.length();
    sections.append(end);
    return sections;
}
static void cone(Mesh &m, V o, float w, float h, int tile) {
    auto corner = [&](int i) { return o + w * V(cos(i * M_PI / 3), sin(i * M_PI / 3), 0); };
    float u = (tile + .5f) / 16;
    for (int i = 0; i < 6; i++)
        m.tri({corner(i + 1), u, 0}, {corner(i), u, 0}, {o + h * up, u, 1});
}
#include "alpine/pass.h"
static QImage alpineSky() { return alpine::panorama(); }
Mesh roadMesh(J r) {
    Mesh m;
    int style = val(r, "style");
    if (style == 0) return alpine::build(path(r));
    m.image = atlas(style);
    auto rows = path(r);
    float floor = 0;
    V lo, hi;
    for (auto row : rows) {
        floor = std::min(floor, row.pos.z() - 3);
        for (int k = 0; k < 2; k++) {
            lo[k] = std::min(lo[k], row.pos[k]);
            hi[k] = std::max(hi[k], row.pos[k]);
        }
    }
    // Keep road contacts first. The engine returns the first matching surface.
    for (int pass = 0; pass < 2; pass++)
        for (int i = 1; i < rows.size(); i++) {
            auto a = rows[i - 1], b = rows[i];
            auto edge = [&](Sample s, int side, int band) {
                float d[] = {0, .65, 4, 11, 19};
                float bump = sin(.087 * s.dist) + cos(.14 * s.dist + side);
                float h[] = {0, .015, 0, float((style == 0 || style == 2) ? 1.8 + bump : .2 * bump),
                             float((style == 0 || style == 2) ? 4 + 2 * bump : -.35)};
                return s.pos + s.right * (side * (s.half + d[band])) + up * h[band];
            };
            if (!pass) {
                m.quad(edge(a, -1, 0), edge(b, -1, 0), edge(b, 1, 0), edge(a, 1, 0), 0, a.dist / 9,
                       b.dist / 9);
                continue;
            }
            for (int s : {-1, 1}) {
                for (int band = 0; band < 4; band++) {
                    int l = band + (s < 0), h = band + (s > 0);
                    int mat = band ? 1
                                   : (style == 1   ? (i % 2 ? 2 : 3)
                                      : style == 2 ? 12
                                      : style == 3 ? 8
                                                   : 4);
                    m.quad(edge(a, s, l), edge(b, s, l), edge(b, s, h), edge(a, s, h), mat,
                           a.dist / 8, b.dist / 8);
                }
                // Join each verge to the valley floor, leaving a continuous horizon.
                auto foot = [&](Sample row) {
                    V p = edge(row, s, 4) + row.right * (s * 12.f);
                    p.setZ(floor);
                    return p;
                };
                if (s > 0)
                    m.quad(edge(a, s, 4), edge(b, s, 4), foot(b), foot(a), 1, a.dist / 9,
                           b.dist / 9);
                else
                    m.quad(foot(a), foot(b), edge(b, s, 4), edge(a, s, 4), 1, a.dist / 9,
                           b.dist / 9);
                V o = edge(a, s, 2);
                float size = 1.6f + .6f * sin(i * 23.5 + s);
                if (style == 0 && (i + 3 * s) % 5 == 0) {
                    cone(m, o, size, 4 * size, 5);
                    cone(m, o + up * size * 1.6, .8 * size, 3.2 * size, 6);
                } else if (style == 2 && (i + 2 * s) % 9 == 0) {
                    cone(m, o, size * 1.6, size * 1.6, 13);
                    cone(m, o + V(1, 1, 0), size, size, 12);
                } else if (i % 5 == 0) {
                    m.box(edge(a, s, 1) + up * .48, V(.085, 0, 0), V(0, .085, 0), up * .48,
                          style == 1 ? 3 : 2);
                }
            }
            if (style == 3 && a.dist > 92 && a.dist < 200 && i % 7 == 0)
                cone(m, a.pos + a.right * (i % 2 ? 1.8 : -1.8), .44, 1.05, 7);
            if (style == 1 && a.dist > 28 && a.dist < 210) {
                // Pit wall with a stepped grandstand beside the straight.
                for (int step = 0; step < 4; step++) {
                    auto seat = [&](Sample row) {
                        return edge(row, 1, 2) + row.right * (step * 1.35f) +
                               up * (.75f + step * .67f);
                    };
                    V x = seat(a), y = seat(b);
                    m.quad(x - up * .9, y - up * .9, y, x, step == 0 ? 2 : step == 3 ? 3 : 9);
                    m.quad(x, y, y + b.right * 1.4, x + a.right * 1.4, step % 2 ? 10 : 15);
                }
            }
            if (i == 3 || i == rows.size() / 2) {
                V x = a.right, y = V::crossProduct(up, x);
                for (int s : {-1, 1})
                    m.box(a.pos + x * s * (a.half + 1) + up * 3, x * .18, y * .18, up * 3, 9);
                for (int j = -6; j <= 6; j++)
                    m.box(a.pos + x * (a.half + 1) * j / 6 + up * 6, x * (a.half + 1) / 12, y * .24,
                          up * .55,
                          j % 2        ? 2
                          : style == 2 ? 7
                                       : 3);
            }
        }
    // The last surface catches rays beyond the approach slopes.
    float left = lo.x() - 180, right = hi.x() + 180, bottom = lo.y() - 180, top = hi.y() + 180;
    int stripes = ceil((right - left) / 28);
    for (int i = 0; i < stripes; i++) {
        float a = left + i * 28, b = a + 28;
        m.quad(V(a, bottom, floor), V(a, top, floor), V(b, top, floor), V(b, bottom, floor), 1, 0,
               (top - bottom) / 28);
    }
    return m;
}
