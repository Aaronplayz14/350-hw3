#include <fstream>
#include <iostream>
#include <memory>
#include <string>

#include "ECSEngine.h"
#include "GameScenes.h"

namespace RollingGame {
std::string gResourcePath = "../assets/";
}

#define COMPONENTS                                                                             \
    ECSEngine::LocationComponent, ECSEngine::MovementComponent, ECSEngine::CollisionComponent, \
        ECSEngine::SpriteComponent, ECSEngine::SpawnComponent, ECSEngine::CameraComponent,     \
        ECSEngine::CameraFollower, ECSEngine::InputComponent, ECSEngine::GravityComponent,     \
        ECSEngine::CameraShake, ECSEngine::ScoreComponent, ECSEngine::RespawnComponent, \
        ECSEngine::PhysicsComponent
using Engine = ECSEngine::ECSEngine<COMPONENTS>;

void LoadMap([[maybe_unused]] Engine& engine, [[maybe_unused]] const std::string& path,
             [[maybe_unused]] const std::string& file) {}

int main(int argc, char* argv[]) {
    if (argc >= 3 && argv[1] == std::string("-path")) {
        RollingGame::gResourcePath = argv[2];
    }
    std::cout << "Usage: " << argv[0] << " [-path resource_path]\n";
    std::cout << "Using resource path: " << RollingGame::gResourcePath << "\n";

    Engine engine(1024, 768, "Gravity Shift");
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
