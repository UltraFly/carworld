#include "design.h"
const QVector<Spec> params = {{"length", "Length · m", 2, 7, .05},
                              {"width", "Width · m", 1, 3, .05},
                              {"height", "Height · m", .8, 3, .05},
                              {"base", "Wheelbase · m", 1, 5, .05},
                              {"track", "Track · m", .8, 3, .05},
                              {"radius", "Tyre radius · m", .2, .65, .01},
                              {"mass", "Mass · kg", 450, 4000, 25},
                              {"spring", "Spring · N/m", 10000, 110000, 1000},
                              {"damping", "Damping · Ns/m", 500, 8500, 100},
                              {"grip", "Grip", .25, 2, .05},
                              {"drive", "Thrust / wheel · N", 200, 6500, 100},
                              {"brake", "Brakes / wheel · N", 500, 9000, 100},
                              {"steer", "Steering · rad", .1, .85, .025},
                              {"travel", "Travel · m", .15, .85, .01}};
J presets() {
    A roads, cars;
    auto add = [&](QString name, double width, QVector<V> points, QString car, QString color,
                   QVector<double> props) {
        int id = roads.size();
        A nodes;
        for (V p : points)
            nodes.append(A{p.x(), p.y(), p.z(), width, 0});
        roads.append(J{{"name", name}, {"style", id}, {"nodes", nodes}});
        J j{{"name", car}, {"style", id}, {"paint", color}};
        for (int i = 0; i < params.size(); ++i)
            j[params[i].key] = props.at(i);
        cars.append(j);
    };
    add("Switchback Pass", 9,
        {{0, 0, 0},
         {0, -60, 0},
         {64, -163, 4},
         {160, -128, 11},
         {254, -34, 22},
         {260, 78, 31},
         {197, 118, 36},
         {85, 86, 35},
         {74, 135, 32},
         {142, 191, 28},
         {120, 241, 24},
         {38, 226, 16},
         {-34, 144, 6},
         {0, 60, 0}},
        "Rally hatch", "#ed5034",
        {4.05, 1.81, 1.52, 2.52, 1.58, .34, 1120, 35000, 2500, 1.18, 2440, 4250, .46, .46});
    add("Apex Circuit", 14,
        {{0, 0, 0},
         {0, 120, 0},
         {0, 240, 0},
         {65, 314, 3},
         {203, 295, 5},
         {235, 220, 4},
         {160, 160, 1},
         {147, 89, 0},
         {241, 46, 0},
         {324, 90, 3},
         {402, 21, 3},
         {347, -98, 1},
         {215, -174, 0},
         {54, -193, 0},
         {0, -105, 0}},
        "GT coupe", "#18bfcd",
        {4.54, 1.98, 1.17, 2.73, 1.73, .34, 1280, 59000, 3450, 1.46, 3510, 5800, .35, .29});
    add("Red Mesa Trail", 8,
        {{0, 0, 0},
         {0, 55, 0},
         {44, 111, 8},
         {16, 190, 17},
         {67, 240, 19},
         {162, 212, 7},
         {185, 143, 3},
         {141, 62, 12},
         {216, -6, 20},
         {189, -100, 9},
         {106, -78, 5},
         {48, -118, 2},
         {0, -50, 0}},
        "Trail 4x4", "#f6aa26",
        {4.64, 2.03, 2.04, 2.85, 1.78, .45, 1730, 39000, 3200, 1.08, 2750, 4600, .51, .63});
    add("Vector Proving Ground", 22,
        {{0, 0, 0},
         {0, 95, 0},
         {0, 200, 0},
         {75, 275, 0},
         {170, 275, 0},
         {245, 200, 0},
         {245, 100, 0},
         {245, 0, 0},
         {245, -100, 0},
         {170, -175, 0},
         {75, -175, 0},
         {0, -100, 0}},
        "Sport sedan", "#8367ef",
        {4.82, 1.89, 1.48, 2.91, 1.64, .35, 1470, 42500, 2850, 1.21, 2710, 4900, .4, .41});
    for (int id : {0, 1}) {
        J r = roads[id].toObject();
        A nodes = r["nodes"].toArray();
        for (int i = 2; i < nodes.size() - 1; i++) {
            A p = nodes[i].toArray();
            V a = point(p) - point(nodes[i - 1].toArray()),
              b = point(nodes[i + 1].toArray()) - point(p);
            p[4] = qBound(
                -7.f, V::crossProduct(a.normalized(), b.normalized()).z() * (id ? 8.f : 4.f), 7.f);
            nodes[i] = p;
        }
        r["nodes"] = nodes;
        roads[id] = r;
    }
    return {{"version", 1}, {"roads", roads}, {"cars", cars}};
}
void validate(J project) {
    check(project["version"].toInt() == 1, "Expected a CarWorld Studio v1 project");
    for (QString key : {"roads", "cars"}) {
        A list = project[key].toArray();
        check(key == "roads" ? list.size() == 4 : !list.isEmpty(),
              "Expected four roads and at least one vehicle");
        for (auto item : list) {
            J j = item.toObject();
            int style = j["style"].toInt(-1);
            check(style >= 0 && style <= 3 && !j["name"].toString().isEmpty(), "Invalid design");
            if (key == "cars") {
                for (auto s : params)
                    check(j[s.key].isDouble() && val(j, s.key) >= s.lo && val(j, s.key) <= s.hi,
                          "Invalid " + QString(s.label));
                check(QColor(j["paint"].toString()).isValid(), "Invalid colour");
                check(j["cgRatio"].toDouble(.36) > 0 && j["cgRatio"].toDouble(.36) <= 1,
                      "Invalid centre of gravity");
                if (j.contains("model")) {
                    J model = j["model"].toObject();
                    if (model.contains("nativeSize")) {
                        A size = model["nativeSize"].toArray();
                        check(size.size() == 3 && std::abs(model["offsetY"].toDouble()) <= 7,
                              "Invalid body alignment");
                        for (auto v : size)
                            check(v.toDouble() >= .1 && v.toDouble() <= 10, "Invalid native size");
                    }
                    decodeModel(model);
                }
            } else {
                if (j.contains("defaultCar")) {
                    int index = j["defaultCar"].toInt(-1);
                    check(index >= 0 && index < project["cars"].toArray().size(),
                          "Invalid default vehicle");
                }
                A ns = j["nodes"].toArray();
                check(ns.size() >= 4 && ns.size() <= 256, "Use 4–256 road points");
                for (auto n : ns) {
                    A p = n.toArray();
                    check(p.size() == 5, "Invalid control point");
                    for (auto v : p)
                        check(v.isDouble() && std::abs(v.toDouble()) <= 2000,
                              "Invalid point coordinate");
                    check(p[3].toDouble() >= 4 && p[3].toDouble() <= 32 &&
                              std::abs(p[4].toDouble()) <= 25,
                          "Invalid width or bank");
                }
            }
        }
    }
}
QByteArray read(QString path) {
    QFile f(path);
    check(f.open(QFile::ReadOnly), "Cannot read " + path);
    return f.readAll();
}
void save(QString path, QByteArray bytes) {
    QSaveFile f(path);
    check(f.open(QFile::WriteOnly) && f.write(bytes) == bytes.size() && f.commit(),
          "Cannot save " + path);
}
void Mesh::write(QString path, bool road) const {
    QByteArray data;
    QTextStream out(&data);
    out.setRealNumberPrecision(9);
    QString png = road ? "CWRoad.png" : QFileInfo(path).baseName() + ".png";
    if (!road)
        out << "OFF2\n" << png << "\n";
    out << verts.size() << " " << verts.size() / 3 << (road ? "\n" : " 0\n");
    for (auto v : verts)
        out << v.p.x() << " " << v.p.y() << " " << v.p.z() << " " << v.u << " " << v.v << "\n";
    for (int i = 0; i < verts.size(); i += 3)
        out << (road ? "" : "3 ") << i << " " << i + 1 << " " << i + 2
            << (road ? " 1\n" : " 1 1 1\n");
    if (road)
        out << "0 0 0\n0 1 0\n0 0 1\n";
    out.flush();
    save(path, data);
    check(image.save(QFileInfo(path).path() + "/" + png), "Cannot save " + png);
}
void exportRoad(J terrain, QString dir) {
    check(QDir().mkpath(dir), "Cannot create terrain directory");
    roadMesh(terrain).write(dir + "/course.txt", true);
    skyMesh(terrain["style"].toInt()).write(dir + "/Background.off");
    save(dir + "/landscape.txt", "1\ncourse.txt\n");
}
QStringList exportPair(J terrain, J car, QString dir) {
    exportRoad(terrain, dir + "/data/Landscape");
    // Temporary Drive sessions favor quick startup over maximum PNG compression.
    exportCar(car, dir + "/data/Vehicles", false);
    save(dir + "/carworld.cfg", "");
    return {"--vehicle", "data/Vehicles/" + vehicleStem(car) + ".vhc",
            "--landscape", "data/Landscape/landscape.txt"};
}
