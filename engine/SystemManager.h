#pragma once

#include <iostream>
#include <memory>
#include <string>
#include <vector>

namespace ECSEngine {

enum tSystemReturn { kContinue, kExit };
template <typename... Components> class EngineView;
template <typename... Components> class SceneView;

template <typename... Components>
class System {
public:
    virtual ~System() = default;
    virtual tSystemReturn Run(EngineView<Components...>* engine,
                             SceneView<Components...>* scene) = 0;
    virtual const std::string& GetName() const = 0;
};

template <typename... Components>
class SystemManager {
public:
    bool Run(EngineView<Components...>* engine, SceneView<Components...>* scene) {
        for (auto& system : mSystems) {
            if (system && system->Run(engine, scene) == kExit) {
                std::cout << system->GetName() << " requested exit from system manager\n";
                return false;
            }
        }
        return true;
    }
    void AddSystem(std::unique_ptr<System<Components...>>&& system) {
        if (system) mSystems.push_back(std::move(system));
    }
    void ClearSystems() { mSystems.clear(); }
    [[nodiscard]] std::size_t GetSystemCount() const { return mSystems.size(); }
    [[nodiscard]] bool Empty() const { return mSystems.empty(); }

private:
    std::vector<std::unique_ptr<System<Components...>>> mSystems;
};

} // namespace ECSEngine
