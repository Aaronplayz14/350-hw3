#pragma once

#include <memory>
#include <stdexcept>
#include <string>
#include <vector>

#include <SFML/Graphics.hpp>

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

/** The engine owns the window and scene stack. AddScene is applied after the
 * current frame so systems may request a transition safely while running. */
template <typename... Components>
class ECSEngine final : public EngineView<Components...> {
public:
    ECSEngine(unsigned int width, unsigned int height, const std::string& name)
        : mWindow(std::make_shared<sf::RenderWindow>(sf::VideoMode({width, height}), name)) {}
    ~ECSEngine() override = default;

    void Run() {
        while (mWindow->isOpen()) {
            if (!ProcessEvents()) break;
            ApplySceneChanges();
            if (mScenes.empty()) break;
            mWindow->clear(sf::Color::Black);
            if (mScenes.back()->DoOneFrame(this) == kSceneDone) ++mPendingPops;
            ApplySceneChanges();
            DebugDraw();
            mWindow->display();
        }
    }

    std::shared_ptr<SceneView<Components...>> GetScene() override {
        return mScenes.empty() ? nullptr : mScenes.back();
    }
    std::shared_ptr<SceneView<Components...>> MakeScene() override {
        return std::make_shared<ECSScene<Components...>>(mWindow);
    }
    // Legacy engine-level manager access forwards to the top scene, or the
    // most recently queued scene before Run() starts.
    SystemManager<Components...>& GetSystemManager() { return RequireScene()->GetSystemManager(); }
    EntityManager<Components...>& GetEntityManager() override { return RequireScene()->GetEntityManager(); }
    SpriteManager& GetSpriteManager() override { return RequireScene()->GetSpriteManager(); }
    WindowManager& GetWindowManager() override { return RequireScene()->GetWindowManager(); }
    void AddScene(std::shared_ptr<SceneView<Components...>> scene) override {
        if (scene) mNewScenes.push_back(std::move(scene));
    }
    void PopScene() override { ++mPendingPops; }
    SoundManager& GetSoundManager() override {
        return mScenes.empty() ? mSoundManager : mScenes.back()->GetSoundManager();
    }

private:
    std::shared_ptr<SceneView<Components...>> RequireScene() const {
        if (!mScenes.empty()) return mScenes.back();
        if (!mNewScenes.empty()) return mNewScenes.back();
        throw std::logic_error("Create and add a scene before requesting its managers");
    }
    void ApplySceneChanges() {
        while (mPendingPops > 0 && !mScenes.empty()) {
            mScenes.pop_back();
            --mPendingPops;
        }
        mPendingPops = 0;
        for (auto& scene : mNewScenes) mScenes.push_back(std::move(scene));
        mNewScenes.clear();
    }
    bool ProcessEvents() {
        while (const std::optional event = mWindow->pollEvent()) {
            if (event->is<sf::Event::Closed>()) mWindow->close();
        }
        if (mScenes.empty()) return mWindow->isOpen();
        auto& entities = mScenes.back()->GetEntityManager();
        for (auto& entity : entities) {
            if (!entity.IsValid()) continue;
            const EntityID id = entity.GetID();
            if (!entities.template HasComponent<InputComponent>(id)) continue;
            auto& input = entities.template GetComponent<InputComponent>(id);
            input.lastKeydown = input.keydown;
            for (std::size_t key = 0; key < sf::Keyboard::ScancodeCount; ++key) {
                input.keydown[key] = sf::Keyboard::isKeyPressed(static_cast<sf::Keyboard::Scancode>(key));
            }
        }
        return mWindow->isOpen();
    }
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
