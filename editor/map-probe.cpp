#include <SDL3/SDL.h>
#include "CWVehicle.h"
#include "CarWorld.h"
#include "H_Graphics.h"
#include <chrono>
#include <cmath>
#include <cstdio>
HJoystick::~HJoystick(){}
HWindow::~HWindow(){}
struct Window:HWindow {
    const char* GetKeyboardDescription() override{return "";}
    bool IsPressed(SDL_Scancode)override{return false;}
    HJoystick* GetJoystick()override{return nullptr;}
    void MakeCurrent()override{}
    void SwapBuffers()override{}
    int getWidth()override{return 960;}
    int getHeight()override{return 540;}
};
using Clock=std::chrono::steady_clock;
double elapsed(Clock::time_point t){return std::chrono::duration<double,std::milli>(Clock::now()-t).count();}
int main(int argc,char**argv){
    if(argc<3)return 1;
    CarWorld world(1000,argv[1]);
    auto land=world.m_Landscape;
    int hits=0,errors=0;
    auto ray=[&](double x,double y,double z,double tilt=0.){
        return land->GetContact(FixedVector(Point3D(x,y,z),Point3D(tilt,.02,-1)));
    };
    auto test=[&](double x,double y,double z,double tilt){
        auto hit=ray(x,y,z+1,tilt);
        if(!hit.Found || !(hit.Normal.z()>.87) || !(std::abs(hit.Position.z()-z)<.18)){
            if(errors<5)for(auto &block:land->MyWorldBlocks){
                auto t=block.PreviousTriangle;
                if(t && (t->Impact-hit.Position).norm()<.001){
                    for(auto v:{t->Corner1,t->Corner2,t->Corner3})printf("  %.7f %.7f %.7f\n",v->x(),v->y(),v->z());
                }
            }
            if(++errors<6)printf("Miss at %.2f %.2f expected %.2f got %.3f\n",x,y,z,double(hit.Position.z()));
        }
        hits++;
    };
    for(int dir:{-1,1}){
        for(int i=-600;i<=600;i+=(land->MyWorldBlocks.size()<10?60:1)){
            double t=dir*i*.125;
            for(double offset:{-4.8,-3.95,-.8,.8,3.95,4.8}){
                test(t,110+offset,9,.08*dir);
                if(std::abs(t)<32)test(offset,110+t,0,-.08*dir);
            }
        }
        for(int i=0;i<80;i++){
            test(0,110,9,.25);test(0,110,0,-.25);
            test(-29,-3+i*.4,0,.1);
        }
    }
    auto car=new CWVehicle(argv[2]);world.add(car);
    Ref::TimeIncrement=.005;
    for(int i=0;i<600;i++){
        car->MyCommand.GasBrake=i<200?0:.65;
        car->update();
    }
    int wheels=0;
    for(auto w:car->Wheels)wheels+=w.MyContact.Found && w.Travel>0;
    printf("%d rays, %d errors, %d loaded wheels, %.2f m driven\n",hits,errors,wheels,double(car->MyRef.Position.y()));
    // The oversized-tile run is the monolithic control. Merge only after
    // the bridge tests, since sharing the triangle cache breaks overpasses.
    auto &blocks=land->MyWorldBlocks;
    if(blocks.size()==3){
        auto &first=blocks.front();
        while(blocks.size()>1){
            auto next=std::next(blocks.begin());
            int base=first.MyOFFVertexes.size();
            first.MyOFFVertexes.insert(first.MyOFFVertexes.end(),next->MyOFFVertexes.begin(),next->MyOFFVertexes.end());
            for(auto t:next->Triangles){
                t.MyI+=base;t.MyJ+=base;t.MyK+=base;t.MyWorldBlock=&first;
                first.Triangles.push_back(t);
            }
            blocks.erase(next);
        }
        first.PreviousTriangle=nullptr;
        first.InitTriangles();
    }
    auto start=Clock::now();
    int samples=land->MyWorldBlocks.size()<10?200:4000;
    for(int i=0;i<samples;i++){
        auto hit=ray((i%2?1:-1)*.84,-375+i*500./samples,1);
        if(!hit.Found)errors++;
    }
    printf("%zu blocks, %.3f us/ray\n",land->MyWorldBlocks.size(),elapsed(start)*1000/samples);
    if(argc>3){
        if(!SDL_Init(SDL_INIT_VIDEO))return 4;
        auto w=SDL_CreateWindow("Map test",960,540,SDL_WINDOW_OPENGL|SDL_WINDOW_HIDDEN);
        if(!w || !SDL_GL_CreateContext(w)){puts(SDL_GetError());return 5;}
        Window window;
        Hgl gl(&window);
        land->draw_init();
        glMatrixMode(GL_PROJECTION);
        glLoadIdentity();
        glFrustum(-.9,.9,-.51,.51,1,500);
        glMatrixMode(GL_MODELVIEW);
        glLoadIdentity();
        glRotated(-73,1,0,0);
        glTranslated(0,70,-40);
        for(int i=0;i<24;i++){
            glClear(GL_COLOR_BUFFER_BIT|GL_DEPTH_BUFFER_BIT);
            land->draw();glFinish();
            if(i==3)start=Clock::now();
        }
        printf("%.2f ms per landscape frame, %s\n",elapsed(start)/20,glGetString(GL_RENDERER));
    }
    return errors || wheels!=4 || !(car->MyRef.Position.y()>3);
}
