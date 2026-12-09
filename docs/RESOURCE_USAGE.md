# Resource usage and engine APIs

This document summarizes the engine ownership and resource-lifetime rules used
by Gravity Shift. A resource handle belongs to the manager that created it;
keep the manager alive and do not pass its handles to another scene.
The ECS and core movement, gravity, collision, camera, input, math, and sound
code continue from HW2 and have been adapted for this game's scene architecture
and gravity-rolling mechanics. `ABOUT.TXT` records the code lineage and the
scope of an exact-line comparison with HW2.

## Ownership and access

| Resource | Owner | Lifetime and access |
| --- | --- | --- |
| Render window | Shared by `ECSEngine` and each scene's `WindowManager` | `GetWindow()` returns a copied `shared_ptr`. Closing the window affects every copy. |
| Scenes | `ECSEngine` scene stack | `AddScene` and `PopScene` queue changes between frames. `GetScene()` returns a shared owner of the top scene. |
| Entities and components | A scene's `EntityManager` | Component references are borrowed and can be invalidated by removal, replacement, or growth of that component's storage. |
| Systems | A scene's `SystemManager` | Owned by `unique_ptr`, run in insertion order, and destroyed with the scene or by `ClearSystems()`. |
| Sprites and atlas texture | A scene's `SpriteManager` | `SpriteID`s, sprite references, and texture references are valid while that manager lives. |
| Shaders | A scene's `ShaderManager` | `GetShader()` returns a borrowed pointer, invalidated when that name is replaced or the manager is destroyed. |
| Sounds and buffers | A scene's `SoundManager` | `GetSound()` returns a borrowed reference. The manager keeps buffers alive for the sounds that refer to them. |
| Course data | `CourseMap` value and `CourseSystem` copy | The map loader returns an owning value; gameplay copies or moves its data during scene construction. |

Systems receive borrowed `EngineView*` and `SceneView*` pointers for one
`Run()` call. Do not retain these pointers, manager references, or component
references after the call. Use `EngineView` for scene transitions and
`SceneView` for entities and scene-local resources.

## Scenes and systems

`ECSEngine` owns the shared window, a fallback sound manager, and the scene
stack. Each scene owns its entity, system, window, sprite, shader, and sound
managers. The engine updates input state for all scenes, but only runs and draws
the top scene. Lower scenes stay alive, so returning from pause restores the
level state. The engine clears and presents the window once per frame.

| API | Use |
| --- | --- |
| `MakeScene()` | Creates a scene with its own managers. |
| `AddScene(scene)` | Queues a scene push; it takes effect between frames. |
| `PopScene()` | Queues removal of the top scene. Pops are applied before pushes. |
| `GetScene()` | Gets a shared pointer to the top scene, or null when the stack is empty. |
| `SceneView::DoOneFrame(engine)` | Runs the scene's systems; a system returning `kExit` ends that scene. |
| `SystemManager::AddSystem()` | Takes ownership of a system and appends it to execution order. |

Each system implements `Run(EngineView*, SceneView*)` and `GetName()`. Returning
`kContinue` proceeds to the next system. Returning `kExit` stops the frame and
causes the scene to finish. Add or clear systems outside system traversal.

The course-select scene draws the parallax backdrop, then handles its menu and
the all-courses-complete prompt. Pressing E after all playable courses are
complete pushes the ending scene. That scene draws the same backdrop, then
updates the controllable avatar and recurring confetti. Enter or Escape pops
it and reveals course select, where Enter can launch a course to replay.
The level scene runs collision history, gravity controls, gravity, movement,
collision response, optional spring behavior, out-of-bounds recovery, avatar
following, camera, sprite drawing, confetti, and course completion in that
order. The pause scene draws a static level snapshot and its menu. The engine's
legacy `InputSystem`, `ScoreSystem`, and `SpawnSystem` are not installed in
these game scenes.

## Window and scene coordinates

World coordinates are used by gameplay. Scene coordinates are pixels local to
a viewport; window coordinates are absolute pixels. `WindowManager` converts
between these spaces using the camera center, world-units-per-pixel scale, and
viewport offset. Point and rectangle results are values; changing them does
not change the manager. Scalar conversions change lengths only.

`SetSceneRect()` accepts a finite, positive rectangle normalized to the window
and rejects rectangles outside `[0, 1]` or smaller than one rounded pixel.
The default is the full window. During drawing, `SceneViewportScope` applies an
SFML view and OpenGL scissor rectangle, then restores the previous render state.
Current gameplay scenes use the full-window viewport.

