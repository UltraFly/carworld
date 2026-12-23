// Standalone compatibility check linked against the unmodified simulator.
#include "CWVehicle.h"
#include "CarWorld.h"
#include <cmath>
#include <cstdio>
// SDLMain normally supplies this empty destructor alongside the GUI entry point.
HJoystick::~HJoystick() {}
int main(int argc, char **argv) {
    if (argc != 3)
        return 1;
    CarWorld world(1000, argv[1]);
    auto car = new CWVehicle(argv[2]);
    world.add(car);
    if (car->Wheels.size() != 4)
        return 2;
    // Check actual terrain ray hits along both halves of each road quad.
    int samples = 0;
    for (auto &block : world.m_Landscape->MyWorldBlocks) {
        for (auto &tri : block.Triangles) {
            if (block.MyOFFVertexes.at(tri.MyI).TexCoord.x() >= 1.0 / 16)
                break;
            auto p = (*tri.Corner1 + *tri.Corner2 + *tri.Corner3) / REAL(3);
            auto hit = world.m_Landscape->GetContact(
                FixedVector(p + Point3D(0, 0, 1), Point3D(0, 0, -1)));
            if (!hit.Found || !(hit.Normal.z() > 0) || !((hit.Position - p).norm() < .02))
                return 3;
            ++samples;
        }
    }
    if (!samples)
        return 4;
    printf("%d road contacts | ", samples);
    Ref::TimeIncrement = .005;
    for (int i = 0; i < 600; i++) {
        car->MyCommand.GasBrake = i < 200 ? 0 : .65;
        car->update();
    }
    int count = 0;
    for (auto &wheel : car->Wheels)
        count += wheel.MyContact.Found && wheel.Travel > 0;
    printf("load %.0f kg | %.1f km/h | %.2f m | %d loaded wheels\n", double(car->Mass),
           double(car->GetSpeed()), double(car->MyRef.Position.y()), count);
    return !(count == 4 && std::isfinite(car->GetSpeed()) && car->MyRef.Position.y() > 3);
}
