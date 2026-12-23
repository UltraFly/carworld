# World editor

Build [Studio](README.md) and click **World editor**, or open the example directly from the repository root.

```sh
./build/studio/studio --world pack/Valdora.cwmap
```

**Valdora** covers 2 × 2 km. The start points north towards the service station. Go straight under the viaduct for the village, or turn left at the first junction for the pass. Turn right for the industrial estate and the road across the bridge. The southern and northern loops rejoin the valley. The back roads include gravel.

**Edit plan** switches to the editable top view. Use the wheel to zoom around the pointer and the right button to pan. **Whole map** fits the square. In **3D preview**, drag with the left button to orbit. The preview draws the actual export triangles with extra distance and simple directional shading. The simulator has a 500 m far plane, its own lighting, and the original Studio mountain panorama.

## Working on a map

- **Ground** starts with a 2001 × 2001 elevation grid. Import an image with north at the top. Black maps to base Z and white adds the specified height range. Relief adds procedural hills. Set it to zero for a pure heightmap. Use negative brush strength for excavation. Brush edits replay after changes to the base. Shift-click sets the start. Heading is clockwise from north. Ensure a level starting area and select the upper surface for a bridge start.
- **Roads** creates open splines. Choose **New road** and click to add points. Click a handle to select it or drag to move it. Shift-click inserts after the selected point. Use the arrow buttons to centre each point. The minus button removes it. A point samples terrain unless its elevation is set explicitly. Fix both ends to grade the span. Crossings at grade merge automatically. Keep approaches at similar heights.
- **Profiles** edits the shared presets. Duplicate one to make a local change. Strips run left to right along the road. Each has a width, starting height relative to the centreline, slope in percent and surface. The widest strip anchors transitions. Strips on either side interpolate in order, shrinking to zero where absent. Keep compatible strip order through transitions. Width and banking can also vary per road point. Narrow features are approximate on the adaptive mesh.
- For a **bridge**, mark the outgoing interval of a road and set elevated approaches on both sides. Keep the span clear of hills and provide enough height for the lower route. The editor avoids lower roads when placing piers. Check clearance in the preview. There is no automatic bridge engineering or vehicle collision solver.
- **Objects** edits the current placement. Click **New group** before changing the type to add a separate one. Click the map for a single instance, a series of control points or an area boundary. Studio skips built-in trees and buildings within 0.5 m of a road, including shoulders, junctions and bridges. The check uses a circle around the scaled model, so a nearby building may need more room even if its walls appear clear. Placement points remain editable. Area scatter also uses deterministic jitter and skips steep slopes. Use a wide concrete road profile for a drivable yard. Place buildings around it. Imported geometry uses the model's origin, in metres. Use Y-up OBJ or glTF, or Z-up CarWorld OFF. Six embedded imported models fit the shared atlas, with 128 × 256 pixels per model. Keep meshes small.
- **Undo** and **Redo** cover the last 60 changes. **Save** creates a single versioned JSON project and an adjacent generated game folder named after it with a `-game` suffix. Keep personal files out of that generated folder. Save a copy of the bundled map. **Export** creates a separate portable directory. **Drive** uses the current edits and a vehicle from `data/Vehicles` in a temporary session.

## Command line

```sh
QT_QPA_PLATFORM=offscreen build/studio/studio --map-export pack/Valdora.cwmap /tmp/new-valdora
build/carworld --vehicle data/Vehicles/ferrari.vhc --landscape data/Landscape/valdora/landscape.txt
python3 editor/verify-world.py data/Landscape/valdora
editor/check-map.sh
RENDER=1 editor/check-map.sh 80 125 200 4000
```

The optional last export argument is the block size in metres. The native test needs a Linux Makefiles game build and its original link dependencies. The oversized control combines the layers in memory after checking the crossing. Rendering measurements use a hidden 960 × 540 context and synchronized landscape draws. They exclude the car, background and simulation.

## Engine constraints

Terrain, road strips and intersections use one mesh. A bridge is a separate layer. Each output block has an identity exit transform. The manifest lists decks first, ground second and props last. This keeps the cached last triangle for the lower road separate from the deck. CarWorld accepts the first ray hit and can still hit scenery if the terrain is missed. There is no solid chassis collision. The renderer submits every block even when it is off screen. The project keeps small editable recipes for procedural objects and brushes. Export bakes positions and materials into the stock landscape files.

## Choosing a block size

The default starts with **125 m** tiles. Ground tiles with more than 1,200 triangles split once into four quadrants, with a minimum size of 25 m. This keeps the wheel search local around dense junctions. The whole-map benchmark disables subdivision.

The road generator finds the pavement boundary on each intersected mesh edge. It measures the end of each painted approach along its centreline, then cuts the pavement at that station. The Valdora verification script checks the pass against the project centreline, measures the line ends at the station crossroads and checks the concrete joint at the south entrance.

The following comparison used the 197,342-triangle development export on the Intel HD Graphics 5000 before adaptive block subdivision and the junction revisions. Timings are indicative single runs under varying system load. The contact tests alternate deck and lower road, include tilted rays, and traverse the deck in both directions. The timing loop samples the main road independently.

| Tile size | Draw blocks | µs per ray | ms per landscape frame | Crossing and station checks |
| --- | ---: | ---: | ---: | --- |
| 80 m | 892 | 82.6 | 23.3 | 21,024 passed |
| 125 m | 403 | 71.6 | 23.7 | 21,024 passed |
| 200 m | 184 | 37.8 | 28.2 | 3 misses in 21,024 |
| Whole map | 1 | 5,210 | 16.8 | 170 misses in 840 with the three layers still separate |

Large blocks allow distant triangles into the wheel search. The 200 m and whole-map controls deliberately test that failure mode and can return a nonzero exit status. Smaller blocks trade draw calls for fewer candidate triangles. 125 m passed both routes with fewer draw calls than 80 m. Other maps and vehicles should be checked independently.
