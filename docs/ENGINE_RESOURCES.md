# Engine and resource ownership

## Scenes and systems

Create a scene with `engine.MakeScene()`, add systems through
`scene->GetSystemManager().AddSystem(...)`, then queue it with
`engine.AddScene(scene)`. The engine applies queued pushes and pops between
frames. Each scene owns its entity, system, window, sprite, shader, and sound
managers. Scenes share the engine's SFML window but keep independent camera
transforms and resources. A system returns `kExit` to finish its current scene.

Each scene's `SetSceneRect` accepts a normalized `sf::FloatRect` within the
shared window; the default `{0, 0, 1, 1}` fills it. The engine applies the
scene's SFML view and OpenGL scissor rectangle while its systems run, then
restores the previous render state. A scene may use `WindowManager`'s
`WindowToScene` / `SceneToWindow` conversions for points and rectangles;
`SceneToWorld` / `WorldToScene` use that scene's camera and viewport size.
World/window conversions include the viewport offset, so drawing routines that
already use absolute window pixels keep working for the full-window default.
Scene rectangles that are non-finite, outside the window, empty, or smaller
than one pixel are rejected. Returned rectangles and points are values and do
not refer to manager-owned storage.

For example, `scene->SetSceneRect(sf::FloatRect({0.f, 0.f}, {0.5f, 1.f}))`
assigns the left half of the window. Use `scene->GetSceneRect()` to read the
viewport back. `SetWorldRect` uses the selected viewport's aspect ratio, and
the scene's world center maps to that viewport's center.

Systems implement `Run(EngineView<Components...>*, SceneView<Components...>*)`.
Use the scene view for entities and scene-scoped resources; use the engine view
to request scene changes. `AddSystem` transfers ownership to the manager, and
systems run once per frame in insertion order.

## Sprite atlas

`SpriteManager::RegisterTexture(path, sourceRect)` loads the source image,
copies the selected pixel rectangle into that scene's atlas, and returns a
`SpriteID`. The ID and atlas rectangle stay valid until the scene is destroyed.
`GetSprite` returns a manager-owned sprite reference; do not retain it beyond
the manager lifetime. `SpriteSystem` batches atlas quads by shader in layer
order and presents no frame itself; `ECSEngine` calls `display()` after the
active scene finishes its systems.

Use `SpriteComponent::animationFrames` for an animation sequence of IDs from
the same manager, `framesPerAnimationFrame` for its speed, `layer` for draw
order, `shaderName` for an optional registered fragment shader, and
`parallaxFactor` for camera-relative movement (`1` follows the world and `0`
stays fixed to the camera). Screen-space sprites set `worldSpace` to false.

## Shaders and sounds

Register a fragment shader with
`scene->GetShaderManager().RegisterShader(path, name)` and set the same name on
sprite components. `GetShader` returns a borrowed pointer that remains valid
until that shader is replaced or its scene is destroyed. Register audio on the
active scene through `engine.GetSoundManager().RegisterSound(path, name)`; a
sound reference remains owned by the manager and is valid until re-registration
or scene destruction.

Managers own their SFML resources. Component IDs are non-owning handles and
must only be used with the scene manager that created them.
