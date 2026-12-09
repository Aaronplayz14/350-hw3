#pragma once

#include <memory>
#include <stdexcept>
#include <string>
#include <vector>

#include <SFML/Graphics.hpp>
#include <SFML/OpenGL.hpp>

#include "Scene.h"
#include "InputComponent.h"

namespace ECSEngine {

template <typename... Components>
class EngineView {
public:
    virtual ~EngineView() = default;
    virtual std::shared_ptr<SceneView<Components...>> GetScene() = 0;
    virtual std::shared_ptr<SceneView<Components...>> MakeScene() = 0;
    virtual void AddScene(std::shared_ptr<SceneView<Components...>> scene) = 0;
    virtual void PopScene() = 0;
    virtual SoundManager& GetSoundManager() = 0;
    // Compatibility accessors for code written before managers moved into scenes.
    virtual SpriteManager& GetSpriteManager() {
        auto scene = GetScene();
        if (!scene) throw std::logic_error("No active scene has a SpriteManager");
        return scene->GetSpriteManager();
    }
    virtual EntityManager<Components...>& GetEntityManager() {
        auto scene = GetScene();
        if (!scene) throw std::logic_error("No active scene has an EntityManager");
        return scene->GetEntityManager();
    }
    virtual WindowManager& GetWindowManager() {
        auto scene = GetScene();
        if (!scene) throw std::logic_error("No active scene has a WindowManager");
        return scene->GetWindowManager();
    }
};

//-----------------------------------------------------------------------
/**
 * @brief Applies one scene's viewport for a single scene draw pass.
 *
 * The scope clips drawing to the scene's pixel rectangle with an OpenGL
 * scissor box and installs an SFML view that keeps absolute window-pixel
 * coordinates. Its destructor restores the previous view and scissor state so
 * the next scene starts from a clean render state.
 *
 * Implemented with the help of AI.
 */
//-----------------------------------------------------------------------
#if defined(__clang__)
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wdeprecated-declarations"
#endif
class SceneViewportScope {
public:
    SceneViewportScope(sf::RenderWindow& window, const WindowManager& windowManager)
        : mWindow(window), mPreviousView(window.getView()),
          mScissorWasEnabled(glIsEnabled(GL_SCISSOR_TEST) == GL_TRUE) {
        glGetIntegerv(GL_SCISSOR_BOX, mPreviousScissor);

        const sf::IntRect viewport = windowManager.GetSceneViewportPixels();
        const int windowHeight = static_cast<int>(window.getSize().y);
        glEnable(GL_SCISSOR_TEST);
        glScissor(viewport.position.x,
                  windowHeight - viewport.position.y - viewport.size.y,
                  viewport.size.x, viewport.size.y);

        // Keep absolute window-pixel drawing coordinates, but map and clip
        // them to the scene's normalized viewport.
        window.setView(windowManager.GetSceneView());
    }

    SceneViewportScope(const SceneViewportScope&) = delete;
    SceneViewportScope& operator=(const SceneViewportScope&) = delete;

