#include "world.h"
#include "view.h"
static const QString root = QDir(STUDIO_ROOT).absolutePath();
static J loadProject(QString file) {
    J p = QJsonDocument::fromJson(read(file)).object();
    validate(p);
    return p;
}
static J collection() {
    const QString file = root + "/pack/Collection.cwstudio";
    return QFileInfo::exists(file) ? loadProject(file) : presets();
}
class Studio : public QMainWindow {
    J project;
    View *view = new View;
    Map *map = new Map;
    QComboBox *roads = new QComboBox, *cars = new QComboBox;
    QLabel *status = new QLabel, *node = new QLabel, *source = new QLabel;
    QVector<QDoubleSpinBox *> fields, controls;
    QPushButton *paint = nullptr;
    bool syncing = false, dirty = false;
    QPointer<QProcess> game;
    QString filename;
    J road() const { return project["roads"].toArray()[roads->currentIndex()].toObject(); }
    J car() const { return project["cars"].toArray()[cars->currentIndex()].toObject(); }
    void put(QString key, int index, J j) {
        A arr = project[key].toArray();
        arr[index] = j;
        project[key] = arr;
        dirty = true;
        setWindowModified(true);
    }
    void changeCar(J c) {
        put("cars", cars->currentIndex(), c);
        view->setCar(c);
    }
    template <typename F> void attempt(F f) {
        try {
            f();
        } catch (std::exception &e) {
            QMessageBox::warning(this, "CarWorld Studio", e.what());
        }
    }
    void refreshRoad() {
        try {
            view->setRoad(road());
            status->setText("Drag to orbit   •   Right drag to pan   •   Scroll to zoom");
        } catch (std::exception &e) {
            status->setText(QString("Preview paused — ") + e.what());
        }
    }
    void refreshPoint(bool commit) {
        syncing = true;
        A p = map->nodes[map->selected].toArray();
        node->setText(QString("Point %1 / %2").arg(map->selected + 1).arg(map->nodes.size()));
        for (int i = 0; i < 5; i++)
            fields[i]->setValue(p[i].toDouble());
        map->update();
        syncing = false;
        if (commit) {
            J r = road();
            r["nodes"] = map->nodes;
            put("roads", roads->currentIndex(), r);
            refreshRoad();
        }
    }
    void refreshCar() {
        syncing = true;
        J c = car();
        for (int i = 0; i < params.size(); i++)
            controls[i]->setValue(val(c, params[i].key));
        source->setText(c.contains("model") ? c["model"].toObject()["name"].toString()
                                            : "Parametric body");
        paint->setEnabled(!c.contains("model"));
        paint->setStyleSheet("border-left: 14px solid " + QColor(c["paint"].toString()).name());
        view->setCar(c);
        syncing = false;
    }
    void selectRoad() {
        if (road().contains("defaultCar"))
            cars->setCurrentIndex(road()["defaultCar"].toInt());
        map->nodes = road()["nodes"].toArray();
        map->selected = 0;
        refreshPoint(false);
        refreshRoad();
    }
    void init() {
        QSignalBlocker block(roads), block2(cars);
        roads->clear();
        cars->clear();
        for (auto r : project["roads"].toArray())
            roads->addItem(r.toObject()["name"].toString());
        for (auto c : project["cars"].toArray())
            cars->addItem(c.toObject()["name"].toString());
        selectRoad();
        refreshCar();
        view->focus(0);
        dirty = false;
        setWindowModified(false);
        setWindowTitle("CarWorld Studio  /  " +
                       (filename.isEmpty() ? "New collection" : QFileInfo(filename).fileName()) +
                       "[*]");
    }
    bool discard() {
        return !dirty || QMessageBox::question(this, "Unsaved project", "Discard unsaved changes?",
                                               QMessageBox::Discard | QMessageBox::Cancel,
                                               QMessageBox::Cancel) == QMessageBox::Discard;
    }
    void closeEvent(QCloseEvent *e) override {
        if (game && game->state() != QProcess::NotRunning) {
            e->ignore();
            status->setText("Close CarWorld before closing Studio");
            return;
        }
        if (!discard())
            e->ignore();
    }
    void store(bool copy) {
        QString path = filename;
        if (copy || path.isEmpty())
            path = QFileDialog::getSaveFileName(this, "Save project", path,
                                                "CarWorld project (*.cwstudio)");
        if (path.isEmpty())
            return;
        if (!path.endsWith(".cwstudio"))
            path += ".cwstudio";
        validate(project);
        save(path, QJsonDocument(project).toJson());
        filename = path;
        dirty = false;
        setWindowModified(false);
        setWindowTitle("CarWorld Studio  /  " + QFileInfo(path).fileName() + "[*]");
        status->setText("Saved " + path);
    }
    void drive() {
        if (game && game->state() != QProcess::NotRunning) {
            status->setText("A drive is already running");
            return;
        }
        QSettings prefs;
        QString exe = prefs.value("game", root + "/build/carworld").toString();
        if (!QFileInfo(exe).isExecutable())
            exe = QFileDialog::getOpenFileName(this, "Select CarWorld executable");
        if (exe.isEmpty())
            return;
        prefs.setValue("game", exe);
        validate(project);
        QTemporaryDir session(QDir::tempPath() + "/carworld-XXXXXX");
        check(session.isValid(), "Cannot create launch folder");
        const auto arguments = exportPair(road(), car(), session.path());
        auto process = new QProcess(this);
        game = process;
        process->setWorkingDirectory(session.path());
        process->setStandardOutputFile(session.filePath("stdout.txt"));
        process->setStandardErrorFile(session.filePath("stderr.txt"));
        process->start(exe, arguments);
        check(process->waitForStarted(), "Launch failed: " + process->errorString());
        QString path = session.path();
        session.setAutoRemove(false);
        status->setText("Driving   /   " + roads->currentText() + "   +   " + cars->currentText());
        connect(process, &QProcess::finished, this, [=](int code, QProcess::ExitStatus exit) {
            if (code == 0 && exit == QProcess::NormalExit) {
                QDir(path).removeRecursively();
                status->setText("Drive finished");
            } else
                status->setText("Game exited unexpectedly. Logs in " + path);
            process->deleteLater();
        });
    }
    QPushButton *button(QBoxLayout *l, QString text, std::function<void()> fn) {
        auto b = new QPushButton(text);
        l->addWidget(b);
        connect(b, &QPushButton::clicked, this, [this, fn] { attempt(fn); });
        return b;
    }
    QDoubleSpinBox *spin(QFormLayout *l, Spec s) {
        auto w = new QDoubleSpinBox;
        w->setRange(s.lo, s.hi);
        w->setDecimals(s.step < .05 ? 3 : s.step >= 1 ? 0 : 2);
        w->setSingleStep(s.step);
        w->setKeyboardTracking(false);
        l->addRow(QString::fromUtf8(s.label), w);
        return w;
    }

