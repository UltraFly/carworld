#include "design.h"
#include <QPainter>
#include <QImageWriter>
#include <array>
#include <charconv>
#include <map>
#include <set>
static QImage palette(J c) {
    QColor paint(c["paint"].toString());
    int style = val(c, "style");
    static const QImage detail(STUDIO_ROOT "/editor/materials/trim.png");
    check(!detail.isNull(), "Missing trim texture");
    QImage im(2048, 2048, QImage::Format_RGB32);
    im.fill(paint);
    QPainter p(&im);
    p.setRenderHints(QPainter::Antialiasing | QPainter::SmoothPixmapTransform);
    auto finish = [&](int y, int height) {
        QLinearGradient g(0, y, 0, y + height);
        g.setColorAt(0, paint.lighter(138));
        g.setColorAt(.16, paint.lighter(115));
        g.setColorAt(.2, paint.lighter(155));
        g.setColorAt(.215, paint.darker(123));
        g.setColorAt(.55, paint);
        g.setColorAt(.85, paint.darker(153));
        g.setColorAt(1, paint.darker(225));
        p.fillRect(0, y, 2048, height, g);
    };
    finish(0, 500);
    for (int s : {-1, 1}) {
        if (style == 1)
            p.fillRect(0, 240 + s * 36, 2048, 32, Qt::white);
        p.setPen(QPen(paint.darker(170), 3));
        p.drawLine(1540, 256 + 148 * s, 1998, 256 + 115 * s);
    }
    float span = 1966 * val(c, "base") / val(c, "length") -
                 3932 * val(c, "radius") / val(c, "length") * 1.15;
    for (int i : {0, 1}) {
        p.save();
        p.translate(1024, 512 + i * 492);
        QLinearGradient g(0, 0, 0, 450);
        g.setColorAt(0, paint.lighter(145));
        g.setColorAt(.16, paint.lighter(112));
        g.setColorAt(.2, paint.lighter(150));
        g.setColorAt(.215, paint.darker(133));
        g.setColorAt(.51, paint);
        g.setColorAt(.79, paint.darker(160));
        g.setColorAt(1, paint.darker(230));
        p.fillRect(-1024, -11, 2048, 489, g);
        p.setPen(QPen(paint.darker(230), 3));
        for (int j : {-1, 0, 1}) {
            if (j == 0 && style <= 1)
                continue;
            int x = j * span * .49;
            p.drawLine(x, 0, x, 324);
            if ((i ? j < 1 : j > -1)) {
                p.setBrush(QColor("#18212a"));
                p.drawRoundedRect(x + (i ? 20 : -90), 57, 70, 14, 7, 7);
                p.fillRect(x + (i ? 25 : -85), 57, 60, 4, paint.lighter(185));
            }
        }
        p.fillRect(-1024, 286, 2048, style == 2 ? 112 : 34, QColor("#1a2129"));
        p.fillRect(-1024, 288, 2048, 5, QColor("#99a1aa"));
        if (style == 0) {
            p.fillRect(-95, 93, 190, 166, Qt::white);
            p.setPen(Qt::black);
            QFont f("DejaVu Sans");
            f.setBold(true);
            f.setPixelSize(126);
            p.setFont(f);
            p.drawText(QRect(-95, 93, 190, 166), Qt::AlignCenter, "27");
        }
        p.restore();
    }
    finish(1480, 310);
    // Material swatches for glass, lights and trim, below the end panels.
    QColor colors[] = {paint,     paint.darker(126), "#14283d",          "#20262f",
                       "#d8e9ed", "#ff3930",         "#fff7c0",          "#ffae32",
                       "#080e15", "#8693a0",         paint.lighter(123), "#eaeef0"};
    for (int i = 0; i < 12; i++) {
        QLinearGradient g(0, 1792, 0, 2048);
        g.setColorAt(0, colors[i].lighter(i == 2 ? 290 : 148));
        g.setColorAt(.45, colors[i].lighter(118));
        g.setColorAt(.48, colors[i]);
        g.setColorAt(1, colors[i].darker(170));
        p.fillRect(i * 128, 1792, 128, 256, g);
    }
    int w = detail.width() / 2, h = detail.height() / 2;
    for (int j = 0; j < 4; j++)
        p.drawImage(QRect(QList<int>{6, 5, 8, 3}[j] * 128, 1792, 128, 256), detail,
                    QRect(j % 2 * w + 12, j / 2 * h + 12, w - 24, h - 24));
    return im;
}
Mesh bodyMesh(J c) {
    float x = val(c, "width") / 2, y = val(c, "length") / 2, h = val(c, "height"),
          r = val(c, "radius");
    int style = val(c, "style");
    float floor = r * .56;
    if (c.contains("model")) {
        Mesh m = decodeModel(c["model"].toObject());
        A size = c["model"].toObject()["nativeSize"].toArray();
        if (!size.isEmpty()) {
            // Keep the source ground plane and origin for axle-aligned imports.
            V scale = V(x * 2, y * 2, h) / V(size[0].toDouble(), size[1].toDouble(), size[2].toDouble());
            for (auto &v : m.verts)
                v.p *= scale;
            return m;
        }
        V lo = m.verts.first().p, hi = lo;
        for (auto v : m.verts)
            for (int j = 0; j < 3; j++) {
                lo[j] = std::min(lo[j], v.p[j]);
                hi[j] = std::max(hi[j], v.p[j]);
            }
        for (auto &v : m.verts)
            v.p = (v.p - lo) / (hi - lo) * V(x * 2, y * 2, h - floor) - V(x, y, -floor);
        return m;
    }
    Mesh m;
    m.image = palette(c);
    bool suv = style == 2, gt = style == 1, hatch = style == 0;
    auto box = [&](float a, float b, float z, float w, float l, float height, int tile) {
        m.box(V(a * x, b * y, z), V(w * x, 0, 0), V(0, l * y, 0), up * height, tile);
    };
    float belt = h * (gt ? .68 : .57);
    // Cross sections run from the rear sill up the left side and across the roof.
    auto section = [&](float pos, float width, float bottom, float top, float inset) {
        QVector<V> ring;
        for (auto p : {QPointF(-.93, 0), QPointF(-1, .22), QPointF(-1, .79), QPointF(-inset, 1),
                       QPointF(inset, 1), QPointF(1, .79), QPointF(1, .22), QPointF(.93, 0)})
            ring << V(p.x() * x * width, pos * y, bottom + p.y() * (top - bottom));
        return ring;
    };
    auto join = [&](QVector<V> a, QVector<V> b, bool windows) {
        for (int i = 0; i < 8; i++) {
            int j = (i + 1) % 8;
            m.quad(a[i], b[i], b[j], a[j],
                   windows ? (i == 3 ? 0 : 2)
                           : (i == 0 || i == 6 ? 1
                              : i == 7         ? 3
                                               : 0));
        }
    };
    float back = suv ? -.93 : hatch ? -.86 : -.66, roof = suv ? -.83 : hatch ? -.69 : -.39;
    float lead = gt ? .06 : suv ? .26 : .18;
    auto bottom = [&](float y0) { return section(y0, .91, belt * .91, belt + .015, .99); };
    auto top = [&](float y0) { return section(y0, .765, h - .07, h, .94); };
    join(bottom(back), top(roof), true);
    join(top(roof), top(lead), true);
    join(top(lead), bottom(.55), true);
    // Close the sloped cabin sides and glass with raised pillars.
    for (int s : {-1, 1}) {
        V a(s * x * .92, back * y, belt - .02), b(s * x * .77, roof * y, h - .05),
            d(s * x * .92, .55 * y, belt - .02), e(s * x * .77, lead * y, h - .05);
        if (s == 1)
            m.quad(a, b, e, d, 2);
        else
            m.quad(d, e, b, a, 2);
        for (float t : {.02f, .56f, .98f}) {
            V base = (1 - t) * a + t * d, tip = (1 - t) * b + t * e;
            m.box((base + tip) / 2, V(.032, 0, 0), V(0, .045, 0), (tip - base) / 2, 3);
        }
        box(.99 * s, .32, belt + .09, .12, .046, .054, 1);
        box(s * .66, -1.006, belt * .76, .22, .016, .063, 5);
        box(s * .66, 1.006, belt * (gt ? .56 : .7), .2, .015, .055, 6);
        box(s * .91, 0, floor + .022, .04, .34, .042, 3);
        box(s * .33, -1.02, floor + .076, .075, .038, .045, 8);
        if (gt || hatch)
            box(s * .6, -.89, belt + .1, .036, .035, .15, 3);
        if (suv)
            box(s * .68, -.29, h + .03, .035, .51, .04, 3);
    }
    // Continuous roof and windshields.
    auto glass = [&](float p, float w, float z, float q, float v, float k, int tile) {
        m.quad(V(-x * w, y * p, z), V(-x * v, y * q, k), V(x * v, y * q, k), V(x * w, y * p, z),
               tile);
    };
    glass(back, .91, belt + .024, roof, .75, h + .005, 2);
    glass(roof, .75, h + .005, lead, .75, h + .005, 0);
    glass(lead, .75, h + .005, .55, .91, belt + .024, 2);
    box(0, 1.008, (belt * .65 + floor) / 2, .4, .02, .094, 8);
    box(0, -1.015, floor + .148, .19, .015, .059, 4);
    box(0, -.999, floor + .03, .91, .036, .044, 3);
    box(0, .992, floor + .015, .94, .06, .034, 3);
    if (gt || hatch)
        box(0, -.89, belt + .26, .99, .085, .035, 3);
    if (hatch)
        for (int k = -2; k <= 2; k++)
            box(k * .18, 1.03, belt + .014, .077, .022, .066, 6);
    if (gt)
        for (int s : {-1, 1})
            box(s * .13, (lead + roof) / 2, h + .012, .06, (lead - roof) / 2, .005, 11);
    if (suv)
        for (int k = -3; k <= 3; k++)
            box(k * .106, 1.034, (belt * .65 + floor) / 2, .023, .01, .095, 9);
    if (style == 3)
        box(0, -.96, belt * .95, .89, .043, .034, 1);
    auto swatch = [&](int start) {
        for (int i = start; i < m.verts.size(); i++)
            m.verts[i].v = .879f + .117f * m.verts[i].v;
    };
    swatch(0);
    // Project the unbroken side panels and bonnet onto three long charts.
    float halfBase = val(c, "base") / 2;
    float clearance = r * 1.105;
    auto ring = [&](float t) {
        float w = x * (1 - .1 * std::pow(std::abs(t), 7));
        float distance = std::abs(std::abs(t * y) - halfBase);
        float arch = clearance * clearance - distance * distance;
        float z = arch > 0 ? r + std::sqrt(arch) : floor;
        float deck = belt * (1 - (gt ? .29f : .135f) * std::pow(std::max(t, 0.f), 8) -
                             .08 * std::pow(std::max(-t, 0.f), 6));
        deck = std::max(deck, z + .052f);
        QVector<V> points;
        for (int s : {-1, 1}) {
            points << V(s * w * .65, t * y, z) << V(s * w, t * y, z)
                   << V(s * w * 1.015, t * y, z + (deck - z) * .72)
                   << V(s * w * .965, t * y, deck - .018) << V(s * w * .9, t * y, deck);
        }
        return points;
    };
    auto project = [&](V a, int panel) {
        float t = a.y() / y;
        if (panel < 2)
            return Vertex{a, .5f + (panel ? 1 : -1) * .48f * t,
                          (panel ? .49f : .25f) + .22f * (std::max(0.f, 1 - a.z() / belt))};
        if (panel == 2)
            return Vertex{a, .5f + .48f * t, .125f + .112f * a.x() / x};
        float height = ring(panel == 3 ? 1 : -1)[4].z();
        return Vertex{a, (panel == 3 ? .25f : .75f) + .235f * a.x() / x,
                      .863f - .134f * (a.z() - floor) / std::max(.01f, height - floor)};
    };
    auto face = [&](V a, V b, V d, V e, int panel, V normal) {
        if (V::dotProduct(V::crossProduct(d - a, b - a), normal) < 0)
            std::swap(b, e);
        if (panel < 0) {
            int start = m.verts.size();
            m.quad(a, b, d, e, 3);
            swatch(start);
        } else {
            auto A = project(a, panel), B = project(b, panel), C = project(d, panel),
                 D = project(e, panel);
            m.tri(A, B, C);
            m.tri(A, C, D);
        }
    };
    auto a = ring(-1);
    for (int k = 1; k <= 160; k++) {
        auto b = ring(k / 80.f - 1);
        for (int s : {0, 1}) {
            for (int i = 5 * s; i < 5 * s + 4; i++)
                face(a[i], b[i], b[i + 1], a[i + 1], i == 5 * s ? -1 : s,
                     i == 5 * s ? -up : V(2 * s - 1, 0, 0));
        }
        face(a[4], b[4], b[9], a[9], 2, up);
        face(a[0], b[0], b[5], a[5], -1, -up);
        a = b;
    }
    for (int s : {-1, 1}) {
        auto end = ring(s);
        for (int i = 1; i < 4; i++)
            face(end[i], end[i + 1], end[i + 6], end[i + 5], s == 1 ? 3 : 4, V(0, s, 0));
    }
    return m;
}
namespace {
// CarWorld averages face normals at each index. Only share matching corners
// on nearly coplanar faces, keeping creases and UV seams separate.
struct Corner {
    Vertex vertex;
    V normal;
    int previous;
};

void writeVehicleMesh(const Mesh &mesh, const QString &path, bool compressTextures) {
    std::map<std::array<float, 5>, int> last;
    QVector<Corner> corners;
    QVector<int> indices;
    indices.reserve(mesh.verts.size());
    const float cosLimit = std::cos(qDegreesToRadians(4.f));
    // Rounding a very thin triangle can rotate its normal or collapse it.
    // Keep every copy of a sensitive position exact, including across UV seams.
    using Position = std::array<float, 3>;
    std::set<Position> precise;
    auto position = [](V p) { return Position{p.x(), p.y(), p.z()}; };
    for (int i = 0; i < mesh.verts.size(); i += 3) {
        const auto &v = mesh.verts;
        const V a = v[i + 2].p - v[i].p, b = v[i + 1].p - v[i].p;
        const V cross = V::crossProduct(a, b);
        const float area = cross.length();
        const float longest = std::max({a.length(), b.length(), (a - b).length()});
        if (area < .0005f * longest)
            for (int j = i; j < i + 3; ++j)
                precise.insert(position(v[j].p));
        const V normal = area > 0 ? cross / area : V();
        for (int j = i; j < i + 3; ++j) {
            const Vertex &a = v[j];
            const std::array<float, 5> key{a.p.x(), a.p.y(), a.p.z(), a.u, a.v};
            int &head = last.try_emplace(key, -1).first->second;
            int k = head;
            while (k >= 0 && V::dotProduct(corners[k].normal, normal) < cosLimit)
                k = corners[k].previous;
            if (k < 0) {
                k = corners.size();
                corners.append({a, normal, head});
                head = k;
            }
            indices.append(k);
        }
    }

    const QString png = QFileInfo(path).completeBaseName() + ".png";
    QByteArray data = "OFF2\n" + png.toUtf8() + "\n";
    data += QByteArray::number(corners.size()) + ' ' + QByteArray::number(indices.size() / 3) + " 0\n";
    auto number = [](float x, int decimals) {
        char buf[64];
        if (decimals < 0) {
            auto result = std::to_chars(buf, buf + sizeof buf, x);
            return QByteArray(buf, result.ptr - buf);
        }
        auto end = std::to_chars(buf, buf + sizeof buf, std::abs(x),
                                 std::chars_format::fixed, decimals).ptr;
        while (end[-1] == '0') --end;
        if (end[-1] == '.') --end;
        if (end == buf + 1 && buf[0] == '0') return QByteArray("0");
        char *start = buf;
        if (*start == '0') ++start;
        QByteArray result(start, end - start);
        if (x < 0) result.prepend('-');
        return result;
    };
    for (const auto &corner : corners) {
        const Vertex &a = corner.vertex;
        const int precision = precise.count(position(a.p)) ? -1 : 6;
        data += number(a.p.x(), precision) + ' ' + number(a.p.y(), precision) + ' '
              + number(a.p.z(), precision) + ' ' + number(a.u, 5) + ' ' + number(a.v, 5) + '\n';
    }
    for (int i = 0; i < indices.size(); i += 3) {
        data += "3 " + QByteArray::number(indices[i]) + ' ' + QByteArray::number(indices[i + 1])
              + ' ' + QByteArray::number(indices[i + 2]);
        // Textured faces ignore RGB. Keep the final tuple for the loader's EOF lookahead.
        data += i + 3 == indices.size() ? " 1 1 1\n" : "\n";
    }
    save(path, data);
    QImageWriter writer(QFileInfo(path).dir().filePath(png), "png");
    if (compressTextures)
        writer.setCompression(100);
    check(writer.write(mesh.image), "Cannot save " + png);
}
} // namespace