`SetWorldRect()` derives camera center and scale from a world rectangle whose
aspect ratio matches the viewport. `GetWindowBounds()` returns the visible
world rectangle. The parallax overload `WorldToWindow(point, kx, ky)` is kept
for compatibility; current sprite parallax is applied by `SpriteSystem`.

## Entities and component data

Every component used by a scene must appear in `ROLLING_GAME_COMPONENTS`.
Entity and component ids are handles, not owners. Check entity validity and
component presence before access. Entity creation can grow storage, so reacquire
entity iterators and component references after adding entities or components
of the same type.

| Component | Meaning in the game |
| --- | --- |
| `LocationComponent` | Entity origin; sprite and collision bounds are offsets from it. |
| `MovementComponent` | Per-frame velocity applied by `MovementSystem`. |
| `GravityComponent` | Per-frame acceleration used by `GravitySystem`. |
| `PhysicsComponent` | Ball rotation, restitution, friction, and impact-sound cooldown. |
| `CollisionComponent` | Collision shape and bounds, previous-frame box, contact flags, and damage/static tags. |
| `InputComponent` | Current and previous key states updated by the engine and read by controls/menus. |
| `CameraComponent` / `CameraFollower` | Camera position, scale, follow bands, bounds, and target entity. |
| `CameraShake` | Temporary camera display offset and remaining frame count. |
| `SpriteComponent` | Sprite handle, bounds, layer, shader, animation, flip, and parallax settings. |
| `RespawnComponent` | Position restored after damage or falling out of the course. |
| `ScoreComponent` / `SpawnComponent` | Legacy engine features retained in the component pack; their systems are not used by current scenes. |

Gameplay simulation values are tuned per frame at 30 FPS. Gravity, velocity,
friction, restitution, spring timing, and animation timing assume that update
rate.

## Sprites, animation, and shaders

`SpriteManager::RegisterTexture(path, sourceRect)` loads an image and copies
the selected pixel rectangle into the scene's 2048-by-2048 atlas. Repeated
path/rectangle requests reuse a `SpriteID`. The source image may be released
after registration; the manager owns the atlas texture and sprite objects.
Invalid paths or rectangles throw during registration, and invalid sprite IDs
throw when accessed.

`SpriteAtlas` reads `atlas.json` and `sprite_catalog.json`, registers frames in
the manager, and maps semantic names to IDs. It is a setup helper; destroying
it does not invalidate IDs because the manager owns the sprites. IDs must only
be used with their originating scene's `SpriteManager`.

`SpriteSystem` updates component animation and builds a batched SFML vertex
array. It draws in ascending layer order, switching batches when the shader
changes. Lower layers draw first. Parallax factors of `1` follow the world, `0`
stay fixed relative to the camera, and intermediate values scroll more slowly.
The three backdrop layers use horizontal factors `0.08`, `0.16`, and `0.28`;
vertical parallax is disabled. The system does not clear or present the window.

`ShaderManager` owns shaders by name. `GetShader()` returns a borrowed pointer;
re-registering that name replaces it. The game uses `ball-fill` for the ball,
`goal-glow` for the goal, and `pulse` for the avatar. Sprite shaders receive a
`time` uniform from `SpriteSystem`; screen-space effects receive their own
uniforms from level drawing code. Shader pointers are scene-local.

## Sounds and asset paths

`SoundManager::RegisterSound(path, name)` owns both an `sf::SoundBuffer` and
the `sf::Sound` that refers to it. `GetSound()` returns a borrowed reference
until the sound is replaced or the manager is destroyed. `HasSound()` supports
optional sound playback; unknown names passed directly to `GetSound()` or
`PlaySound()` throw. Each scene has a separate sound manager, and the engine
uses its fallback manager only when no scene is active.

`AssetPath()` checks the explicit `-path` resource directory, paths relative
to the executable, and common source/build directories. CMake copies `assets/`
into the build tree. Pass `-path ./build/assets` when launching from the
repository root to select that copy directly.

## Map format

`LoadCourseMap()` reads a version-2 dictionary map. The dictionary maps one
character to a texture, atlas source rectangle, and collision rectangle. The
map header gives origin, tile size, columns, and rows; map rows use dictionary
characters, `.` for empty space, `P` for the player spawn, and `F` for the goal.
The loader returns terrain, markers, bounds, and dictionary data by value. It
throws `std::runtime_error` for unreadable or malformed maps, undefined tile
symbols, missing rows, or missing/duplicate markers.
