# Orientation Block

**Build in new directions.** Use a small adjustable cube to start tilted foundations, horizontal walls and other supported builds in orientations the normal build tools do not readily provide.

**Now supports whole-blueprint snapping!** Place entire blueprints on Orientation Block faces or rotated foundations, with the whole build following the new orientation. The arrangement and relative rotations of everything inside are preserved. Use **Default blueprint build mode**; the blueprint attaches by its bottom-centre.

![Orientation Block in action: an angled structure and the cube controls, including rotation, slope and millimetre offsets.](https://raw.githubusercontent.com/orbittoaster/OrientationBlock/main/docs/images/OrientationBlock-gameplay.png)

![A whole blueprint hologram aligned to a new orientation in Default build mode.](https://raw.githubusercontent.com/orbittoaster/OrientationBlock/main/docs/images/OrientationBlock-blueprint.png)

**Whole-blueprint snapping:** place an entire build in a new orientation while preserving the arrangement of its parts.

The cube establishes a local building orientation. Continue snapping supported pieces to the structure you have placed, using that orientation as the reference. The structure does not depend on keeping the cube after placement.

## What you can do

- **Adjust the slope from 0° to 45°**, in 1° steps by default.
- **Rotate around the centre or a selected corner**, with 1° fine rotation by default.
- **Choose any of the four base corners** as the rotation pivot. An orange marker shows the selected corner.
- **Lock and micronudge the cube in 1 mm steps.** The offset display shows its local X, Y and Z movement.
- **Continue an oriented build from placed pieces.** Supported foundation, wall and other attachment relationships follow the new local orientation.

The supported placement paths include foundations, walls, beams and beam connectors, pillars, walkways, ladders, storage, ordinary floor-mounted machines, power poles, wall outlets and supported lights. Normal costs and connection requirements still apply.

![Concrete arches and circular openings built with rotated pieces.](https://raw.githubusercontent.com/orbittoaster/OrientationBlock/main/docs/images/OrientationBlock-arches.png)

![Detail of a curved concrete entrance and doorway.](https://raw.githubusercontent.com/orbittoaster/OrientationBlock/main/docs/images/OrientationBlock-doorway.png)

## Getting started

1. Open the Build Menu and find **Orientation Block** under **Organization → Utility**.
2. Position the cube and adjust its slope and rotation. Each cube costs **2 iron plates and 1 iron rod**.
3. Press **H** to lock the hologram when you want fine positioning. Hold **Left Shift** while nudging for 1 mm steps.
4. Place the cube, then use one of its faces as the reference for your build.
5. Continue from the pieces you have placed. You can dismantle the reference cube when you no longer need it.

## Default controls

| Action | Controls |
| --- | --- |
| Standard quarter-turn rotation | Scroll wheel |
| Fine rotation around the centre | Left Shift + J + Scroll |
| Fine rotation around the selected corner | Left Shift + L + Scroll |
| Select the next pivot corner | Left Shift + I |
| Adjust slope | Left Shift + K + Scroll |
| Lock / unlock the hologram | H |
| Nudge while locked | Arrow keys |
| Vertical nudge while locked | Page Up / Page Down |
| Micronudge in 1 mm steps | Hold Left Shift while nudging |

Arrow pairs move along two perpendicular cube-local X/Y axes. Vertical nudge uses local Z. Rotate and change slope before locking; unlock again to adjust them.

The I/J/K/L bindings and the rotation/slope step sizes can be changed in **Mod Configuration**. The settings also include an option to centre supported buildables on the block. The normal game controls above can differ if you have rebound them.

## Compatibility and scope

- **Windows clients (Steam and Epic binaries included).** Gameplay tested on Steam in single-player on game build **523335** (shown in the supplied gameplay screenshot as 1.2.5.2).
- Requires **Satisfactory Mod Loader 3.12.1 or a compatible later 3.x version**. Players do not need an Unreal SDK or development tools.
- **Multiplayer has not been validated. No dedicated-server build is included.**
- Power cables keep the game's native endpoint connection behavior. They are not rigid objects that attach to the cube.
- Belts, pipes, rails, resource extractors and other specialized systems keep their native placement rules. This is not a promise of arbitrary-angle support for every buildable or every other mod.
- Whole-blueprint oriented placement supports cube faces and the top surface of rotated flat foundations in Default build mode. Native blueprint snapping and automatic-connection modes remain unchanged.
- Compatibility with other mods that change snapping has not been exhaustively tested.

## AI Usage Transparency

This mod was developed with AI assistance.

The gameplay screenshots are actual in-game captures supplied by the author, not AI-generated scenes. **The mod does not run generative AI in-game or connect to AI services.**

## Network Activity Transparency

Orientation Block does not implement external network requests, telemetry, analytics or AI-service connections. It uses the game's own systems; any normal game multiplayer synchronization is separate from external services.

## Credits

**Author:** orbittoaster

**Discord display name:** Begzy

[Source code](https://github.com/orbittoaster/OrientationBlock) · [Report a bug](https://github.com/orbittoaster/OrientationBlock/issues)

Released under the MIT license. The license notice is included with the distribution.

When reporting a problem, include your game build, mod version, other snapping mods, the affected building and the steps needed to reproduce it. A screenshot or short clip helps.


## Source and building

This repository contains the Orientation Block plugin source and authored Unreal assets for version 1.2.0. It does not contain the game, Unreal Engine, SML, build outputs or development logs.

Use a Satisfactory modding starter project with game headers compatible with build 520140 and SML 3.12.1. The released client binaries were built with the Coffee Stain Unreal Engine 5.6.1 SDK revision 87. Players do not need these development tools.

1. Set up the compatible starter project using the [Satisfactory modding documentation](https://docs.ficsit.app/satisfactory-modding/latest/index.html).
2. Copy `plugin/OrientationBlock` into the starter project's `Mods` directory.
3. Generate project files and build the editor target, including the OrientationBlock and OrientationBlockEditor modules.
4. Open the starter project and use Alpakit Release to package OrientationBlock for Windows Steam and Epic clients.

The authored assets are included. Optional texture generation is provided in `tools/make_texture_maps.py`; `tools/import_assets.py` runs inside the Unreal editor with the Python plugin enabled and `ORIENTATION_BLOCK_MAPS` pointing to the generated images. The editor module also contains the asset builder and geometry verification routines.

The included source is a public release snapshot. Internal development history and local machine configuration are intentionally excluded.