    ~SceneViewportScope() {
        mWindow.setView(mPreviousView);
        glScissor(mPreviousScissor[0], mPreviousScissor[1],
                  mPreviousScissor[2], mPreviousScissor[3]);
        if (mScissorWasEnabled)
            glEnable(GL_SCISSOR_TEST);
        else
            glDisable(GL_SCISSOR_TEST);
    }

private:
    sf::RenderWindow& mWindow;
    sf::View mPreviousView;
    GLint mPreviousScissor[4]{};
    bool mScissorWasEnabled;
};
#if defined(__clang__)
#pragma clang diagnostic pop
#endif

//-----------------------------------------------------------------------
/**
 * @brief Owns the shared window and the scene stack.
 *
 * Only the top scene runs and draws. Scenes request transitions through
 * AddScene/PopScene; those changes are queued and applied between frames so a
 * system can safely request a transition while it is running. Input state is
 * broadcast to every scene, including scenes below the top one, so a paused
 * scene does not resume with stale held keys.
 *
 * Implemented with the help of AI.
 */
//-----------------------------------------------------------------------
template <typename... Components>
class ECSEngine final : public EngineView<Components...> {
public:
    ECSEngine(unsigned int width, unsigned int height, const std::string& name)
        : mWindow(std::make_shared<sf::RenderWindow>(sf::VideoMode({width, height}), name)) {
        // A held key should not keep re-firing KeyPressed events; systems read
        // the persistent keydown bitset instead.
        mWindow->setKeyRepeatEnabled(false);
        // Physics (gravity, friction, restitution) is tuned in per-frame units,
        // following the 30 FPS convention from HW2. Without a cap the loop runs
        // uncapped and the simulation speeds up on faster machines/displays.
        mWindow->setFramerateLimit(30);
    }
    ~ECSEngine() override = default;

    //-------------------------------------------------------------------
    /**
     * @brief Runs the window/event loop at the engine's fixed 30 FPS.
     *
     * Each frame snapshots input, applies queued scene changes, clears the
     * window, runs and draws only the top scene, applies any new scene
     * changes, draws debug overlays, and presents the frame exactly once.
     */
    //-------------------------------------------------------------------
    void Run() {
        while (mWindow->isOpen()) {
            if (!ProcessEvents()) break;
            ApplySceneChanges();
            if (mScenes.empty()) break;
            // Match the backdrop's solid sky colour so any brief uncovered
            // edge never flashes black (especially on zoomed-out courses).
            mWindow->clear(sf::Color(195, 227, 255));
            {
                SceneViewportScope viewport(*mWindow, mScenes.back()->GetWindowManager());
                if (mScenes.back()->DoOneFrame(this) == kSceneDone) ++mPendingPops;
            }
            ApplySceneChanges();
            DebugDraw();
            mWindow->display();
        }
    }

