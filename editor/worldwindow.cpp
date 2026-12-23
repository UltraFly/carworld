#include "mapview.h"
#include "view.h"
#include <QInputDialog>
#include <QTabBar>
namespace World {
static const QString root=QDir(STUDIO_ROOT).absolutePath();
static const QString sample=root+"/pack/Valdora.cwmap";
static QStringList library(const Map&m){
    QStringList names=objects;
    for(auto j:m.imports)names<<j["name"].toString();
    return names;
}
class WorldWindow:public QMainWindow {
    Canvas *v=new Canvas;
    Map &m=v->map;
    QVector<Map> past,future;
    QString file;
    QLabel *stats=new QLabel,*help=new QLabel,*coords=new QLabel;
    QComboBox *cars=new QComboBox;
    QScrollArea *scroll=new QScrollArea;
    QVBoxLayout *panel=nullptr;
    QTabBar *tabs=new QTabBar;
    QTimer pending;
    QPushButton *view=nullptr;
    QPointer<QProcess> game;
    bool valid=false,drag=false,changed=false;
    int brush=0,paint=0,profile=0,strip=0,model=0,placement=0;
    float strength=2;
    P previous;
    int &idx=v->index,&pt=v->node;
    using Action=std::function<void()>;
    void attempt(Action fn){
        try{fn();}
        catch(std::exception &e){QMessageBox::warning(this,"World editor",e.what());}
    }
    QPushButton *button(QBoxLayout*l,QString text,Action f){
        auto b=new QPushButton(text);
        l->addWidget(b);
        connect(b,&QPushButton::clicked,this,[=]{attempt(f);});
        return b;
    }
    QHBoxLayout *row(){
        auto r=new QHBoxLayout;panel->addLayout(r);return r;
    }
    void title(QString s){
        auto w=new QLabel(s);w->setStyleSheet("color:#75e5c7;font-weight:bold;padding-top:6px;");panel->addWidget(w);
    }
    void note(QString s){
        auto w=new QLabel(s);w->setWordWrap(true);w->setStyleSheet("color:#afbdca;");panel->addWidget(w);
    }
    void number(QString label,double value,double low,double high,double step,std::function<void(double)> change){
        auto r=row();r->addWidget(new QLabel(label));r->addStretch();
        auto w=new QDoubleSpinBox;w->setRange(low,high);w->setDecimals(step>=1?0:2);w->setValue(value);
        w->setSingleStep(step);w->setKeyboardTracking(false);w->setFixedWidth(113);r->addWidget(w);
        connect(w,&QDoubleSpinBox::valueChanged,this,[=](double x){attempt([&]{change(x);});});
    }
    void choice(QStringList names,int current,std::function<void(int)> f){
        auto c=new QComboBox;
        c->addItems(names);c->setCurrentIndex(current);panel->addWidget(c);
        connect(c,&QComboBox::activated,this,[=](int j){attempt([&]{f(j);});});
    }
    void toggle(QString name,bool state,Action fn){
        auto c=new QCheckBox(name);c->setChecked(state);panel->addWidget(c);
        connect(c,&QCheckBox::clicked,this,[=]{attempt(fn);});
    }
    void rebuild(){
        pending.stop();valid=false;
        QElapsedTimer time;time.start();
        v->rebuild();valid=true;
        auto &s=v->scene;
        stats->setText(QString("%1 triangles    /    %2 objects    /    %3 ms")
            .arg((s.land.verts.size()+s.deck.verts.size()+s.props.verts.size())/3).arg(s.instances).arg(time.elapsed()));
    }
    void ensure(){if(!valid || pending.isActive())rebuild();}
    void remember(){
        if(past.size()>=60)past.removeFirst();
        past<<m;future.clear();setWindowModified(true);
    }
    void modify(Action f,bool refresh=false){
        remember();f();pending.start(220);
        if(refresh)inspect();
    }
    void history(QVector<Map>&from,QVector<Map>&to){
        if(from.empty())return;
        to<<m;m=from.takeLast();setWindowModified(true);inspect();rebuild();
    }
    bool discard(){
        if(!isWindowModified())return true;
        auto reply=QMessageBox::question(this,"World editor","Save changes to this map?",QMessageBox::Save|QMessageBox::Discard|QMessageBox::Cancel);
        if(reply==QMessageBox::Save)return store(false);
        return reply==QMessageBox::Discard;
    }
    void closeEvent(QCloseEvent*e)override{
        e->ignore();
        attempt([&]{if(discard())e->accept();});
    }
    void name(){
        setWindowTitle((file.isEmpty()?QString("Untitled"):QFileInfo(file).completeBaseName())+"[*]   ·   CarWorld Studio");
    }
    bool store(bool copy){
        QString path=file;
        if(copy || path.isEmpty() || QFileInfo(path)==QFileInfo(sample)){
            path=QFileDialog::getSaveFileName(this,"Save map",root+"/pack/My landscape.cwmap","Studio maps (*.cwmap)");
            if(path.isEmpty())return false;
            if(!path.endsWith(".cwmap"))path+=".cwmap";
        }
        check(QFileInfo(path)!=QFileInfo(sample),"Save a copy of the bundled map under a new name");
        ensure();
        save(path,m.json());file=path;name();setWindowModified(false);
        QString dir=QFileInfo(path).absolutePath()+"/"+QFileInfo(path).completeBaseName()+"-game";
        if(QFileInfo::exists(dir)){
            check(read(dir+"/.studio-export")==QFileInfo(path).absoluteFilePath().toUtf8(),"Existing folder is not this map's export");
            QTemporaryDir tmp(QFileInfo(dir).absolutePath()+"/.update-XXXXXX");
            check(tmp.isValid(),"Cannot stage replacement");
            QString fresh=tmp.filePath("new"),old=tmp.filePath("old");
            v->scene.write(m,fresh);
            save(fresh+"/.studio-export",QFileInfo(path).absoluteFilePath().toUtf8());
            QDir d;
            check(!QFileInfo(dir).isSymLink() && d.rename(dir,old),"Cannot move previous export");
            if(!d.rename(fresh,dir)){
                if(!d.rename(old,dir))tmp.setAutoRemove(false);
                check(false,"Could not update export. Previous files retained in "+(QFileInfo(dir).exists()?dir:old));
            }
        }else{
            v->scene.write(m,dir);
            save(dir+"/.studio-export",QFileInfo(path).absoluteFilePath().toUtf8());
        }
        stats->setText("Saved map and game files in "+QFileInfo(dir).fileName());return true;
    }
    void drive(){
        check(!game || game->state()==QProcess::NotRunning,"Already driving");
        ensure();
        QSettings prefs;
        QString exe=prefs.value("game",root+"/build/carworld").toString();
        if(!QFileInfo(exe).isExecutable())exe=QFileDialog::getOpenFileName(this,"CarWorld executable");
        if(exe.isEmpty())return;
        prefs.setValue("game",exe);
        auto tmp=std::make_shared<QTemporaryDir>();
        check(tmp->isValid(),"Temporary directory failed");
        v->scene.write(m,tmp->filePath("map"));
        save(tmp->filePath("carworld.cfg"),"");
        auto p=new QProcess(qApp);game=p;
        p->setWorkingDirectory(tmp->path());
        p->setStandardOutputFile(QProcess::nullDevice());p->setStandardErrorFile(QProcess::nullDevice());
        connect(p,&QProcess::finished,p,[p,tmp]{p->deleteLater();});
        connect(p,&QProcess::finished,this,[this](int code){stats->setText(code?"Game exited with an error":"Drive finished");});
        p->start(exe,{"--landscape",tmp->filePath("map/landscape.txt"),"--vehicle",root+"/data/Vehicles/"+cars->currentText()+".vhc"});
        if(!p->waitForStarted()){p->deleteLater();check(false,"Could not start CarWorld");}
        stats->setText("Driving with "+cars->currentText());
    }
    void terrain(){
        title("SCULPT   /   metres");
        choice({"Raise or lower","Flatten to elevation","Smooth","Paint material"},brush,[&](int i){brush=i;inspect();});
        number("Radius",v->radius,1,400,.5,[&](double x){v->radius=x;v->update();});
        if(brush<=1)number(brush?"Elevation":"Height change",strength,-500,500,.25,[&](double x){strength=x;});
        if(brush==3)choice(materials,paint,[&](int i){paint=i;});
        note("Drag on the plan. Use a negative change to lower the ground. Roads update after release.");
        title("BASE HEIGHTMAP");
        number("Relief",m.relief,0,4,.1,[&](double x){modify([&]{m.relief=x;});});
        number("Seed",m.seed,0,99999,1,[&](double x){modify([&]{m.seed=x;});});
        number("Base Z",m.base,-1000,1000,.5,[&](double x){modify([&]{m.base=x;});});
        button(panel,"Import heightmap…",[&]{
            QString path=QFileDialog::getOpenFileName(this,"Heightmap",{},"Height images (*.png *.pgm *.tif *.bmp)");
            if(path.isEmpty())return;
            QImage im(path);check(!im.isNull(),"Cannot decode this image");
            modify([&]{m.height=im.scaled(2001,2001,Qt::IgnoreAspectRatio,Qt::SmoothTransformation).convertToFormat(QImage::Format_Grayscale16);},true);
        });
        if(!m.height.isNull()){
            number("White level (m)",m.range,1,2000,1,[&](double x){modify([&]{m.range=x;});});
            button(panel,"Remove heightmap",[&]{modify([&]{m.height={};},true);});
            note("Set relief to zero to use only the imported elevations.");
        }
        title("START POSITION");
        number("Easting",m.start.x(),-1000,1000,.5,[&](double x){modify([&]{m.start.setX(x);});});
        number("Northing",m.start.y(),-1000,1000,.5,[&](double x){modify([&]{m.start.setY(x);});});
        number("Heading °",m.heading,-360,360,.5,[&](double x){modify([&]{m.heading=x;});});
        toggle("Start on bridge",m.upper,[&]{modify([&]{m.upper=!m.upper;});});
        note("Shift-click in the plan to move the start.");
    }
    QStringList profiles(){
        QStringList l;for(auto &p:m.profiles)l<<p.name;return l;
    }
    void sections(){
        profile=qBound(0,profile,int(m.profiles.size())-1);
        auto &p=m.profiles[profile];
        title("CROSS-SECTION   /   left to right");
        choice(profiles(),profile,[&](int i){profile=i;strip=0;inspect();});
        auto r=row();
        button(r,"Duplicate",[&]{
            QString name=QInputDialog::getText(this,"New profile","Preset name");
            if(!name.isEmpty())modify([&]{Profile copy=m.profiles[profile];copy.name=name;m.profiles<<copy;profile=m.profiles.size()-1;},true);
        });
        button(r,"Rename",[&]{
            auto name=QInputDialog::getText(this,"Profile","Name");
            if(!name.isEmpty())modify([&]{m.profiles[profile].name=name;},true);
        });
        QStringList labels;
        for(auto s:p.strips)labels<<QString("%1    %2 m   %3").arg(labels.size()+1).arg(s.width).arg(materials[s.mat]);
        strip=qBound(0,strip,int(labels.size()-1));
        choice(labels,strip,[&](int i){strip=i;inspect();});
        auto get=[this]() -> Strip& {return m.profiles[profile].strips[strip];};
        auto s=get();
        choice(materials,s.mat,[=](int i){modify([&]{get().mat=i;},true);});
        number("Width",s.width,.05,100,.1,[=](double x){modify([&]{get().width=x;});});
        number("Left height",s.height,-10,10,.01,[=](double x){modify([&]{get().height=x;});});
        number("Slope %",s.slope,-200,200,.5,[=](double x){modify([&]{get().slope=x;});});
        r=row();
        button(r,"Add",[&]{check(m.profiles[profile].strips.size()<16,"Maximum 16 strips");modify([&]{m.profiles[profile].strips.insert(++strip,Strip{});},true);});
        button(r,"Remove",[&]{if(m.profiles[profile].strips.size()>1)modify([&]{m.profiles[profile].strips.removeAt(strip);},true);});
        r=row();
        for(int d:{-1,1})button(r,d<0?"Move left":"Move right",[=]{
            if(strip+d>=0 && strip+d<m.profiles[profile].strips.size())modify([&]{m.profiles[profile].strips.swapItemsAt(strip,strip+d);strip+=d;},true);
        });
        note("Profiles are shared. Duplicate before changing one road. Different profiles on adjacent points create a transition.");
    }
    void roads(){
        title("ROAD NETWORK");
        QStringList names;
        for(auto &r:m.roads)names<<r.name;
        if(!names.empty())choice(names,idx,[&](int i){idx=i;pt=0;locate();inspect();});
        auto r=row();
        button(r,"New road",[&]{
            QString name=QInputDialog::getText(this,"Add road","Road name");
            if(name.isEmpty())return;
            modify([&]{m.roads<<Road{name,{}};idx=m.roads.size()-1;pt=0;v->top=true;},true);
        });
        if(m.roads.empty())return;
        button(r,"Delete road",[&]{modify([&]{m.roads.removeAt(idx);pt=0;},true);});
        auto &nodes=m.roads[idx].nodes;
        if(nodes.empty()){note("Click the plan to lay out the centreline.");return;}
        pointControls(nodes.size());
        auto get=[this]()->Node&{return m.roads[idx].nodes[pt];};
        auto n=get();
        title("POINT PROFILE");
        choice(profiles(),n.profile,[=](int i){modify([&]{get().profile=profile=i;});});
        button(panel,"Apply profile to road",[=]{modify([&]{
            int id=get().profile;for(auto &a:m.roads[idx].nodes)a.profile=id;
        });});
        number("Width ×",n.width,.1,5,.05,[=](double x){modify([&]{get().width=x;});});
        number("Bank %",n.bank,-30,30,.25,[=](double x){modify([&]{get().bank=x;});});
        toggle("Set elevation",n.fixed,[=]{modify([&]{
            Node &a=get();a.fixed=!a.fixed;if(a.fixed)a.z=v->scene.surface(a.p,a.bridge);
        },true);});
        if(n.fixed)number("Elevation",n.z,-2000,2000,.25,[=](double x){modify([&]{get().z=x;});});
        if(pt+1<nodes.size()){
            toggle("Bridge to next point",n.bridge,[=]{modify([&]{get().bridge=!get().bridge;},true);});
            if(n.bridge)note("Set both ends high enough above the lower road. Check the approaches in 3D.");
        }
        note("Click empty ground to append. Drag a handle to move it. Shift-click to insert after this point.");
    }
    void scenery(){
        title("SCENERY LIBRARY");
        choice(library(m),model,[&](int i){model=i;if(!m.groups.empty())modify([&]{m.groups[idx].model=i;},true);});
        button(panel,"Import model…",[&]{
            check(m.imports.size()<6,"Six imported textures fit in this atlas");
            auto path=QFileDialog::getOpenFileName(this,"Import scenery",{},"Models (*.obj *.off *.gltf *.glb)");
            if(path.isEmpty())return;
            auto asset=importModel(path);
            modify([&]{
                m.imports<<asset;model=objects.size()+m.imports.size()-1;
                Group g;g.model=model;g.mode=placement;m.groups<<g;idx=m.groups.size()-1;pt=0;v->top=true;
            },true);
        });
        choice({"Single object","Along a curve","Inside an area"},placement,[&](int i){
            placement=i;if(!m.groups.empty())modify([&]{m.groups[idx].mode=i;},true);
        });
        auto r=row();
        button(r,"New group",[&]{modify([&]{
            Group g;g.model=model;g.mode=placement;m.groups<<g;idx=m.groups.size()-1;pt=0;v->top=true;
        },true);});
        if(m.groups.empty())return;
        button(r,"Delete group",[&]{modify([&]{m.groups.removeAt(idx);pt=0;},true);});
        auto get=[this]()->Group&{return m.groups[idx];};
        QStringList names,lib=library(m);
        for(auto &g:m.groups)names<<QString("%1    %2").arg(names.size()+1).arg(lib[g.model]);
        choice(names,idx,[&](int i){idx=i;pt=0;locate();inspect();});
        Group g=get();
        if(g.path.size())pointControls(g.path.size());
        else note("Click the plan to place the first point.");
        number("Rotation °",g.angle,-360,360,.5,[=](double x){modify([&]{get().angle=x;});});
        number("Scale",g.scale,.01,100,.05,[=](double x){modify([&]{get().scale=x;});});
        number("Z offset",g.offset,-200,200,.1,[=](double x){modify([&]{get().offset=x;});});
        if(g.mode){
            number("Spacing",g.spacing,.5,500,.5,[=](double x){modify([&]{get().spacing=x;});});
            number("Size variation",g.variation,0,.9,.05,[=](double x){modify([&]{get().variation=x;});});
            number("Seed",g.seed,0,99999,1,[=](double x){modify([&]{get().seed=x;});});
        }
        if(g.mode==2){
            number("Density",g.density,0,1,.05,[=](double x){modify([&]{get().density=x;});});
            number("Max slope %",g.slope*100,0,500,.5,[=](double x){modify([&]{get().slope=x*.01;});});
        }
        note("New group copies the selected type and placement mode. A polygon needs at least three points.");
    }
    void pointControls(int size){
        pt=qBound(0,pt,size-1);
        auto r=row();
        button(r,"‹",[=]{pt=(pt+size-1)%size;locate();inspect();});
        r->addWidget(new QLabel(QString("Point %1 / %2").arg(pt+1).arg(size)));
        button(r,"›",[=]{pt=(pt+1)%size;locate();inspect();});
        button(r,"−",[&]{modify([&]{
            if(v->mode==1)m.roads[idx].nodes.removeAt(pt);else m.groups[idx].path.removeAt(pt);
        },true);});
        auto get=[this]()->P&{return v->mode==1?m.roads[idx].nodes[pt].p:m.groups[idx].path[pt];};
        number("Easting",get().x(),-1000,1000,.25,[=](double x){modify([&]{get().setX(x);});});
        number("Northing",get().y(),-1000,1000,.25,[=](double x){modify([&]{get().setY(x);});});
    }
    void locate(){
        if(v->mode==1 && !m.roads[idx].nodes.empty())v->center=m.roads[idx].nodes[pt].p;
        if(v->mode==2 && !m.groups[idx].path.empty())v->center=m.groups[idx].path[pt];
        v->update();
    }
    void inspect(){
        if(auto w=scroll->takeWidget())w->deleteLater();
        auto widget=new QWidget;
        panel=new QVBoxLayout(widget);
        panel->setSpacing(8);
        if(v->mode==0)terrain();
        if(v->mode==1){
            idx=qBound(0,idx,qMax(0,int(m.roads.size())-1));roads();
        }
        if(v->mode==2){
            idx=qBound(0,idx,qMax(0,int(m.groups.size())-1));
            if(!m.groups.empty()){model=m.groups[idx].model;placement=m.groups[idx].mode;}
            else model=qMin(model,int(library(m).size()-1));
            scenery();
        }
        if(v->mode==3)sections();
        panel->addStretch();
        scroll->setWidget(widget);
        updateMode();
    }
    void updateMode(){
        view->setText(v->top?"3D preview":"Edit plan");
        help->setText(v->top?"Left drag to edit    ·    Right drag to pan    ·    Wheel to zoom":"Left drag to orbit    ·    Right drag to pan    ·    Wheel to zoom");
        if(!v->top)coords->clear();
        v->update();
    }
    void edit(P p,int phase,bool shift){
        if(phase==2){
            if(changed){pending.start(1);inspect();}
            drag=changed=false;return;
        }
        if(std::max(qAbs(p.x()),qAbs(p.y()))>1000 || v->mode==3)return;
        if(phase==1 && !drag)return;
        if(phase==0){drag=true;changed=false;}
        auto begin=[&]{if(!changed){remember();changed=true;}};
        if(v->mode==0){
            if(phase==1 && (previous-p).length()<v->radius*.32)return;
            begin();previous=p;
            if(shift){m.start=p;drag=false;}
            else m.strokes<<Stroke{p,v->radius,strength,brush,paint};
            return;
        }
        bool road=v->mode==1;
        int count=road?m.roads.size():m.groups.size();
        if(!count){drag=false;return;}
        if(phase==0 && !shift){
            float best=v->span*10/v->height();
            bool found=false;
            for(int i=0;i<count;i++){
                int n=road?m.roads[i].nodes.size():m.groups[i].path.size();
                for(int j=0;j<n;j++){
                    P q=road?m.roads[i].nodes[j].p:m.groups[i].path[j];
                    if((p-q).length()<best){
                        best=(p-q).length();idx=i;pt=j;found=true;
                    }
                }
            }
            if(found){inspect();return;}
        }
        begin();
        if(road){
            auto &nodes=m.roads[idx].nodes;
            if(phase==0){
                Node n;
                n.profile=nodes.empty()?qMin(profile,int(m.profiles.size()-1)):nodes[pt].profile;
                n.p=p;pt=shift?qMin(pt+1,int(nodes.size())):nodes.size();
                nodes.insert(pt,n);
            }else if(pt<nodes.size())nodes[pt].p=p;
        }else{
            auto &g=m.groups[idx];
            if(phase==0 && (g.mode || g.path.empty())){
                pt=shift?qMin(pt+1,int(g.path.size())):g.path.size();g.path.insert(pt,p);
            }else if(pt<g.path.size())g.path[pt]=p;
        }
        v->update();
    }
    void load(QString path){
        Map fresh=path.isEmpty()?valley(true):Map::load(read(path));
        m=fresh;file=path;name();setWindowModified(false);past.clear();future.clear();
        idx=pt=profile=strip=model=0;
        v->focus(m.start+P(0,57));v->top=path.isEmpty();inspect();rebuild();
    }
public:
    explicit WorldWindow(QString path){
        resize(1240,760);
        setStyleSheet(R"(
        QWidget {background:#16222b;color:#e1e9ed;font:13px 'Ubuntu';}
        QComboBox,QDoubleSpinBox,QPushButton,QTabBar::tab {background:#263947;border:1px solid #395060;border-radius:4px;padding:6px 9px;}
        QPushButton:hover,QTabBar::tab:selected {color:#81efd2;background:#30504f;}
        QPushButton#primary {background:#72e4c2;color:#132c30;font-weight:bold;padding:7px 22px;}
        QScrollArea {border:0;} QToolTip {color:white;} QComboBox QAbstractItemView {selection-background-color:#376055;}
        )");
        auto body=new QWidget;setCentralWidget(body);
        auto layout=new QVBoxLayout(body);
        auto header=new QHBoxLayout;layout->addLayout(header);
        auto logo=new QLabel("CARWORLD    /    WORLD");
        logo->setStyleSheet("font-weight:bold;letter-spacing:1px;color:#75e5c7;padding:8px;");
        header->addWidget(logo);
        button(header,"New",[&]{if(discard())load({});});
        button(header,"Open…",[&]{
            if(!discard())return;
            auto p=QFileDialog::getOpenFileName(this,"Open world",root+"/pack","Studio maps (*.cwmap)");
            if(!p.isEmpty())load(p);
        })->setShortcut(QKeySequence::Open);
        button(header,"Save",[&]{store(false);})->setShortcut(QKeySequence::Save);
        button(header,"Save as…",[&]{store(true);})->setShortcut(QKeySequence::SaveAs);
        button(header,"Export…",[&]{
            auto path=QFileDialog::getSaveFileName(this,"Choose a new export folder name");
            if(!path.isEmpty()){ensure();v->scene.write(m,path);stats->setText("Exported "+QFileInfo(path).fileName());}
        });
        header->addStretch();
        button(header,"Undo",[&]{history(past,future);})->setShortcut(QKeySequence::Undo);
        button(header,"Redo",[&]{history(future,past);})->setShortcut(QKeySequence::Redo);
        for(auto f:QDir(root+"/data/Vehicles").entryList({"*.vhc"},QDir::Files))cars->addItem(QFileInfo(f).completeBaseName());
        cars->setCurrentText("ferrari");header->addWidget(cars);
        button(header,"Drive  ▶",[&]{drive();})->setObjectName("primary");
        auto split=new QHBoxLayout;layout->addLayout(split,1);
        auto left=new QVBoxLayout;split->addLayout(left,1);
        auto bar=new QHBoxLayout;left->addLayout(bar);
        view=button(bar,"Edit plan",[&]{v->top=!v->top;updateMode();});
        button(bar,"Whole map",[&]{v->overview();updateMode();});
        button(bar,"Start",[&]{v->focus(m.start);});
        button(bar,"Station",[&]{v->focus({0,57});v->yaw=12;v->pitch=22;v->top=false;updateMode();});
        bar->addStretch();bar->addWidget(coords);
        left->addWidget(v,1);left->addWidget(help);
        auto sidebar=new QWidget;sidebar->setFixedWidth(315);split->addWidget(sidebar);
        auto right=new QVBoxLayout(sidebar);right->setContentsMargins(0,0,0,0);
        for(auto t:{"Ground","Roads","Objects","Profiles"})tabs->addTab(t);
        right->addWidget(tabs);right->addWidget(scroll);scroll->setWidgetResizable(true);
        connect(tabs,&QTabBar::currentChanged,this,[&](int i){
            idx=pt=0;v->mode=i;v->top=true;inspect();
        });
        stats->setStyleSheet("color:#8edfc8;padding:4px;");layout->addWidget(stats);
        pending.setSingleShot(true);
        connect(&pending,&QTimer::timeout,this,[&]{attempt([&]{rebuild();});});
        v->edit=[&](P p,int phase,bool shift){attempt([&]{edit(p,phase,shift);});};
        v->report=[&](QString text){coords->setText(text);};
        load(path);
    }
    void test(){
        auto original=m.json();
        edit({-45,80},0,false);
        edit({-45,80},2,false);
        ensure();
        check(m.strokes.size()>0 && original!=m.json(),"Brush failed");
        history(past,future);
        check(original==m.json(),"Undo failed");
        history(future,past);
        check(original!=m.json(),"Redo failed");
        tabs->setCurrentIndex(1);
        int count=m.roads.first().nodes.size();
        edit({58,-81},0,true);
        edit({58,-81},2,false);
        check(m.roads.first().nodes.size()==count+1,"Insert failed");
        tabs->setCurrentIndex(2);
        tabs->setCurrentIndex(3);
        load({});
        m.height=QImage(32,32,QImage::Format_Grayscale16);
        m.height.fill(Qt::white);m.range=15;m.relief=0;
        m.roads<<Road{"Track",{{{-40,0}},{{40,0}}}};
        Group g;g.path<<P(0,20);m.groups<<g;
        Group house;house.model=1;house.path<<P(0,8);m.groups<<house;
        Group row;row.model=11;row.mode=1;row.path={{-25,0},{25,0}};m.groups<<row;
        m=Map::load(m.json());rebuild();
        check(qAbs(v->scene.surface({0,0})-15)<.01 && v->scene.instances==1,"Heightmap or object failed");
        QTemporaryDir tmp;
        check(tmp.isValid(),"No temporary space");
        file=tmp.filePath("Test.cwmap");
        check(store(false) && store(false) && QFileInfo::exists(tmp.filePath("Test-game/landscape.txt")),"Save failed");
        check(Map::load(read(file)).json()==m.json(),"Reopening failed");
        qInfo()<<"World editing, heightmap and automatic export passed";
    }
    void snapshot(QString path,bool plan){
        if(plan)v->overview();
        updateMode();
        QTimer::singleShot(900,this,[=]{qApp->exit(grab().save(path)?0:1);});
    }
};
void open(){
    auto w=new WorldWindow(sample);w->setAttribute(Qt::WA_DeleteOnClose);w->show();
}
int run(QStringList args){
    if(args[1]=="--map-export"){
        check(args.size()>=4,"Usage: studio --map-export MAP.cwmap NEW_FOLDER [tile_metres]");
        Map m=Map::load(read(args[2]));
        check(Map::load(m.json()).json()==m.json(),"Project round trip failed");
        generate(m).write(m,args[3],args.value(4,"125").toInt());return 0;
    }
    QApplication::setStyle("Fusion");
    WorldWindow w(args[1]=="--world"?args.value(2,sample):sample);
    if(args[1]=="--map-test"){w.test();return 0;}
    w.show();
    if(args[1]=="--map-snapshot")w.snapshot(args.value(2),args.contains("--plan"));
    return qApp->exec();
}
}