QString vehicleStem(const J &car) {
    // Project labels can contain spaces or path separators. Keep filenames local.
    QString stem = car["name"].toString().toLower().remove(QRegularExpression("[^a-z0-9]"));
    check(!stem.isEmpty(), "Vehicle name needs a letter or digit");
    return stem;
}
void exportCar(J c, QString dir, bool compressTextures) {
    const QString name = vehicleStem(c);
    const QString base = dir + "/" + name;
    check(QDir().mkpath(dir), "Cannot create vehicle directory");
    writeVehicleMesh(bodyMesh(c), base + ".off", compressTextures);
    writeVehicleMesh(wheelMesh(c), base + "-wheel.off", compressTextures);
    double mass = val(c, "mass"), spring = val(c, "spring"), travel = val(c, "travel");
    // Lower the hatch's inertial origin without changing ride height or wheel travel.
    const double cgHeight = val(c, "height") * c["cgRatio"].toDouble(c["style"].toInt() == 0 ? .29 : .36);
    double sag = mass * 9.8 / (4 * spring), mount = cgHeight + sag;
    check(sag < travel, "Increase spring stiffness or suspension travel before driving.");
    QByteArray data;
    QTextStream out(&data);
    out << "<CWVehicle ModelFile=\"data/Vehicles/" << name << ".off\" ModelPos=\"0 " << bodyOffset(c) << " " << sag - mount
        << "\" ModelScale=\"1 1 1\"\n"
        << " InitPos=\"0 0 " << mount + .24 << "\" Mass=\"" << mass << "\" MassDistrib=\""
        << mass * 1.48 << "\" RedLine=\"8000\" MaxTorque=\"100\" Friction=\"0.61\">\n";
    for (int axle : {1, -1})
        for (int side : {-1, 1}) {
            // The wheel includes both faces. Only the rear width differs on staggered cars.
            const double scale = axle < 0 && staggered(c) ? rearHalfWidth / frontHalfWidth : 1;
            out << " <CWWheel ModelFile=\"data/Vehicles/" << name << "-wheel.off\" ModelPos=\"0 0 0\" "
                << "ModelScale=\"" << QString::number(scale, 'g', 9) << " 1 1\"\n"
                << " RelPos=\"" << side * val(c, "track") / 2 << " " << axle * val(c, "base") / 2
                << " " << -mount << "\" SpringStiffness=\"" << spring << "\" MaxTravel=\""
                << -travel << "\" MaxLoad=\"" << mass * 5 << "\" WheelRadius=\"" << val(c, "radius")
                << "\" DamperCompression=\"" << val(c, "damping") << "\" DamperRebound=\""
                << val(c, "damping") * 1.15 << "\" Grip=\"" << val(c, "grip") << "\" AccelFactor=\""
                << val(c, "drive") << "\" BrakeFactor=\"" << val(c, "brake") << "\" SteerFactor=\""
                << (axle > 0 ? val(c, "steer") : 0) << "\" LockUp=\"" << (axle < 0 ? 1 : 0)
                << "\">\n </CWWheel>\n";
        }
    out << "</CWVehicle>\n";
    out.flush();
    save(base + ".vhc", data);
}
