#include <iostream>
#include <filesystem>
#include <memory>
#include <string>

#include "ECSEngine.h"
#include "GameScenes.h"

namespace RollingGame {
std::string gResourcePath = "../assets/";
std::string gExecutablePath;
}

#define COMPONENTS                                                                             \
    ECSEngine::LocationComponent, ECSEngine::MovementComponent, ECSEngine::CollisionComponent, \
        ECSEngine::SpriteComponent, ECSEngine::SpawnComponent, ECSEngine::CameraComponent,     \
        ECSEngine::CameraFollower, ECSEngine::InputComponent, ECSEngine::GravityComponent,     \
        ECSEngine::CameraShake, ECSEngine::ScoreComponent, ECSEngine::RespawnComponent, \
        ECSEngine::PhysicsComponent
using Engine = ECSEngine::ECSEngine<COMPONENTS>;

int main(int argc, char* argv[]) {
    std::error_code pathError;
    const auto executablePath = std::filesystem::weakly_canonical(argv[0], pathError);
    if (!pathError) RollingGame::gExecutablePath = executablePath.string();
    bool startInLevel = false;
    for (int i = 1; i < argc; ++i) {
        if (argv[i] == std::string("-path") && i + 1 < argc) {
            RollingGame::gResourcePath = argv[++i];
        } else if (argv[i] == std::string("-level")) {
            startInLevel = true;
        }
    }
    std::cout << "Usage: " << argv[0] << " [-path resource_path] [-level]\n";
    std::cout << "Using resource path: " << RollingGame::gResourcePath << "\n";

    Engine engine(1024, 768, "Gravity Shift");
    if (startInLevel) {
        // Skip the menu and load course_01.map directly, for map inspection.
        engine.AddScene(RollingGame::MakeLevelScene(&engine, 0));
        engine.Run();
        return 0;
    }
    auto menu = engine.MakeScene();
    auto atlas = RollingGame::RegisterCourseAtlas(menu);
    RollingGame::DrawSkyBackdrop(menu, atlas);
    RollingGame::AddInputEntity(menu);
    menu->GetSystemManager().AddSystem(std::make_unique<ECSEngine::SpriteSystem<COMPONENTS>>());
    menu->GetSystemManager().AddSystem(std::make_unique<RollingGame::MainMenuSystem>());
    engine.AddScene(std::move(menu));
    engine.Run();
    return 0;
}
