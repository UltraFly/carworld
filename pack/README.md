# CarWorld driving collection

## Valdora

[Valdora](Valdora.cwmap) is a 2 × 2 km editable countryside map. Use the [world editor](../editor/WORLDS.md) to edit the road network, heightmap and scenery. The game reads the [export](../data/Landscape/valdora/landscape.txt) directly.

```sh
build/carworld --vehicle data/Vehicles/ferrari.vhc --landscape data/Landscape/valdora/landscape.txt
```

## Original collection

Open [Collection.cwstudio](Collection.cwstudio) in [CarWorld Studio](../editor/README.md) to edit the designs or drive any pairing. The game reads the five vehicles from [data/Vehicles](../data/Vehicles) and the four courses from the locally generated `pack/terrain/` folder. Studio can drive these courses directly. To generate the folder for the scripts on a fresh checkout, run the following from the repository root after building Studio.

```sh
QT_QPA_PLATFORM=offscreen build/studio/studio --pack build/generated-pack
mv build/generated-pack/terrain pack/terrain
```

| Terrain folder | Terrain | Loop length | Vehicle file |
| --- | --- | ---: | --- |
| 1 | Switchback Pass · hillside turns and pines | 1,294 m | `kafka.vhc` |
| 2 | Apex Circuit · banked turns and striped kerbs | 1,722 m | `ferrari.vhc` (default), `murasama.vhc` |
| 3 | Red Mesa Trail · ridges and rough surfaces | 1,066 m | `rangerover.vhc` |
| 4 | Vector Proving Ground · ramp, slalom and suspension strip | 1,232 m | `bmw.vhc` |

In Studio, Apex Circuit selects Ferrari automatically. Select Murasama or any other car to override it. The game still uses the original truck and landscape when launched without arguments.

See [vehicle sources and licensing](vehicle/CREDITS.md). The BMW model carries a noncommercial license. Check [Ferrari redistribution terms](vehicle/458/README.md) before sharing any build containing these assets.

## Switchback Pass

Run `./pack/drive-switchback.sh` from the repository root on Linux after building the game. Press F2 twice for the chase camera. The launcher pairs terrain 1 with the rally hatch in a temporary game directory. Starting the executable in `build/` still loads the original landscape.

![Switchback Pass in the CarWorld chase camera](switchback-pass.png)

The 1,294 m course runs in the opposite direction to the original Studio preset to open the valley view on the right. The rock cut, chalet, firs, guardrails and chevrons are geometry in the course block. Distant hills are a panoramic backdrop. Road shading is baked into the surface texture. Studio regenerates these assets from the generated source textures in [editor/alpine](../editor/alpine).

## Other pairings

From the repository root, choose the vehicle and terrain independently.

```sh
./build/carworld --vehicle data/Vehicles/ferrari.vhc --landscape pack/terrain/2/landscape.txt
```

Use the arrow keys to drive, F2 to switch cameras, F3 to reset and Space for the handbrake. The courses are free-drive loops. Markers and scenery are visual guides. The original game has no timing gates or solid vehicle body collisions.