    /// @brief Returns the top scene, or null when the stack is empty.
    /// @note The returned shared_ptr extends the scene's lifetime if retained.
    std::shared_ptr<SceneView<Components...>> GetScene() override {
        return mScenes.empty() ? nullptr : mScenes.back();
    }
    /// @brief Creates a scene with its own managers and shares the engine window.
    std::shared_ptr<SceneView<Components...>> MakeScene() override {
        return std::make_shared<ECSScene<Components...>>(mWindow);
    }
    // Legacy engine-level manager access forwards to the top scene, or the
    // most recently queued scene before Run() starts.
    SystemManager<Components...>& GetSystemManager() { return RequireScene()->GetSystemManager(); }
    EntityManager<Components...>& GetEntityManager() override { return RequireScene()->GetEntityManager(); }
    SpriteManager& GetSpriteManager() override { return RequireScene()->GetSpriteManager(); }
    WindowManager& GetWindowManager() override { return RequireScene()->GetWindowManager(); }
    //-------------------------------------------------------------------
    /**
     * @brief Queues a scene push for the next scene-change application point.
     * @param scene Scene to push; null values are ignored.
     */
    //-------------------------------------------------------------------
    void AddScene(std::shared_ptr<SceneView<Components...>> scene) override {
        if (scene) mNewScenes.push_back(std::move(scene));
    }
    /// @brief Queues one scene pop; pops are applied before pending pushes.
    void PopScene() override { ++mPendingPops; }
    /// @brief Returns the top scene's sound manager, or the engine fallback.
    SoundManager& GetSoundManager() override {
        return mScenes.empty() ? mSoundManager : mScenes.back()->GetSoundManager();
    }

private:
    //-------------------------------------------------------------------
    /**
     * @brief Returns the top/queued scene required by legacy manager access.
     * @throws std::logic_error when no scene has been created or queued.
     */
    //-------------------------------------------------------------------
    std::shared_ptr<SceneView<Components...>> RequireScene() const {
        if (!mScenes.empty()) return mScenes.back();
        if (!mNewScenes.empty()) return mNewScenes.back();
        throw std::logic_error("Create and add a scene before requesting its managers");
    }
    //-------------------------------------------------------------------
    /**
     * @brief Applies pending pops first, then pending pushes, between frames.
     */
    //-------------------------------------------------------------------
    void ApplySceneChanges() {
        while (mPendingPops > 0 && !mScenes.empty()) {
            mScenes.pop_back();
            --mPendingPops;
        }
        mPendingPops = 0;
        for (auto& scene : mNewScenes) mScenes.push_back(std::move(scene));
        mNewScenes.clear();
    }
    //-------------------------------------------------------------------
    /**
     * @brief Updates input state for every scene and drains window events.
     * @return false when the window closed or should stop running.
     */
    //-------------------------------------------------------------------
    bool ProcessEvents() {
        // Remember this frame's starting key state before applying new events,
        // so systems can detect a fresh press with keydown && !lastKeydown.
        // Every scene is updated, not just the top one: a scene below a pause
        // menu must still see releases, otherwise keys held at pause time stay
        // stuck down when the scene resumes.
        for (auto& scene : mScenes) {
            auto& entities = scene->GetEntityManager();
            for (auto& entity : entities) {
                if (!entity.IsValid()) continue;
                const EntityID id = entity.GetID();
                if (!entities.template HasComponent<InputComponent>(id)) continue;
                auto& input = entities.template GetComponent<InputComponent>(id);
                input.lastKeydown = input.keydown;
            }
        }
        while (const std::optional event = mWindow->pollEvent()) {
            if (event->is<sf::Event::Closed>()) {
                mWindow->close();
                return false;
            }
            // Derive input from events rather than polling isKeyPressed; the
            // event-based path is what HW2 used and is reliable on macOS.
            if (const auto* keyPressed = event->getIf<sf::Event::KeyPressed>()) {
                SetKeyState(keyPressed->scancode, true);
            } else if (const auto* keyReleased = event->getIf<sf::Event::KeyReleased>()) {
                SetKeyState(keyReleased->scancode, false);
            }
        }
        return mWindow->isOpen();
    }
    //-------------------------------------------------------------------
    /**
     * @brief Broadcasts one key transition to every scene's input components.
     * @param scancode SFML scan code to update.
     * @param down true for key-down, false for key-up.
     */
    //-------------------------------------------------------------------
    void SetKeyState(sf::Keyboard::Scancode scancode, bool down) {
        const int code = static_cast<int>(scancode);
        if (code < 0 || code >= static_cast<int>(sf::Keyboard::ScancodeCount)) return;
        // Broadcast to every scene so background scenes keep a correct key
        // state and do not resume with stale held keys.
        for (auto& scene : mScenes) {
            auto& entities = scene->GetEntityManager();
            for (auto& entity : entities) {
                if (!entity.IsValid()) continue;
                const EntityID id = entity.GetID();
                if (!entities.template HasComponent<InputComponent>(id)) continue;
                auto& input = entities.template GetComponent<InputComponent>(id);
                if (down)
                    input.keydown.set(static_cast<std::size_t>(code));
                else
                    input.keydown.reset(static_cast<std::size_t>(code));
            }
        }
    }
    /// @brief Hook for optional engine debug overlays; currently empty.
    void DebugDraw() {}

    std::shared_ptr<sf::RenderWindow> mWindow;
    SoundManager mSoundManager;
    std::vector<std::shared_ptr<SceneView<Components...>>> mScenes;
    std::vector<std::shared_ptr<SceneView<Components...>>> mNewScenes;
    std::size_t mPendingPops = 0;
    // Retained starter fields for the engine's pause/step debug controls.
    bool running = true;
    bool step = false;
    int debug = 0;
};

} // namespace ECSEngine
