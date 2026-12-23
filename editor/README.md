# CarWorld Studio

Studio is a separate Qt 6 desktop application. The original CMake project and historic data remain independent. The ready-to-use collection lives in [pack](../pack).

Choose **World editor** to open [Valdora and the continuous terrain tools](WORLDS.md). For quick startup, use `build/studio/studio --world` to skip loading the vehicle collection. The instructions below cover the original route and vehicle workspace.

![CarWorld Studio with Switchback Pass and the rally hatch](preview.png)

## Build and run

Use Linux with a desktop OpenGL compatibility context, Qt 6 Widgets and OpenGLWidgets, Assimp, a C++17 compiler and CMake. Ubuntu 26.04 packages include build-essential, cmake, qt6-base-dev and libassimp-dev. From the repository root run

```sh
cmake -S editor -B build/studio -DCMAKE_BUILD_TYPE=Release
cmake --build build/studio -j 3
./build/studio/studio
```

Studio opens the five imported vehicles from the bundled collection. Selecting **Apex Circuit** selects **Ferrari**. You can still select **Murasama** or any other vehicle afterward. Run `build/studio/studio --road 2` to open directly on the circuit. New opens another copy. Use **Parametric** on a copy to replace an imported body with a simple editable shell. See [model credits](../pack/vehicle/CREDITS.md). **Open** also accepts [Collection.cwstudio](../pack/Collection.cwstudio). Use **Save as** for a separate project. The JSON file holds all four road designs and five vehicles, including any imported geometry and textures. Save before closing. **Drive** uses your current changes even before saving.

Select a route and any car independently. Choose **Start**, **Full route** or **Vehicle**. Drag the 3D view to orbit, right-drag to pan and scroll to zoom. Wireframe reveals the exported triangles.

* In **Terrain**, drag a point in the small map, double-click to insert after the selection or use Insert for a midpoint. Adjust elevation, road width and bank at each point. Roads are closed Catmull–Rom splines. Point 1 becomes the origin and its tangent becomes forward. Leave a straight, level stretch at the start. Allow room for the shoulders and avoid crossings, tight reversals and overlapping sections. The engine returns the first matching surface. There is no bridge clearance solver or automatic check for self-intersections.
* In **Vehicle**, choose paint, dimensions, axle spacing, track, tyre radius, mass and suspension. Adjust thrust, braking, grip and front steering. Axle and left/right settings are symmetric. Watch wheel alignment after changing dimensions. The body is visual. Wheel rays determine ground contact.
* Each preset has a matching wheel profile and a 1024 × 1024 rim texture. The 2048 × 2048 parametric body texture has the top view, two side profiles, nose and tail, then the material swatches. Studio regenerates both textures on export. Keep manual paint edits in a separate copy. The generators read the tread and trim from `editor/materials/`.
* **Import body** replaces the shell of the selected car. Supply a static body without wheels. For OBJ, glTF and GLB use Y up and −Z forward. Native CarWorld OFF and OFF2 use Z up and +Y forward. The model is fitted to the selected dimensions. Use triangulated or convex native faces. The converter reads diffuse colours and base-colour maps with UVs in [0,1]. It flattens transforms and packs images into one texture. Animation, transparency, advanced materials and repeating UVs are not preserved. Use up to 100,000 triangles and 64 materials. Smaller models perform better in the historic renderer. **Parametric** removes the imported body and restores the generated one.
* **Drive** exports a temporary game directory. Studio looks for build/carworld or asks for the executable if missing. With the game focused use arrow keys to drive, Space for handbrake, F2 to cycle views and F3 to reset. Close the game to return. Running CarWorld from its own original build folder still uses the historic data.

## File conventions

The five vehicle definitions are `kafka.vhc`, `murasama.vhc`, `rangerover.vhc`, `bmw.vhc` and `ferrari.vhc` in [data/Vehicles](../data/Vehicles). Each body uses the same filename stem for its OFF2 model and PNG texture. All four wheels use one `-wheel.off` model and one `-wheel.png` texture per car. Both sides of the mesh have a rim face. The Ferrari uses the wheel’s X scale to make the rear tires wider.

Vehicle exports share matching positions and UVs when face normals are within four degrees of the first face at that index. CarWorld averages normals at shared vertices. The exporter keeps separate indices at sharp edges and texture seams. It writes positions to six decimal places, retaining full float precision around thin triangles. Five decimal places for UVs limit rounding to about 0.021 texel on the 4096 × 4096 body texture. Pack exports use maximum lossless PNG compression. Drive uses standard compression for faster startup.

Studio derives filenames from vehicle labels using lowercase ASCII letters and digits. Pack export rejects duplicate stems. **Drive** writes the current design into a temporary directory, then passes `--vehicle` and `--landscape` to CarWorld. Launch the game without arguments for the original truck and landscape.

* [CarWorldClasses.cpp](../src/CarWorldClasses.cpp) reads the block count followed by relative filenames. Each [WorldBlock](../src/WorldBlock.cpp) contains vertex and triangle counts, XYZ and UV per vertex, then zero-based indices i j k and a surface flag. A position, forward vector and up vector define the next block's frame. The exporter uses one block with an identity exit. Road triangles come first, with clockwise winding from above. Surface strips sample different parts of CWRoad.png. Background.off carries its own panorama.
* [H_Object.cpp](../src/H_Object.cpp) reads OFF with vertex, face and edge counts, XYZ positions and polygon rows containing count, indices and RGB. OFF2 adds a texture filename relative to the mesh and UV per vertex. CarWorld computes normals using the third edge crossed with the second. Studio exports clockwise textured triangles.
* [CWVehicle.cpp](../src/CWVehicle.cpp) reads a CWVehicle tag and individual CWWheel elements with explicit closing tags. RelPos sets the unloaded wheel contact location, MaxTravel is negative and WheelRadius offsets the rendered wheel. The export estimates spring compression at rest from mass × 9.8 / (4 × spring stiffness). AccelFactor supplies wheel thrust. The MaxTorque field is retained for compatibility. Surface graphics do not change tyre grip.

## Verification and regeneration

```sh
ctest --test-dir build/studio --output-on-failure
python3 editor/verify-pack.py
python3 editor/test-imports.py build/studio/studio
./editor/check-pack.sh
./editor/check-render.sh
QT_QPA_PLATFORM=offscreen build/studio/studio --pack /tmp/new-carworld-pack
```

The last command needs a new, unused output directory and writes the bundled vehicles to `data/Vehicles/` and the courses to `terrain/1/` through `terrain/4/` inside that directory. The driving probe uses the existing Linux game build under build/ with CMake Unix Makefiles and its linked dependencies. It checks a downward contact ray at the centre of every road triangle and runs a short straight-line physics simulation for each pairing, checking loaded wheels and forward motion. The renderer check starts all 20 vehicle and terrain combinations with SDL offscreen and checks the game logs. A full lap and driving feel still require playtesting.
