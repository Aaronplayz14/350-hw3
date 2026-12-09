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
    virtual void SetSceneRect(const sf::FloatRect& sceneRect) = 0;
    virtual sf::FloatRect GetSceneRect() const = 0;
    virtual tSceneReturn DoOneFrame(EngineView<Components...>* engine) = 0;
};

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
    void SetSceneRect(const sf::FloatRect& sceneRect) override {
        mWindowManager.SetSceneRect(sceneRect);
    }
    sf::FloatRect GetSceneRect() const override { return mWindowManager.GetSceneRect(); }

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
