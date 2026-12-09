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
    /// @brief Runs one update/draw pass using borrowed engine and scene views.
    /// Do not retain either pointer after this call; kExit ends the scene frame.
    virtual tSystemReturn Run(EngineView<Components...>* engine,
                             SceneView<Components...>* scene) = 0;
    /// @brief Returns the system's display name, used when it requests exit.
    virtual const std::string& GetName() const = 0;
};

//-----------------------------------------------------------------------
/**
 * @brief Owning list of systems for one scene.
 *
 * Systems run once per scene frame in insertion order. A system returning
 * kExit stops the remaining systems and makes the scene report completion.
 *
 * Implemented with the help of AI.
 */
//-----------------------------------------------------------------------
template <typename... Components>
class SystemManager {
public:
    //-------------------------------------------------------------------
    /**
     * @brief Runs every system in insertion order.
     * @return false when a system returns kExit; true otherwise.
     */
    //-------------------------------------------------------------------
    bool Run(EngineView<Components...>* engine, SceneView<Components...>* scene) {
        for (auto& system : mSystems) {
            if (system && system->Run(engine, scene) == kExit) {
                std::cout << system->GetName() << " requested exit from system manager\n";
                return false;
            }
        }
        return true;
    }
    /// @brief Takes ownership of a system and appends it to this scene's run order.
    /// Null pointers are ignored. Do not add systems while Run() is traversing the list.
    void AddSystem(std::unique_ptr<System<Components...>>&& system) {
        if (system) mSystems.push_back(std::move(system));
    }
    /// @brief Destroys all systems owned by this scene.
    void ClearSystems() { mSystems.clear(); }
    /// @brief Returns the number of systems currently owned by this manager.
    [[nodiscard]] std::size_t GetSystemCount() const { return mSystems.size(); }
    /// @brief Returns true when the manager contains no systems.
    [[nodiscard]] bool Empty() const { return mSystems.empty(); }

private:
    std::vector<std::unique_ptr<System<Components...>>> mSystems;
};

} // namespace ECSEngine
