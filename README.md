# CMPUT 350 HW 3

Gravity Shift is a 2D physics-based ball-rolling platformer built for
CMPUT 350 Project 3. It uses a C++20 entity-component-system engine and SFML
3.1.0. The player tilts gravity to roll a ball through ten courses, reach the
goal flag, and return to course select.

## Build and run

Run these commands from the repository root. CMake 3.28 or newer and a C++20
compiler are required. The version-8 `CMakePresets.json` is also supported by
CMake 3.28 or newer; the commands below work without using presets.

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Debug
cmake --build build --parallel 2
./build/platformer/platformer -path ./build/assets
```

CMake copies `assets/` into the build directory and re-copies the course maps
and sprite catalog during configuration. Run the configure command again after
adding or changing assets. An explicit `-path` avoids dependence on the launch
directory; the game's default is `../assets/`. Use a quoted path if the
resource directory contains spaces.

Pass `-level` to skip the title and course select and load `course_01.map`
directly for map inspection:

```sh
./build/platformer/platformer -path ./build/assets -level
```

Pass `-ending` to preview the ending screen. In this preview, all courses are
marked complete; press Enter to return to course select and see its completion
prompt:

```sh
./build/platformer/platformer -path ./build/assets -ending
```

On Linux x86-64 with GNU 9.4.0, the project imports the bundled lab SFML
libraries from `extern/sfml-3.1.0-linux-x86_64-ubuntu20.04`. Keep the entire
bundle and its existing relative directory layout. Other configurations fetch
and build SFML 3.1.0, so their initial configuration needs network access and
the platform's compiler, graphics, and audio development dependencies.

## Controls

| Input | Action |
| --- | --- |
| Space | Start from the title screen; confirm a menu selection |
| Enter or Numpad Enter | Confirm a menu selection |
| Arrows | Navigate course select and the pause menu; tilt gravity in a level |
| Left / Right | Tilt gravity slightly (15 degrees) |
| Space + Left / Right | Tilt gravity hard (35 degrees) |
| Left + Right together | Cancel the tilt and return gravity to neutral |
| Escape | Pause during a level; resume from the pause menu |
| E | Open the ending after every playable course is complete |
| Ending screen: Left / Right, Space, Enter | Move, bounce, return to course select |
| Close the window | Exit the game |

The ball is controlled by gravity rather than direct walking or jumping.
Holding an arrow key and Space selects the hard tilt; the game uses fixed tilt
angles and a fixed 30 FPS simulation so the tuned feel is consistent across
machines. Space is a confirm key on menus and a tilt modifier in a level; it
does not make the ball jump. In course select, Up/Down moves between grid rows
and Left/Right moves one course card at a time.

## Gameplay and presentation

- The game starts on a title screen, then opens a ten-course selection grid.
  Completed courses show `COMPLETE` for the current run.
- Each level has a goal flag, solid and sloped tiles, damaging spike tiles,
  optional spring tiles, an out-of-bounds reset, and a gravity-direction HUD.
  Touching a damaging tile or falling below the course returns the ball to its
  spawn point. Spring contact launches the ball upward on first contact.
- The level camera follows the ball and clamps to the course bounds. The
  backdrop uses three horizontally scrolling layers (sky/clouds, hills/trees,
  and green ground) at different parallax rates.
- The ball fill, goal glow, and avatar pulse are fragment-shader effects. The
  ball fill splits and rotates with the ball; the goal glow pulses; the avatar
  uses the pulse shader and an idle/walk animation whose speed follows the
  ball's horizontal velocity.
- Reach the goal to stop the ball, mark the course complete, play the
  completion fanfare, and draw a confetti burst. After the celebration the
  level scene is popped and course select resumes.
- After every playable course is complete, course select shows an ending
  prompt. Press E to open the ending screen, steer the bouncing avatar with
  Left/Right, bounce with Space, or press Enter to return and replay courses.
- Escape opens a pause scene with Continue, Restart Level, and Level Select
  choices. The pause scene is a frozen visual snapshot; the level below it is
  not simulated while paused.
- Sprites are packed into one atlas and drawn as a batched vertex array with
  layer ordering, optional per-sprite shaders, alpha flipping, and separate X
  and Y parallax factors.
- The engine runs the top scene only. Lower scenes stay alive, receive input
  state updates, and resume with their state intact when the top scene is
  popped. The engine calls `display()` once after the active scene finishes
  drawing. A scene may use the scene-viewport API to occupy a normalized
  sub-rectangle of the shared window; current game scenes use the full window.

## Assets and resource loading

`assets/atlas.png` and `assets/atlas.json` provide the packed sprite sheet and
frame rectangles. `assets/sprite_catalog.json` maps semantic names such as
`avatar.walk_1` and `control.gravity_arrow` to atlas frames. Course maps
`course_01.map` through `course_10.map` use the version-2 dictionary format.
`assets/shaders/` contains the three fragment shaders described above.
Gameplay sounds are loaded from the supplied `.ogg` and `.mp3` files; missing
optional sounds print a warning and do not stop the game.

`AssetPath` searches the explicit `-path`, several locations relative to the
executable, the current directory, and build-layout locations before falling
back to the requested path. Each scene owns its own sprite atlas, shader map,
and sound manager, so a `SpriteID`, shader name, or sound name is meaningful
only with the scene manager that created it.

## Checks

The project compiles with `-Wall -Wextra -Wpedantic` on GCC/Clang (or `/W4` on
MSVC). After building, the test target can be run from the repository root:

```sh
./build/engine/ECSTest
```

`ECSTest` currently exists as a smoke-test executable and exits successfully;
the HW2 gameplay regression tests have not been ported to HW3. There is no
CTest registration, so `ctest` alone does not exercise the game.

## Engine lineage

Project 3 continues the HW2 codebase. It reuses and adapts ECS storage, entity
management, math utilities, input components, movement, gravity, collision,
camera, and sound code. The scene stack, scene-owned managers, atlas sprite
batching, shaders, menus, and Gravity Shift gameplay extend that foundation.
See [ABOUT.TXT](ABOUT.TXT) for the code reuse summary and comparison method.

## Documentation

- [ABOUT.TXT](ABOUT.TXT): team contributions, implementation notes, and AI and
  other-resource credits.
- [Resource usage and engine APIs](docs/RESOURCE_USAGE.md): manager ownership,
  reference lifetimes, scene and viewport contracts, sprite/shader/sound
  lifetimes, component data, and system order.
- Engine and gameplay headers: in-source API comments describing parameters,
  return values, exceptions, resource access, and data lifetimes.

The game currently keeps completion status in memory only; it resets when the
process exits.
