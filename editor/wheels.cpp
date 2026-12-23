#include "design.h"
#include <QFont>
#include <QLineF>
#include <QPainter>
#include <QPainterPath>

namespace {
constexpr float tau = 2 * M_PI;
struct Profile {
    float rim;
    int spokes, bolts;
    QColor alloy, cap;
    QString marking;
};
Profile profile(int style) {
    switch (style) {
    case 0:
        return {.704, 12, 5, "#f2eee3", "#ee4320", "RALLY   •   GRAVEL"};
    case 1:
        return {.805, 7, 5, "#c49b58", "#141820", "GT   •   SPORT"};
    case 2:
        return {.589, 8, 6, "#a27c54", "#35373c", "4X4   •   ALL TERRAIN"};
    case 3:
        return {.75, 10, 5, "#c6cfd9", "#272b32", "TOURING   •   SPORT"};
    default:
        return {.79, 5, 5, "#e3e7ed", "#ffbe13", "SPORT   •   CORSA"};
    }
}
// The two circular charts hold only sidewall and rotor. No stationary parts
// belong on the axle mesh. The contact patch wraps around the lower left.
QImage materials(int style) {
    const auto spec = profile(style);
    QImage atlas(1024, 1024, QImage::Format_RGB32);
    atlas.fill(QColor("#191b20"));
    QPainter p(&atlas);
    p.setRenderHint(QPainter::Antialiasing);
    auto circle = [&](int x, float radius, QColor fill, QColor line, float pen = 1.f) {
        p.setPen(QPen(line, pen));
        p.setBrush(fill);
        p.drawEllipse(QPointF(x, 256), radius, radius);
    };
    float bead = 246 * spec.rim;
    circle(256, 251, "#292b2e", "#191b1d", 5);
    for (float r : {bead - 2, bead + 4, bead + 7, 230.f, 233.f, 239.f, 242.f}) {
        circle(256, r, Qt::transparent, "#14171a", 2);
        circle(256, r + 1.5, Qt::transparent, "#44464a", 1);
    }
    for (int i = 0; i < 180; i++) {
        p.save();
        p.translate(256, 256);
        p.rotate(2 * i);
        p.setPen(QPen(QColor("#13161a"), 1.7));
        p.drawLine(QPointF(0, 237), QPointF(2, 249));
        p.setPen(QPen(QColor("#424549"), 1));
        p.drawLine(QPointF(1, 237), QPointF(3, 249));
        p.restore();
    }
    QFont font("DejaVu Sans");
    font.setBold(true);
    font.setPixelSize(style == 2 ? 23 : 14);
    p.setFont(font);
    for (int half : {0, 180}) {
        QString text = half ? QString("RADIAL   •   TUBELESS") : spec.marking;
        float arc = style == 2 ? 5 : 3.85;
        for (int i = 0; i < text.size(); ++i) {
            p.save();
            p.translate(256, 256);
            p.rotate(half + arc * (i - (text.size() - 1) * .5));
            QRectF r(-17, -(bead + 231) / 2 - 18, 34, 36);
            p.setPen(QColor("#131518"));
            p.drawText(r.translated(1, 1), Qt::AlignCenter, QString(text[i]));
            p.setPen(QColor(style == 2 ? "#bbb9ae" : "#575a60"));
            p.drawText(r, Qt::AlignCenter, QString(text[i]));
            p.restore();
        }
    }
    // Brushed metal, concentric wear lines and through-drilling on the disc.
    circle(768, 250, "#56575a", "#38383b", 5);
    for (int i = 84; i < 243; i++) {
        int g = 125 + (i * 53 % 27);
        circle(768, i, Qt::transparent, QColor(g, g - 2, g - 6), 1.25);
    }
    for (int i = 0; i < 30; i++) {
        p.save();
        p.translate(768, 256);
        p.rotate(12 * i);
        for (int k = 0; k < 4; k++) {
            p.rotate(1.7);
            p.setPen(QPen(QColor("#b9b8b2"), 1.3));
            p.setBrush(QColor("#19191b"));
            p.drawEllipse(QPointF(0, 139 + 28 * k), 4.4, 4.4);
        }
        p.restore();
    }
    circle(768, 112, "#45484e", "#2e3135", 4);
    if (style == 2) {
        p.fillRect(0, 512, 512, 512, QColor("#131517"));
        p.setPen(QPen(QColor("#313339"), 4));
        p.setBrush(QColor("#404245"));
        for (int j = -1; j <= 6; j++)
            for (int i = 0; i < 4; i++) {
                int y = 512 + j * 84 + (i % 2) * 35;
                p.save();
                p.setClipRect(0, 512, 512, 512);
                p.translate(64 + i * 128, y);
                p.rotate(i < 2 ? 14 : -14);
                p.drawRoundedRect(-56, -31, 112, 62, 7, 7);
                p.drawLine(-45, 0, 45, 0);
                p.restore();
            }
    } else {
        static const QImage tread(STUDIO_ROOT "/editor/materials/tread.png");
        check(!tread.isNull(), "Missing tyre tread material");
        p.setRenderHint(QPainter::SmoothPixmapTransform);
        p.drawImage(QRect(0, 512, 512, 512), tread);
    }
    QColor base[] = {spec.alloy, "#454951", "#16191d", spec.cap,
                     "#c8ced2",  "#737981", "#252831", "#53565a"};
    for (int k = 0; k < 8; k++) {
        int y = 512 + k * 64;
        QLinearGradient g(516, 0, 1020, 0);
        g.setColorAt(0, base[k].darker(140));
        g.setColorAt(.09, base[k].lighter(119));
        g.setColorAt(.22, base[k].darker(115));
        g.setColorAt(.8, base[k]);
        g.setColorAt(.93, base[k].lighter(120));
        g.setColorAt(1, base[k].darker(155));
        p.fillRect(512, y, 512, 64, g);
    }
    return atlas;
}
struct Wheel {
    Mesh m;
    float r, w;
    Profile spec;
    int style;
    V pos(float x, float radius, float a) {
        return V(w * x, r * radius * cos(a), r * radius * sin(a));
    }
    Vertex flat(V p, int tile, float u, float v) {
        return {p, (517 + u * 502) / 1024, (517 + tile * 64 + v * 54) / 1024};
    }
    Vertex radial(V p, bool tyre, float radius) {
        return {p, ((tyre ? 256 : 768) + 246 * p.y() / (radius * r)) / 1024,
                (256 - 246 * p.z() / (radius * r)) / 1024};
    }
    void tri(Vertex a, Vertex b, Vertex c, V normal) {
        if (V::dotProduct(V::crossProduct(c.p - a.p, b.p - a.p), normal) < 0)
            std::swap(b, c);
        m.tri(a, b, c);
    }
    void quad(Vertex a, Vertex b, Vertex c, Vertex d, V normal) {
        tri(a, b, c, normal);
        tri(a, c, d, normal);
    }
    void band(V a, V b, V c, V d, int tile, V normal) {
        quad(flat(a, tile, 0, 0), flat(b, tile, 1, 0), flat(c, tile, 1, 1), flat(d, tile, 0, 1),
             normal);
    }
    // Metallic surfaces use the strip charts. Negative tile numbers select
    // planar sidewall or brake disc projection.
    void ring(float x, float ra, float y, float rb, int tile, int s) {
        for (int i = 0; i < 64; i++) {
            float a = i * tau / 64, b = (i + 1) * tau / 64;
            V p = pos(s * x, ra, a), q = pos(s * y, rb, a), h = pos(s * y, rb, b),
              k = pos(s * x, ra, b);
            V n = pos(s * (rb - ra), x - y, (a + b) / 2);
            if (tile >= 0)
                band(p, q, h, k, tile, n);
            else {
                auto uv = [&](V v) {
                    return radial(v, tile == -1, tile == -1 ? 1.f : spec.rim * .87f);
                };
                quad(uv(p), uv(q), uv(h), uv(k), n);
            }
        }
    }
    void cylinder(V center, float radius, float depth, int tile, int s, int count) {
        V out(s, 0, 0);
        for (int j = 0; j < count; j++) {
            V a = pos(0, radius, j * tau / count), b = pos(0, radius, (j + 1) * tau / count),
              top = center + depth * w * out;
            band(center + a, top + a, top + b, center + b, 1, a + b);
            auto cap = [&](V v) {
                return flat(top + v, tile, .5f + v.y() / (2 * r * radius),
                            .5f + v.z() / (2 * r * radius));
            };
            tri(cap({}), cap(a), cap(b), out);
        }
    }
    void build() {
        float lip = spec.rim;
        for (int i = 0; i < 64; i++) {
            auto tread = [&](int s, int j) {
                float a = j * tau / 64;
                return Vertex{pos(.82 * s, 1, a), (256.f + 247 * s) / 1024,
                              (518.f + 498 * (j - i + i % 8) / 8) / 1024};
            };
            quad(tread(-1, i), tread(1, i), tread(1, i + 1), tread(-1, i + 1),
                 pos(0, 1, (i + .5) * tau / 64));
        }
        // Rim barrel, spoke faces, hub and lug nuts are physical surfaces.
        ring(-.92, lip - .048, .92, lip - .048, 2, 1);
        for (int s : {-1, 1}) {
            ring(.94, lip, 1, .5 + .5 * lip, -1, s);
            ring(1, .5 + .5 * lip, .964, .96, -1, s);
            ring(.964, .96, .82, 1, -1, s);
            ring(.92, lip - .048, .99, lip - .025, 0, s);
            ring(.99, lip - .025, .94, lip, 4, s);
            ring(.045, .126, .045, lip * .87, -2, s);
            ring(.045, lip * .87, 0, lip * .87, 1, s);
            cylinder(pos(.04 * s, 0, 0), .224, .81, 1, s, 32);
            cylinder(pos(.85 * s, 0, 0), .185, .06, 0, s, 32);
            cylinder(pos(.91 * s, 0, 0), .1, .035, 2, s, 24);
            cylinder(pos(.945 * s, 0, 0), .084, .018, 3, s, 24);
            for (int i = 0; i < spec.bolts; i++) {
                float a = (i + .5f) * tau / spec.bolts + M_PI_2;
                cylinder(pos(.91 * s, .145, a), .031, .02, 2, s, 12);
                cylinder(pos(.93 * s, .145, a), .022, .035, 4, s, 6);
            }
            for (int i = 0; i < spec.spokes; i++) {
                float a = i * tau / spec.spokes + M_PI_2;
                float root = style == 2 ? .28f : style == 4 ? .245f : .15f;
                float tip = style == 2 ? .16f : style == 4 ? .085f : .05f;
                float offset = style == 3 ? (i % 2 ? -.091f : .091f) : 0;
                V q[] = {pos(.9 * s, .175, a - root), pos(.9 * s, .175, a + root),
                         pos(.955 * s, lip - .023, a + tip + offset),
                         pos(.955 * s, lip - .023, a - tip + offset)};
                band(q[0], q[1], q[2], q[3], 0, V(s, 0, 0));
                for (int j : {1, 3}) {
                    V p = q[j], t = q[(j + 1) % 4], back(-s * w * .29, 0, 0);
                    band(p, t, t + back, p + back, 5, pos(0, 1, a + (j == 1 ? 1 : -1) * M_PI_2));
                }
            }
            if (style == 2)
                for (int i = 0; i < 24; i++)
                    cylinder(pos(.99 * s, lip - .025f, i * tau / 24), .014, .045, 4, s, 6);
        }
    }
};
} // namespace
Mesh wheelMesh(J c, bool rear) {
    int style = staggered(c) ? 4 : c["style"].toInt();
    static QMap<int, QImage> cache;
    if (!cache.contains(style))
        cache[style] = materials(style);
    float radius = val(c, "radius");
    float halfWidth = style == 4 ? radius / .358 * (rear ? rearHalfWidth : frontHalfWidth)
                                 : radius * (style == 1   ? .415
                                             : style == 2 ? .35
                                                          : .38);
    Wheel wheel{{{}, cache[style]}, radius, halfWidth, profile(style), style};
    wheel.build();
    return wheel.m;
}
