#include "design.h"
#include "layout.h"
#include <assimp/Importer.hpp>
#include <assimp/postprocess.h>
#include <assimp/scene.h>
#include <meshoptimizer.h>
QString files[] = {"cars/rs1-kafka-color/rs1-kafka-color.ac",
                   "cars/sc-murasama-m35/sc-murasama-m35.ac", "range.glb", "bmw.glb"};
QString names[] = {"Kafka", "Murasama", "Range Rover", "BMW"};
float base[] = {2.58, 2.64, 2.9375, 2.995}, centre[] = {-.08, .03, .1385, .124},
      tracks[] = {1.54, 1.56, 1.589, 1.605}, radii[] = {.33, .33, .411, .337};
int id;
map<int, QImage> tex;
QImage lens;
map<QString, QImage> images;
void walk(aiNode *n, const aiScene *s, aiMatrix4x4 mat = {}) {
    mat = mat * n->mTransformation;
    QString label = n->mName.C_Str();
    for (unsigned k = 0; k < n->mNumMeshes; k++) {
        auto m = s->mMeshes[n->mMeshes[k]];
        auto material = s->mMaterials[m->mMaterialIndex];
        QString name = material->GetName().C_Str();
        int no = label.mid(7).toInt();
        if ((id == 2 && (no >= 24 || no == 4 || no == 22)) ||
            (id == 3 && (no >= 405 || name.contains("Normal_Clear"))) ||
            label.startsWith("rwing_med") || label.startsWith("rwing_sm"))
            continue;
        int type = 0;
        aiString path;
        material->GetTexture(aiTextureType_DIFFUSE, 0, &path);
        QString key = path.C_Str();
        if (!key.isEmpty()) {
            if (!images.count(key)) {
                auto t = s->GetEmbeddedTexture(path.C_Str());
                QImage image = t ? QImage::fromData((uchar *)t->pcData, t->mWidth)
                                 : QImage(QFileInfo(files[id]).dir().filePath(key));
                check(!image.isNull(), "missing " + key);
                images[key] = image.convertToFormat(QImage::Format_ARGB32);
            }
            type = m->mMaterialIndex + 20;
            tex[type] = images[key];
        }
        if (label == "WI_rear" || label == "WI_side" || label == "WI_fr" || label == "WI_front" ||
            name == "Glass" || name.contains("WindowFront"))
            type = 7;
        if (name == "Car_Paint" || name == "bM_CarPaint_Max1")
            type = 11;
        if (name.contains("Red") || name == "Tail_Light" || label == "WI_rlgt")
            type = 2;
        if (name == "Metalic" || name.contains("Chrome") || name.contains("Mirror"))
            type = 3;
        if (name == "Head_Light" || label == "WI_headlgt" || label == "WI_flgt")
            type = 4;
        if (name == "Yellow_Glass" || name.contains("Orange"))
            type = 5;
        if (name == "Carbon" || name == "Tyre")
            type = 0;
        if (name.contains("Nickel") || name == "Plastic")
            type = 6;
        vector<unsigned> idx;
        for (unsigned i = 0; i < m->mNumFaces; i++) {
            auto f = m->mFaces[i];
            if (f.mNumIndices == 3)
                idx.insert(idx.end(), f.mIndices, f.mIndices + 3);
        }
        if (id == 2 && idx.size() > 12000) {
            float rate = type == 11 ? .22f : type == 6 ? .053f : .13f;
            auto count = meshopt_simplify(idx.data(), idx.data(), idx.size(), &m->mVertices->x,
                                          m->mNumVertices, 12, idx.size() * rate, .012);
            if (count > idx.size() * rate * 1.6f)
                count =
                    meshopt_simplifySloppy(idx.data(), idx.data(), count, &m->mVertices->x,
                                           m->mNumVertices, 12, idx.size() * rate, .006, nullptr);
            idx.resize(count);
        }
        for (int j = 0; j < int(idx.size()); j += 3) {
            Face f;
            f.mat = type;
            for (int a = 0; a < 3; a++) {
                auto l = idx[j + (a ? 3 - a : 0)];
                auto v = mat * m->mVertices[l];
                auto q = m->HasTextureCoords(0) ? m->mTextureCoords[0][l] : aiVector3D();
                f.source[a] = P(q.x, 1 - q.y);
                float y = id == 3 ? v.z * 100 : v.x;
                float x = id == 3 ? -v.x : v.z;
                f.p[a] = V((x + (id == 2 ? .3328f : 0)) * (id == 3 ? 100 : 1), y - centre[id],
                           v.y * (id == 3 ? 100 : 1) - (id == 2   ? .0164
                                                        : id == 3 ? .011
                                                                  : 0));
            }
            if (V::crossProduct(f.p[2] - f.p[0], f.p[1] - f.p[0]).length() > 1e-7)
                fs.push_back(f);
        }
    }
    for (unsigned i = 0; i < n->mNumChildren; i++)
        walk(n->mChildren[i], s, mat);
}
QRgb paint(int m, V n, V pos, P uv) {
    float h = n.z(), gloss = exp(-pow((h - .22) * 10, 2)), sky = clamp(.5f + h * 1.7f, 0.f, 1.f);
    V c(26, 30, 36);
    if (m >= 20) {
        auto &im = tex.at(m);
        auto pix = im.pixel(int((uv.x() - floor(uv.x())) * im.width()) % im.width(),
                            int((uv.y() - floor(uv.y())) * im.height()) % im.height());
        c = V(qRed(pix), qGreen(pix), qBlue(pix));
        if (qAlpha(pix) < 30)
            c = V(18, 23, 30);
    }
    if (m == 11)
        c = id == 2 ? V(190, 103, 49) : V(38, 85, 177);
    if (m == 11 || m >= 20)
        c = c * (.83 + .28 * sky) + V(42, 52, 61) * gloss + V(12, 18, 24) * sky;
    float x = abs(pos.x()), y = pos.y(), z = pos.z();
    auto beam = [](float d, float w) { return expf(-d * d / (w * w)); };
    if (m == 7) {
        float t = clamp((z - (id == 2 ? 1.23f : .72f)) * 1.28f, 0.f, 1.f);
        c = V(11, 19, 32) + V(49, 72, 97) * t +
            V(16, 21, 29) * beam(z + .15 * x + .05 * y - (id == 2 ? 1.77 : 1.26), .072);
    }
    if (m == 11) {
        float belt = id == 2 ? 1.22f : 1.0f;
        float crease = z - belt + .042 * y;
        float line = beam(crease, .024) * clamp((x - .6f) * 4, 0.f, 1.f);
        float hood = beam(x - .52 + .10 * (y - 1.6), .055) * clamp((y - 1.1f) * 2, 0.f, 1.f) *
                     clamp(h * 1.6f, 0.f, 1.f);
        c = (id == 2 ? V(177, 89, 37) : V(28, 66, 156)) *
                (.73f + .22f * sky + .13f * clamp(z - .35f, 0.f, 1.f)) +
            V(36, 47, 63) * (.38f * gloss + .46f * sky + line + hood);
    }
    if (m == 2)
        c = V(188, 9, 16) + V(52, 30, 25) * (gloss + .5 * sin(190 * pos.z()));
    if (m == 3)
        c = V(76, 84, 95) + V(155, 160, 169) * sky;
    if (m == 4) {
        float u = id == 0   ? (x - .56f) + .23f * (y - 1.84f)
                  : id == 1 ? (x - .68f) + .36f * (y - 1.88f)
                            : (x - .92f) + .28f * (y - 2.05f);
        float v = id == 0   ? .525f - z
                  : id == 1 ? .40f * (y - 1.88f) - .74f * (z - .595f)
                            : 1.05f - z;
        float radius = id == 2 ? .067 : .079;
        c = V(27, 36, 49) + V(48, 57, 63) * beam(v, .045);
        for (int j : {0, 1}) {
            float a = u + j * .14f, b = v + .012 * j;
            float r = hypot(a, b) / radius;
            if (r < 1) {
                auto rgb = lens.pixel(int((.5f + .46f * a / radius) * lens.width() / 2),
                                      int((.5f + .46f * b / radius) * lens.height() / 2));
                c = V(qRed(rgb), qGreen(rgb), qBlue(rgb)) * .83 + V(12, 17, 24);
            }
        }
        c += V(169, 207, 234) * (beam(v - .074f, .007f) + .8f * beam(u - .083f, .007f));
    }
    if (m == 5)
        c = V(245, 157, 34);
    if (m == 6)
        c = V(43, 48, 54) + V(24, 27, 32) * sky;
    c *= 1.24f + .04f * h;
    return qRgb(clamp(int(c.x()), 0, 255), clamp(int(c.y()), 0, 255), clamp(int(c.z()), 0, 255));
}
int main(int argc, char **argv) {
    QGuiApplication app(argc, argv);
    lens.load(STUDIO_ROOT "/editor/materials/trim.png");
    check(!lens.isNull(), "trim");
    J p = presets();
    A cars = p["cars"].toArray();
    for (id = 0; id < 4; id++) {
        QString dir = QString::number(id + 1);
        QDir().mkpath(dir);
        if (argc == 1 || app.arguments().contains(dir)) {
            fs.clear();
            tex.clear();
            images.clear();
            Assimp::Importer reader;
            auto scene = reader.ReadFile(files[id].toStdString(),
                                         aiProcess_Triangulate | aiProcess_JoinIdenticalVertices);
            check(scene, reader.GetErrorString());
            walk(scene->mRootNode, scene);
            V lo(99, 99, 99), hi = -lo;
            for (auto &f : fs)
                for (V v : f.p)
                    for (int j = 0; j < 3; j++) {
                        lo[j] = min(lo[j], v[j]);
                        hi[j] = max(hi[j], v[j]);
                    }
            qInfo() << id << fs.size() << lo << hi << images.size();
            auto c = cars[id].toObject();
            float half = (hi.y() - lo.y()) * .5f, rad = val(c, "radius");
            for (auto &f : fs) {
                for (auto &v : f.p) {
                    float y = v.y(), a = base[id] / 2;
                    if (abs(y) > a)
                        y = copysign(
                            a + (abs(y) - a) * (half - a) / ((y > 0 ? hi.y() : -lo.y()) - a), y);
                    v.setY(y * val(c, "base") / base[id]);
                    v.setX(v.x() * val(c, "track") / tracks[id]);
                    float z = v.z() * rad / radii[id];
                    if (z < rad * 1.6)
                        z = rad * .56f +
                            (z - lo.z() * rad / radii[id]) * (1.04f / (1.6f - lo.z() / radii[id]));
                    v.setZ(z);
                }
                direction(f);
            }
            float maxZ = hi.z() * rad / radii[id];
            layout(1.25, half * val(c, "base") / base[id], maxZ);
            QImage img(W, W, QImage::Format_RGB32);
            img.fill(QColor("#1c222b"));
            using Node = tuple<int, int, int, int>;
            map<Node, V> sums;
            auto key = [](int m, V p) {
                return Node(m, round(p.x() * 200), round(p.y() * 200), round(p.z() * 200));
            };
            auto normal = [](Face &f) { return V::normal(f.p[0], f.p[2], f.p[1]); };
            for (auto &f : fs)
                for (V p : f.p)
                    sums[key(f.mat, p)] += normal(f);
            for (auto &it : sums)
                it.second.normalize();
            vector<float> cost(W * W, 1.e20);
            for (auto &f : fs) {
                V normals[3];
                QPolygonF poly;
                for (int k = 0; k < 3; k++) {
                    normals[k] = sums[key(f.mat, f.p[k])];
                    poly << f.uv[k];
                }

                QRectF bounds = poly.boundingRect();
                P a = poly[0], b = poly[1], c = poly[2];
                double det = cross(b - a, c - a);
                if (fabs(det) < 1e-12)
                    continue;
                for (int y = int(bounds.top()) - 4; y <= bounds.bottom() + 4; y++)
                    for (int x = int(bounds.left()) - 4; x <= bounds.right() + 4; x++) {
                        if (x < 0 || y < 0 || x >= W || y >= W)
                            continue;
                        int idx = y * W + x;
                        P p(x + .5, y + .5);
                        double u = cross(p - a, c - a) / det, v = cross(b - a, p - a) / det, d = 0;
                        if (u < 0 || v < 0 || u + v > 1) {
                            if (cost[idx] == 0)
                                continue;
                            d = 1e10;
                            for (int k = 0; k < 3; k++) {
                                P x0 = poly[k], edge = poly[(k + 1) % 3] - x0;
                                double h =
                                    clamp(P::dotProduct(p - x0, edge) / P::dotProduct(edge, edge),
                                          0., 1.);
                                auto delta = p - x0 - edge * h;
                                double d2 = P::dotProduct(delta, delta);
                                if (d2 < d) {
                                    d = d2;
                                    u = k == 0 ? h : k == 1 ? 1 - h : 0;
                                    v = k == 1 ? h : k == 2 ? 1 - h : 0;
                                }
                            }
                        }
                        if (d > 16 || d >= cost[idx])
                            continue;
                        cost[idx] = d;
                        auto interp = [&](auto q) {
                            return q[0] * (1 - u - v) + q[1] * u + q[2] * v;
                        };
                        img.setPixel(x, y,
                                     paint(f.mat, interp(normals).normalized(), interp(f.p),
                                           interp(f.source)));
                    }
            }
            Mesh model;
            model.image = img;
            for (auto &f : fs)
                for (int k = 0; k < 3; k++) {
                    auto uv = f.uv[k] / W;
                    check(uv.x() > 0 && uv.y() > 0 && uv.x() < 1 && uv.y() < 1, "UV overflow");
                    model.verts << Vertex{f.p[k], float(uv.x()), float(uv.y())};
                }
            if (app.arguments().contains("textures"))
                img.save(dir + "/final.png");
            else
                model.write(dir + "/source.off");
        }
    }
    if (app.arguments().contains("textures"))
        return 0;
    for (id = 0; id < 4; id++) {
        QString dir = QString::number(id + 1);
        J c = cars[id].toObject();
        auto model = importModel(dir + "/source.off");
        model["name"] = names[id] + ".off";
        c["model"] = model;
        c["name"] = names[id];
        auto mesh = decodeModel(model);
        V lo(99, 99, 99), hi = -lo;
        for (auto a : mesh.verts)
            for (int j = 0; j < 3; j++) {
                lo[j] = min(lo[j], a.p[j]);
                hi[j] = max(hi[j], a.p[j]);
            }
        c["width"] = double(hi.x() - lo.x());
        c["length"] = double(hi.y() - lo.y());
        c["height"] = double(hi.z());
        cars[id] = c;
        exportCar(c, "data/Vehicles");
    }
    p["cars"] = cars;
    validate(p);
    save("Collection.cwstudio", QJsonDocument(p).toJson());
}
