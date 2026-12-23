#include "design.h"
#include <QPainter>
#include <assimp/Importer.hpp>
#include <assimp/postprocess.h>
#include <assimp/scene.h>

static Mesh native(QString file) {
    QByteArray bytes = read(file);
    QTextStream in(&bytes);
    QString header = in.readLine().trimmed();
    bool uv = header == "OFF2";
    check(uv || header == "OFF", "Expected OFF or OFF2");
    Mesh m;
    if (uv) {
        m.image.load(QFileInfo(file).dir().filePath(in.readLine().trimmed()));
        check(!m.image.isNull(), "Missing OFF2 texture");
    } else {
        m.image = QImage(256, 256, QImage::Format_RGB32);
        m.image.fill(Qt::gray);
    }
    int n = 0, f = 0, edges = 0;
    in >> n >> f >> edges;
    check(n > 2 && n <= 300000 && f > 0 && f <= 100000, "Invalid OFF counts");
    QVector<Vertex> v(n);
    for (auto &a : v) {
        in >> a.p[0] >> a.p[1] >> a.p[2];
        if (uv)
            in >> a.u >> a.v;
    }
    in.readLine();
    for (int i = 0; i < f; ++i) {
        QString line = in.readLine().simplified();
        if (line.isEmpty() && !in.atEnd()) {
            --i;
            continue;
        }
        QTextStream row(&line);
        int count = 0;
        row >> count;
        check(count >= 3 && count < 8192, "Bad face");
        QVector<Vertex> face;
        for (int k = 0; k < count; k++) {
            int j = -1;
            row >> j;
            check(j >= 0 && j < n, "Invalid OFF index");
            face << v.at(j);
        }
        if (!uv) {
            float r = .7, g = .7, b = .7;
            if (!row.atEnd())
                row >> r >> g >> b;
            int x = (i % 64) * 4, y = (i / 64 % 64) * 4;
            QPainter p(&m.image);
            p.fillRect(
                x, y, 4, 4,
                QColor::fromRgbF(qBound(0.f, r, 1.f), qBound(0.f, g, 1.f), qBound(0.f, b, 1.f)));
            for (auto &a : face) {
                a.u = (x + 2) / 256.f;
                a.v = (y + 2) / 256.f;
            }
        }
        for (int k = 2; k < count; k++)
            m.tri(face[0], face[k - 1], face[k]);
        check(m.verts.size() <= 300000, "Limit imported models to 100,000 triangles");
    }
    return m;
}
static Mesh external(QString path) {
    Assimp::Importer reader;
    const auto *scene =
        reader.ReadFile(path.toStdString(), aiProcess_PreTransformVertices | aiProcess_Triangulate |
                                                aiProcess_SortByPType | aiProcess_FlipWindingOrder |
                                                aiProcess_FlipUVs);
    check(scene && scene->HasMeshes(), reader.GetErrorString());
    int cells = ceil(sqrt(scene->mNumMaterials));
    check(cells > 0 && cells <= 8, "Use at most 64 materials");
    int size = 2048 / cells;
    Mesh m;
    m.image = QImage(2048, 2048, QImage::Format_RGB32);
    m.image.fill(Qt::white);
    QPainter paint(&m.image);
    for (unsigned i = 0; i < scene->mNumMaterials; ++i) {
        auto mat = scene->mMaterials[i];
        aiString name;
        aiColor3D col(.72, .72, .72);
        mat->Get(AI_MATKEY_COLOR_DIFFUSE, col);
        QRect rect(i % cells * size, i / cells * size, size, size);
        paint.fillRect(rect, QColor::fromRgbF(col.r, col.g, col.b));
        if (mat->GetTexture(aiTextureType_BASE_COLOR, 0, &name) == AI_SUCCESS ||
            mat->GetTexture(aiTextureType_DIFFUSE, 0, &name) == AI_SUCCESS) {
            QImage tex;
            if (auto t = scene->GetEmbeddedTexture(name.C_Str())) {
                if (!t->mHeight)
                    tex.loadFromData((const uchar *)t->pcData, t->mWidth);
                else
                    tex = QImage((const uchar *)t->pcData, t->mWidth, t->mHeight,
                                 QImage::Format_ARGB32)
                              .copy();
            } else
                tex.load(QFileInfo(path).dir().filePath(QString::fromUtf8(name.C_Str())));
            check(!tex.isNull(), "Cannot load diffuse map " + QString::fromUtf8(name.C_Str()));
            paint.drawImage(rect, tex);
        }
    }
    paint.end();
    for (unsigned i = 0; i < scene->mNumMeshes; i++) {
        auto a = scene->mMeshes[i];
        int k = a->mMaterialIndex;
        for (unsigned j = 0; j < a->mNumFaces; j++) {
            auto face = a->mFaces[j];
            if (face.mNumIndices != 3)
                continue;
            for (int n = 0; n < 3; n++) {
                auto idx = face.mIndices[n];
                auto p = a->mVertices[idx];
                auto uv =
                    a->HasTextureCoords(0) ? a->mTextureCoords[0][idx] : aiVector3D(.5, .5, 0);
                auto map = [&](int offset, float x) {
                    return (offset * size + 1 + qBound(0.f, x, 1.f) * (size - 2)) / 2048.f;
                };
                m.verts.append({V(p.x, -p.z, p.y), map(k % cells, uv.x), map(k / cells, uv.y)});
            }
            check(m.verts.size() <= 300000, "Limit imported models to 100,000 triangles");
        }
    }
    return m;
}
J importModel(QString path) {
    Mesh m = path.endsWith(".off", Qt::CaseInsensitive) ? native(path) : external(path);
    QByteArray data, png;
    QDataStream out(&data, QIODevice::WriteOnly);
    out.setFloatingPointPrecision(QDataStream::SinglePrecision);
    for (auto v : m.verts)
        out << v.p << v.u << v.v;
    QBuffer buf(&png);
    buf.open(QIODevice::WriteOnly);
    check(m.image.save(&buf, "PNG"), "Cannot encode texture");
    J obj{{"name", QFileInfo(path).fileName()},
          {"vertices", QString::fromLatin1(data.toBase64())},
          {"png", QString::fromLatin1(png.toBase64())}};
    decodeModel(obj);
    return obj;
}
Mesh decodeModel(J obj) {
    auto unpack = [&](QString k) { return QByteArray::fromBase64(obj[k].toString().toLatin1()); };
    Mesh m;
    QByteArray data = unpack("vertices");
    check(data.size() > 0 && data.size() % 60 == 0 && data.size() <= 6000000,
          "Invalid triangle data");
    QDataStream in(data);
    in.setFloatingPointPrecision(QDataStream::SinglePrecision);
    V lo(1e20, 1e20, 1e20), hi = -lo;
    while (!in.atEnd()) {
        Vertex a;
        in >> a.p >> a.u >> a.v;
        check(in.status() == QDataStream::Ok &&
                  std::isfinite(a.p.length() + std::abs(a.u) + std::abs(a.v)),
              "Invalid vertex");
        for (int k = 0; k < 3; k++) {
            lo[k] = std::min(lo[k], a.p[k]);
            hi[k] = std::max(hi[k], a.p[k]);
        }
        m.verts << a;
    }
    for (int k = 0; k < 3; k++)
        check(hi[k] - lo[k] > .000001, "Model needs three dimensions");
    check(m.image.loadFromData(unpack("png"), "PNG"), "Invalid embedded texture");
    return m;
}
