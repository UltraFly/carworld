# Offline vehicle conversion

Studio opens the finished collection without these tools. This converter is for rebuilding the four imported bodies from their [credited sources](../../pack/vehicle/CREDITS.md). It uses the Assimp importer and meshoptimizer 0.22. The material names and axle measurements are specific to these files.

Build Studio normally. For an offline rebuild on Linux, create a fresh directory under `build/` and run the following there with the meshoptimizer development package available.

```bash
g++ -std=c++17 -O2 -I../../editor \
  $(sed -n 's/^CXX_INCLUDES = //p' ../studio/CMakeFiles/studio.dir/flags.make) \
  -DSTUDIO_ROOT="\"$(realpath ../..)\"" ../../editor/conversion/fleet.cpp \
  ../studio/CMakeFiles/studio.dir/{import,design,terrain,vehicle,wheels}.cpp.o \
  -lQt6Gui -lQt6Core -lmeshoptimizer -lassimp -o fleet
QT_QPA_PLATFORM=offscreen ./fleet
```

Place the two Speed Dreams directories in `cars/` with the original AC3D and PNG files. Place the two downloaded glTF binaries beside the executable as `range.glb` and `bmw.glb`. The converter writes a standalone project and named vehicle files in `data/Vehicles/`. The four numbered folders hold intermediate source geometry. Use a fresh directory to keep the conversion separate from edited projects.

The texture layout places the overhead view first, then the sides, then the front and back. The right edge holds trim and other overlapping surfaces. The converter samples original UVs for textured surfaces and bakes glass, clear coat and lighting before export. Stationary brake parts are excluded from the rotating wheel meshes.
