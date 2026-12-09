#pragma once

#include <memory>

#include "EntityManager.h"
#include "ShaderManager.h"
#include "SpriteManager.h"
#include "SoundManager.h"
#include "SystemManager.h"
#include "WindowManager.h"

namespace ECSEngine {

enum tSceneReturn { kSceneContinue, kSceneDone };
template <typename... Components> class EngineView;

//-----------------------------------------------------------------------
/**
 * @brief Per-scene interface for managers, viewport, and frame execution.
 *
 * Each scene owns independent entity, system, window, sprite, shader, and
 * sound managers. The engine asks the active scene to run one frame through
 * this interface; lower scenes remain alive but are not advanced.
 *
 * Implemented with the help of AI.
 */
//-----------------------------------------------------------------------
template <typename... Components>
class SceneView {
public:
    virtual ~SceneView() = default;
    virtual EntityManager<Components...>& GetEntityManager() = 0;
    virtual WindowManager& GetWindowManager() = 0;
    virtual SystemManager<Components...>& GetSystemManager() = 0;
    virtual SpriteManager& GetSpriteManager() = 0;
    virtual ShaderManager& GetShaderManager() = 0;
    virtual SoundManager& GetSoundManager() = 0;
    /// @brief Sets/gets this scene's normalized viewport within the shared window.
    /// @throws std::invalid_argument when the rectangle is invalid.
    virtual void SetSceneRect(const sf::FloatRect& sceneRect) = 0;
    /// @brief Returns this scene's normalized viewport by value.
    virtual sf::FloatRect GetSceneRect() const = 0;
    /// @brief Runs this scene's systems once.
    /// @return kSceneContinue, or kSceneDone when a system requests exit.
    virtual tSceneReturn DoOneFrame(EngineView<Components...>* engine) = 0;
};

//-----------------------------------------------------------------------
/**
 * @brief Concrete scene that owns all six per-scene managers.
 *
 * Construction shares the engine window; all other resources belong to this
 * scene. The manager getters are borrowed references valid while the scene
 * exists.
 *
 */
//-----------------------------------------------------------------------
template <typename... Components>
class ECSScene final : public SceneView<Components...> {
public:
    explicit ECSScene(std::shared_ptr<sf::RenderWindow> window)
        : mWindowManager(std::move(window)) {}

    EntityManager<Components...>& GetEntityManager() override { return mEntityManager; }
    WindowManager& GetWindowManager() override { return mWindowManager; }
    SystemManager<Components...>& GetSystemManager() override { return mSystemManager; }
    SpriteManager& GetSpriteManager() override { return mSpriteManager; }
    ShaderManager& GetShaderManager() override { return mShaderManager; }
    SoundManager& GetSoundManager() override { return mSoundManager; }
    /// @brief Forwards the normalized viewport to the scene's WindowManager.
    void SetSceneRect(const sf::FloatRect& sceneRect) override {
        mWindowManager.SetSceneRect(sceneRect);
    }
    /// @brief Returns the scene's normalized viewport by value.
    sf::FloatRect GetSceneRect() const override { return mWindowManager.GetSceneRect(); }

    //-------------------------------------------------------------------
    /**
     * @brief Runs the scene's systems and maps system exit to scene completion.
     */
    //-------------------------------------------------------------------
    tSceneReturn DoOneFrame(EngineView<Components...>* engine) override {
        return mSystemManager.Run(engine, this) ? kSceneContinue : kSceneDone;
    }

private:
    EntityManager<Components...> mEntityManager;
    SystemManager<Components...> mSystemManager;
    SpriteManager mSpriteManager;
    ShaderManager mShaderManager;
    SoundManager mSoundManager;
    WindowManager mWindowManager;
};

} // namespace ECSEngine