  public:
    explicit Studio(J initial) : project(std::move(initial)) {
        resize(1190, 790);
        auto body = new QWidget;
        setCentralWidget(body);
        auto layout = new QVBoxLayout(body);
        auto header = new QHBoxLayout;
        layout->addLayout(header);
        auto logo = new QLabel("CARWORLD   /   STUDIO");
        logo->setStyleSheet("font-weight: 800; color:#71e4c4; letter-spacing:2px; padding: 10px");
        header->addWidget(logo);
        header->addStretch();
        button(header, "World editor", [] { World::open(); });
        button(header, "New", [this] {
            if (discard()) {
                filename.clear();
                project = collection();
                init();
            }
        });
        button(header, "Open…", [this] {
            if (!discard())
                return;
            QString f = QFileDialog::getOpenFileName(this, "Open project", root + "/pack",
                                                     "CarWorld project (*.cwstudio)");
            if (!f.isEmpty()) {
                project = loadProject(f);
                filename = f;
                init();
            }
        });
        button(header, "Save", [this] { store(false); })->setShortcut(QKeySequence::Save);
        button(header, "Save as…", [this] { store(true); });
        button(header, "Drive  ▶", [this] { drive(); })->setObjectName("drive");
        auto selectors = new QHBoxLayout;
        layout->addLayout(selectors);
        selectors->addWidget(new QLabel("  TERRAIN  "));
        selectors->addWidget(roads, 1);
        selectors->addWidget(new QLabel("  VEHICLE  "));
        selectors->addWidget(cars, 1);
        auto split = new QHBoxLayout;
        layout->addLayout(split, 1);
        auto left = new QVBoxLayout;
        split->addLayout(left, 1);
        auto bar = new QHBoxLayout;
        left->addLayout(bar);
        button(bar, "Start", [this] { view->focus(0); });
        button(bar, "Full route", [this] { view->focus(1); });
        button(bar, "Vehicle", [this] { view->focus(2); });
        bar->addStretch();
        auto wire = new QCheckBox("Wireframe  ");
        bar->addWidget(wire);
        connect(wire, &QCheckBox::toggled, this, [this](bool on) {
            view->wire = on;
            view->update();
        });
        left->addWidget(view, 1);
        left->addWidget(status);
        auto tabs = new QTabWidget;
        tabs->setFixedWidth(325);
        split->addWidget(tabs);
        auto tab = [&](QString label) {
            auto scroll = new QScrollArea;
            scroll->setWidgetResizable(true);
            auto w = new QWidget;
            scroll->setWidget(w);
            tabs->addTab(scroll, label);
            return new QVBoxLayout(w);
        };
        auto roadTab = tab("Terrain");
        map->setMinimumHeight(200);
        roadTab->addWidget(map);
        roadTab->addWidget(new QLabel("Drag points • Double-click to insert"));
        auto edit = new QHBoxLayout;
        roadTab->addLayout(edit);
        edit->addWidget(node);
        button(edit, "Insert", [this] {
            if (map->nodes.size() >= 256)
                return;
            int i = map->selected;
            A p = map->nodes[i].toArray(), q = map->nodes[(i + 1) % map->nodes.size()].toArray();
            for (int k = 0; k < 5; k++)
                p[k] = (p[k].toDouble() + q[k].toDouble()) * .5;
            map->nodes.insert(++map->selected, p);
            refreshPoint(true);
        });
        button(edit, "Remove", [this] {
            if (map->nodes.size() > 4) {
                map->nodes.removeAt(map->selected);
                map->selected = qMin<int>(map->selected, map->nodes.size() - 1);
                refreshPoint(true);
            }
        });
        auto form = new QFormLayout;
        roadTab->addLayout(form);
        for (Spec s : QVector<Spec>{{"", "East · m", -2000, 2000, 1},
                                    {"", "North · m", -2000, 2000, 1},
                                    {"", "Elevation · m", -2000, 2000, .5},
                                    {"", "Width · m", 4, 32, .5},
                                    {"", "Bank · °", -25, 25, .5}}) {
            int i = fields.size();
            fields << spin(form, s);
            connect(fields.last(), &QDoubleSpinBox::valueChanged, this, [this, i](double x) {
                if (syncing)
                    return;
                A a = map->nodes[map->selected].toArray();
                a[i] = x;
                map->nodes[map->selected] = a;
                refreshPoint(true);
            });
        }
        roadTab->addWidget(new QLabel("Point 1 sets the start and reference height."));
        roadTab->addStretch();
        auto carTab = tab("Vehicle");
        source->setWordWrap(true);
        carTab->addWidget(source);
        auto importBar = new QHBoxLayout;
        carTab->addLayout(importBar);
        button(importBar, "Import body…", [this] {
            auto f = QFileDialog::getOpenFileName(
                this, "Import vehicle body", root,
                "Models (*.off *.obj *.gltf *.glb *.OFF *.OBJ *.GLTF *.GLB)");
            if (f.isEmpty()) {
                return;
            }
            J c = car();
            c["model"] = importModel(f);
            changeCar(c);
            refreshCar();
            view->focus(2);
        });
        button(importBar, "Parametric", [this] {
            J c = car();
            c.remove("model");
            changeCar(c);
            refreshCar();
        });
        paint = button(carTab, "Body paint…", [this] {
            J c = car();
            QColor col = QColorDialog::getColor(QColor(c["paint"].toString()), this);
            if (col.isValid()) {
                c["paint"] = col.name();
                changeCar(c);
                refreshCar();
            }
        });
        auto specs = new QFormLayout;
        carTab->addLayout(specs);
        for (Spec s : params) {
            controls << spin(specs, s);
            connect(controls.last(), &QDoubleSpinBox::valueChanged, this, [this, s](double x) {
                if (syncing)
                    return;
                J c = car();
                c[s.key] = x;
                changeCar(c);
            });
        }
        carTab->addStretch();
        map->changed = [this](bool commit) { refreshPoint(commit); };
        connect(roads, &QComboBox::currentIndexChanged, this, [this] {
            selectRoad();
            view->focus(0);
        });
        connect(cars, &QComboBox::currentIndexChanged, this, [this] { refreshCar(); });
        connect(tabs, &QTabWidget::currentChanged, this, [this](int i) { view->focus(i ? 2 : 1); });
        init();
    }
    void chooseRoad(int number) {
        check(number >= 1 && number <= roads->count(), "Choose a road number from 1 to 4");
        roads->setCurrentIndex(number - 1);
    }
    void snapshot(QString base) {
        QImage gallery;
        for (int i = 0; i < 4; i++) {
            roads->setCurrentIndex(i);
            if (!road().contains("defaultCar"))
                cars->setCurrentIndex(qMin(i, cars->count() - 1));
            if (i == 1) {
                view->repaint();
                grab().save(base + "circuit.png");
            }
            view->focus(2);
            auto shot = view->grabFramebuffer();
            if (i == 0)
                gallery = QImage(shot.size() * 2, QImage::Format_RGB32);
            QPainter(&gallery).drawImage((i % 2) * shot.width(), (i / 2) * shot.height(), shot);
            view->focus(0);
            view->grabFramebuffer().save(base + QString::number(i) + ".png");
        }
        gallery.save(base + "cars.png");
        view->focus(1);
        view->grabFramebuffer().save(base + "route.png");
        roads->setCurrentIndex(0);
        cars->setCurrentIndex(0);
        view->focus(0);
        view->repaint();
        grab().save(base + "ui.png");
    }
};
static void pack(J p, QString dir) {
    for (int i = 0; i < 4; i++)
        exportRoad(p["roads"].toArray()[i].toObject(), dir + "/terrain/" + QString::number(i + 1));
    const A cars = p["cars"].toArray();
    QSet<QString> names;
    for (const auto &entry : cars) {
        const auto car = entry.toObject();
        const QString name = vehicleStem(car);
        check(!names.contains(name), "Duplicate vehicle filename: " + name);
        names.insert(name);
        exportCar(car, dir + "/data/Vehicles");
    }
    save(dir + "/Collection.cwstudio", QJsonDocument(p).toJson());
}
int main(int argc, char **argv) {
    QSurfaceFormat fmt;
    fmt.setDepthBufferSize(24);
    fmt.setVersion(2, 1);
    fmt.setSamples(4);
    QSurfaceFormat::setDefaultFormat(fmt);
    QApplication app(argc, argv);
    app.setOrganizationName("CarWorld");
    app.setApplicationName("Studio");
    auto args = app.arguments();
    try {
        if (args.value(1).startsWith("--map") || args.value(1) == "--world")
            return World::run(args);
        J p = args.value(1) == "--snapshot" && args.size() > 3 ? loadProject(args[3]) : collection();
        validate(p);
        if (args.value(1) == "--pack") {
            check(args.size() == 3 && !QFileInfo::exists(args[2]), "Choose a new pack directory");
            pack(p, args[2]);
            return 0;
        }
        if (args.value(1) == "--test") {
            QTemporaryDir tmp;
            check(tmp.isValid(), "Temporary directory failed");
            pack(p, tmp.path());
            check(loadProject(tmp.filePath("Collection.cwstudio")) == p, "Round trip failed");
            for (const auto &entry : p["cars"].toArray()) {
                const QString base = tmp.filePath("data/Vehicles/" + vehicleStem(entry.toObject()));
                check(QFileInfo::exists(base + ".vhc"), "Missing vehicle definition");
                decodeModel(importModel(base + ".off"));
            }
            const auto road = p["roads"].toArray()[1].toObject();
            const auto car = p["cars"].toArray()[road["defaultCar"].toInt(1)].toObject();
            const QString session = tmp.filePath("drive");
            const auto launch = exportPair(road, car, session);
            check(launch.size() == 4 && launch[0] == "--vehicle" && launch[2] == "--landscape" &&
                      QFileInfo::exists(session + "/" + launch[1]) &&
                      QFileInfo::exists(session + "/" + launch[3]), "Invalid Drive arguments");
            decodeModel(importModel(root + "/data/Vehicles/truck.off"));
            for (int i = 2; i < args.size(); i++)
                decodeModel(importModel(args[i]));
            qInfo() << "Project and native exports passed";
            return 0;
        }
        app.setStyle("Fusion");
        app.setStyleSheet(R"(
 QWidget { background:#151e29;color:#dce7f0;font:13px 'Ubuntu'; }
 QPushButton,QComboBox,QDoubleSpinBox,QTabBar::tab { background:#243345;border:1px solid #36485c;border-radius:5px;padding:7px 11px; }
 QPushButton:hover,QTabBar::tab:selected {background:#324959;color:#81f2cd;}
 QPushButton#drive { background:#65dfb9;color:#102825;font-weight:700;padding:8px 26px; }
 QScrollArea,QTabWidget::pane {border:none;} QDoubleSpinBox {min-width:94px;}
 QComboBox QAbstractItemView {selection-background-color:#376055;}
 )");
        Studio studio(p);
        if (args.value(1) == "--road")
            studio.chooseRoad(args.value(2).toInt());
        studio.show();
        if (args.value(1) == "--snapshot")
            QTimer::singleShot(600, [&] {
                studio.snapshot(args.value(2));
                app.quit();
            });
        return app.exec();
    } catch (std::exception &e) {
        qCritical() << e.what();
        return 1;
    }
}
