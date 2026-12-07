#pragma once

#include <algorithm>
#include <array>
#include <filesystem>
#include <memory>
#include <string>
#include <unordered_map>

#include <SFML/Graphics.hpp>

#include "CameraSystem.h"
#include "CollisionLateSystem.h"
#include "CollisionSystem.h"
#include "GravitySystem.h"
#include "InputComponent.h"
#include "InputSystem.h"
#include "MovementSystem.h"
#include "PixelFont.h"
#include "Scene.h"
#include "SpawnSystem.h"
#include "SpriteSystem.h"

namespace RollingGame {

#define ROLLING_GAME_COMPONENTS ECSEngine::LocationComponent, ECSEngine::MovementComponent, \
    ECSEngine::CollisionComponent, ECSEngine::SpriteComponent, ECSEngine::SpawnComponent, \
    ECSEngine::CameraComponent, ECSEngine::CameraFollower, ECSEngine::InputComponent, \
    ECSEngine::GravityComponent, ECSEngine::CameraShake, ECSEngine::ScoreComponent, \
    ECSEngine::RespawnComponent

using GameEngineView = ECSEngine::EngineView<ROLLING_GAME_COMPONENTS>;
using GameSceneView = ECSEngine::SceneView<ROLLING_GAME_COMPONENTS>;

extern std::string gResourcePath;

inline std::string AssetPath(const std::string& file) {
    const std::array<std::string, 5> candidates = {
        (std::filesystem::path(gResourcePath) / file).string(),
        (std::filesystem::path("assets") / file).string(),
        (std::filesystem::path("../assets") / file).string(),
        (std::filesystem::path("350-hw3/assets") / file).string(),
        (std::filesystem::path("build/assets") / file).string()
    };
    for (const std::string& candidate : candidates)
        if (std::filesystem::exists(candidate)) return candidate;
    return candidates.front();
}

inline float UiScale(const sf::RenderWindow& window) {
    const auto size = window.getSize();
    return std::min(static_cast<float>(size.x) / 1024.0f,
                    static_cast<float>(size.y) / 768.0f);
}

/// Adds the input component the engine updates every frame. HW2 used the same
/// component for keyboard state, so menu scenes follow that path as well.
inline void AddInputEntity(const std::shared_ptr<GameSceneView>& scene) {
    auto& entities = scene->GetEntityManager();
    const auto id = entities.CreateEntity("Input");
    entities.AddComponent(id, ECSEngine::InputComponent(id));
}

inline ECSEngine::InputComponent* FindInput(GameSceneView* scene) {
    auto& entities = scene->GetEntityManager();
    for (auto it = entities.begin(); it != entities.end(); ++it) {
        if (!it->IsValid()) continue;
        const auto id = it->GetID();
        if (entities.HasComponent<ECSEngine::InputComponent>(id))
            return &entities.GetComponent<ECSEngine::InputComponent>(id);
    }
    return nullptr;
}

inline void FillRect(sf::RenderWindow& window, sf::FloatRect rectangle, sf::Color color,
                     sf::Color outline = sf::Color::Transparent, float outlineWidth = 0.0f) {
    sf::RectangleShape shape(rectangle.size);
    shape.setPosition(rectangle.position);
    shape.setFillColor(color);
    if (outlineWidth > 0.0f) {
        shape.setOutlineColor(outline);
        shape.setOutlineThickness(outlineWidth);
    }
    window.draw(shape);
}

inline void DrawSkyBackdrop(const std::shared_ptr<GameSceneView>& scene) {
    using namespace ECSEngine;
    auto& entities = scene->GetEntityManager();
    auto& sprites = scene->GetSpriteManager();
    scene->GetWindowManager().SetWorldCenter({0.0f, 128.0f});
    const std::string sheet = AssetPath("spritesheet-backgrounds-default.png");
    const std::unordered_map<char, Rect> sourceRects = {
        {'b', Rect(0, 0, 256, 256)}, {'w', Rect(256, 0, 256, 256)},
        {'c', Rect(512, 0, 256, 256)}, {'t', Rect(256, 256, 256, 256)},
        {'m', Rect(768, 256, 256, 256)}, {'h', Rect(256, 768, 256, 256)}
    };
    std::unordered_map<char, SpriteID> ids;
    for (const auto& [symbol, source] : sourceRects)
        ids.emplace(symbol, sprites.RegisterTexture(sheet, source));

    // Reuses the five-row sky arrangement from HW2's sky.map. These tiles are
    // decorative only; the lower rows are the foreground parallax layer.
    const std::array<std::string, 5> rows = {
        "wwwwwwwwwwwwwwwwwwwwww",
        "wwwwwwwwwwwwwwwwwwwwww",
        "cmctmhctmhmtctmhhtmchc",
        "bbbbbbbbbbbbbbbbbbbbbb",
        "bbbbbbbbbbbbbbbbbbbbbb"
    };
    for (std::size_t row = 0; row < rows.size(); ++row) {
        const int layer = row < 2 ? 0 : (row == 2 ? 1 : 2);
        const float parallax = layer == 0 ? 0.0f : (layer == 1 ? 0.25f : 1.0f);
        for (std::size_t column = 0; column < rows[row].size(); ++column) {
            const EntityID id = entities.CreateEntity("ParallaxBackground");
            entities.AddComponent(id, LocationComponent{
                Point2D(-1024.0f + static_cast<float>(column) * 256.0f,
                        -256.0f + static_cast<float>(row) * 256.0f)});
            SpriteComponent sprite;
            sprite.textureID = ids.at(rows[row][column]);
            sprite.bounds = Rect(0.0f, 0.0f, 256.0f, 256.0f);
            sprite.layer = layer;
            sprite.parallaxFactor = parallax;
            entities.AddComponent(id, std::move(sprite));
        }
    }
}

inline void DrawCourseSelect(sf::RenderWindow& window, int selected) {
    const float scale = UiScale(window);
    const float centerX = static_cast<float>(window.getSize().x) * 0.5f;
    const float centerY = static_cast<float>(window.getSize().y) * 0.5f;
    FillRect(window, {{centerX - 435.0f * scale, centerY - 307.0f * scale},
                      {870.0f * scale, 614.0f * scale}},
             {5, 15, 30, 232}, {49, 91, 119}, 2.0f * scale);

    DrawPixelText(window, "GRAVITY SHIFT", centerX, centerY - 273.0f * scale,
                  11.0f * scale, {130, 241, 229});
    DrawPixelText(window, "COURSE SELECT", centerX, centerY - 205.0f * scale,
                  5.0f * scale, {232, 246, 255});

    constexpr float cardWidth = 132.0f;
    constexpr float cardHeight = 104.0f;
    for (int course = 0; course < 10; ++course) {
        const int row = course / 5;
        const int column = course % 5;
        const float x = centerX - 350.0f * scale + column * 140.0f * scale;
        const float y = centerY - 142.0f * scale + row * 125.0f * scale;
        const bool isSelected = course == selected;
        const bool isReady = course == 0;
        FillRect(window, {{x, y}, {cardWidth * scale, cardHeight * scale}},
                 isSelected ? sf::Color(15, 50, 66, 255) : sf::Color(9, 27, 45, 245),
                 isSelected ? sf::Color(130, 241, 229) : sf::Color(37, 68, 88),
                 (isSelected ? 3.0f : 1.0f) * scale);
        DrawPixelText(window, "0" + std::to_string(course + 1), x + cardWidth * scale * 0.5f,
                      y + 17.0f * scale, 7.0f * scale,
                      isReady ? sf::Color(255, 205, 113) : sf::Color(144, 166, 183));
        DrawPixelText(window, isReady ? "READY" : "SOON", x + cardWidth * scale * 0.5f,
                      y + 72.0f * scale, 3.0f * scale,
                      isReady ? sf::Color(130, 241, 229) : sf::Color(117, 139, 154));
    }

    const std::string status = selected == 0 ? "THE FIRST ROLL" : "COURSE 01 IS AVAILABLE";
    DrawPixelText(window, status, centerX, centerY + 143.0f * scale,
                  4.0f * scale, {255, 205, 113});
    DrawPixelText(window, "ARROWS SELECT   ENTER START", centerX,
                  centerY + 200.0f * scale, 3.0f * scale, {208, 226, 238});
    DrawPixelText(window, "CLOSE WINDOW TO EXIT", centerX,
                  centerY + 240.0f * scale, 2.5f * scale, {116, 144, 161});
}

inline void RegisterCourseShaders(const std::shared_ptr<GameSceneView>& scene) {
    auto& shaders = scene->GetShaderManager();
    shaders.RegisterShader(AssetPath("shaders/ball_fill.frag"), "ball-fill");
    shaders.RegisterShader(AssetPath("shaders/goal_glow.frag"), "goal-glow");
    shaders.RegisterShader(AssetPath("shaders/pulse.frag"), "pulse");
}

inline void DrawLevelMock(sf::RenderWindow& window, ECSEngine::ShaderManager& shaders,
                          float ballRotation, float glowTime) {
    const float scale = UiScale(window);
    const float width = static_cast<float>(window.getSize().x);
    const float height = static_cast<float>(window.getSize().y);
    const float centerX = width * 0.5f;
    const float centerY = height * 0.5f;

    DrawPixelText(window, "COURSE 01 - THE FIRST ROLL", centerX,
                  34.0f * scale, 4.0f * scale, {247, 246, 232});
    DrawPixelText(window, "ESC  PAUSE", width - 120.0f * scale,
                  36.0f * scale, 3.0f * scale, {130, 241, 229});

    // A diagram-like course marker gives the pause scene a backdrop without
    // committing the project to a playable level layout yet.
    const float platformY = centerY + 153.0f * scale;
    FillRect(window, {{centerX - 360.0f * scale, platformY},
                      {720.0f * scale, 22.0f * scale}}, {211, 164, 94},
             {255, 213, 145}, 2.0f * scale);
    FillRect(window, {{centerX - 260.0f * scale, platformY + 22.0f * scale},
                      {520.0f * scale, 90.0f * scale}}, {48, 62, 78});

    sf::CircleShape ball(59.0f * scale);
    const float ballLeft = centerX - 246.0f * scale;
    const float ballTop = platformY - 118.0f * scale;
    const float ballRadius = 59.0f * scale;
    ball.setPosition({ballLeft, ballTop});
    ball.setFillColor(sf::Color::White);
    if (auto* shader = shaders.GetShader("ball-fill")) {
        shader->setUniform("effectCenter", sf::Glsl::Vec2(
            ballLeft + ballRadius, height - ballTop - ballRadius));
        shader->setUniform("ballRadius", ballRadius);
        shader->setUniform("splitAngle", ballRotation);
        sf::RenderStates states;
        states.shader = shader;
        window.draw(ball, states);
    } else {
        window.draw(ball);
    }
    sf::CircleShape outline(ballRadius);
    outline.setPosition({ballLeft, ballTop});
    outline.setFillColor(sf::Color::Transparent);
    outline.setOutlineColor({235, 246, 246});
    outline.setOutlineThickness(5.0f * scale);
    window.draw(outline);

    const float goalX = centerX + 313.0f * scale;
    const float goalY = platformY - 42.0f * scale;
    const float glowRadius = 38.0f * scale;
    sf::CircleShape glow(glowRadius);
    glow.setPosition({goalX - glowRadius, goalY - glowRadius});
    glow.setFillColor(sf::Color::White);
    if (auto* shader = shaders.GetShader("goal-glow")) {
        shader->setUniform("effectCenter", sf::Glsl::Vec2(goalX, height - goalY));
        shader->setUniform("glowRadius", glowRadius);
        shader->setUniform("time", glowTime);
        sf::RenderStates states;
        states.shader = shader;
        window.draw(glow, states);
    } else {
        window.draw(glow);
    }
    FillRect(window, {{goalX - 2.0f * scale, goalY}, {4.0f * scale, 45.0f * scale}},
             {255, 236, 194});
    sf::ConvexShape flag(3);
    flag.setPoint(0, {0.0f, 0.0f});
    flag.setPoint(1, {34.0f * scale, 10.0f * scale});
    flag.setPoint(2, {0.0f, 22.0f * scale});
    flag.setPosition({goalX + 1.0f * scale, goalY + 4.0f * scale});
    flag.setFillColor({255, 178, 82});
    window.draw(flag);
    DrawPixelText(window, "GOAL", goalX, goalY - 57.0f * scale,
                  2.5f * scale, {255, 230, 173});

    // Gravity-direction indicator from the design brief.
    FillRect(window, {{72.0f * scale, 114.0f * scale},
                      {5.0f * scale, 43.0f * scale}}, {130, 241, 229});
    sf::ConvexShape arrow(3);
    arrow.setPoint(0, {0.0f, 0.0f});
    arrow.setPoint(1, {18.0f * scale, 0.0f});
    arrow.setPoint(2, {9.0f * scale, 17.0f * scale});
    arrow.setPosition({66.0f * scale, 151.0f * scale});
    arrow.setFillColor({130, 241, 229});
    window.draw(arrow);
    DrawPixelText(window, "GRAVITY: DOWN", 157.0f * scale,
                  179.0f * scale, 2.5f * scale, {202, 232, 234});

    FillRect(window, {{centerX - 290.0f * scale, centerY - 27.0f * scale},
                      {580.0f * scale, 77.0f * scale}}, {5, 15, 30, 220},
             {88, 145, 165}, 2.0f * scale);
    DrawPixelText(window, "LEVEL PLACEHOLDER", centerX,
                  centerY - 12.0f * scale, 6.0f * scale, {255, 205, 113});
    DrawPixelText(window, "COURSE GEOMETRY IS BEING BUILT", centerX,
                  centerY + 26.0f * scale, 2.5f * scale, {222, 236, 241});

    DrawPixelText(window, "PLANNED: ARROWS TILT GRAVITY", centerX,
                  height - 104.0f * scale, 3.0f * scale, {232, 246, 255});
    DrawPixelText(window, "PLANNED: SPACE + ARROWS HARD TILT", centerX,
                  height - 70.0f * scale, 2.5f * scale, {186, 211, 224});
}

inline void DrawPauseMenu(sf::RenderWindow& window, int selected) {
    const float scale = UiScale(window);
    const float centerX = static_cast<float>(window.getSize().x) * 0.5f;
    const float centerY = static_cast<float>(window.getSize().y) * 0.5f;
    FillRect(window, {{0.0f, 0.0f}, {static_cast<float>(window.getSize().x),
                                     static_cast<float>(window.getSize().y)}},
             {3, 10, 22, 178});
    FillRect(window, {{centerX - 220.0f * scale, centerY - 210.0f * scale},
                      {440.0f * scale, 420.0f * scale}},
             {6, 19, 36, 249}, {77, 129, 151}, 2.0f * scale);
    DrawPixelText(window, "PAUSED", centerX, centerY - 153.0f * scale,
                  9.0f * scale, {130, 241, 229});
    DrawPixelText(window, "COURSE 01", centerX, centerY - 84.0f * scale,
                  3.0f * scale, {174, 202, 216});

    const std::array<std::string, 3> labels = {
        "CONTINUE", "RESTART LEVEL", "LEVEL SELECT"
    };
    for (int option = 0; option < static_cast<int>(labels.size()); ++option) {
        const float y = centerY - 30.0f * scale + option * 61.0f * scale;
        const bool active = option == selected;
        FillRect(window, {{centerX - 170.0f * scale, y},
                          {340.0f * scale, 45.0f * scale}},
                 active ? sf::Color(15, 50, 66, 255) : sf::Color(9, 27, 45, 255),
                 active ? sf::Color(130, 241, 229) : sf::Color(37, 68, 88),
                 active ? 2.0f * scale : 1.0f * scale);
        DrawPixelText(window, labels[option], centerX, y + 13.0f * scale,
                      3.0f * scale, active ? sf::Color(247, 246, 232)
                                           : sf::Color(170, 193, 207));
    }
    DrawPixelText(window, "UP DOWN SELECT   ENTER CONFIRM", centerX,
                  centerY + 174.0f * scale, 2.0f * scale, {137, 166, 183});
}

inline std::shared_ptr<GameSceneView> MakeLevelScene(GameEngineView* engine);
inline std::shared_ptr<GameSceneView> MakePauseScene(GameEngineView* engine, float ballRotation);

class MainMenuSystem final : public ECSEngine::System<ROLLING_GAME_COMPONENTS> {
public:
    const std::string& GetName() const override {
        static const std::string name("CourseSelectSystem");
        return name;
    }
    ECSEngine::tSystemReturn Run(GameEngineView* engine, GameSceneView* scene) override {
        auto window = scene->GetWindowManager().GetWindow();
        if (!window) return ECSEngine::kContinue;
        if (auto* input = FindInput(scene)) {
            const bool up = input->keydown[ECSEngine::Key::Up];
            const bool down = input->keydown[ECSEngine::Key::Down];
            const bool left = input->keydown[ECSEngine::Key::Left];
            const bool right = input->keydown[ECSEngine::Key::Right];
            const bool enter = input->keydown[ECSEngine::Key::Enter] ||
                               input->keydown[ECSEngine::Key::NumpadEnter] ||
                               input->keydown[ECSEngine::Key::Space];
            const bool enterBefore = input->lastKeydown[ECSEngine::Key::Enter] ||
                                     input->lastKeydown[ECSEngine::Key::NumpadEnter] ||
                                     input->lastKeydown[ECSEngine::Key::Space];
            if (up && !input->lastKeydown[ECSEngine::Key::Up]) mSelected = (mSelected + 5) % 10;
            if (down && !input->lastKeydown[ECSEngine::Key::Down]) mSelected = (mSelected + 5) % 10;
            if (left && !input->lastKeydown[ECSEngine::Key::Left]) mSelected = (mSelected + 9) % 10;
            if (right && !input->lastKeydown[ECSEngine::Key::Right]) mSelected = (mSelected + 1) % 10;
            if (enter && !enterBefore && mSelected == 0) engine->AddScene(MakeLevelScene(engine));
        }
        DrawCourseSelect(*window, mSelected);
        return ECSEngine::kContinue;
    }

private:
    int mSelected = 0;
};

class LevelPlaceholderSystem final : public ECSEngine::System<ROLLING_GAME_COMPONENTS> {
public:
    const std::string& GetName() const override {
        static const std::string name("LevelPlaceholderSystem");
        return name;
    }
    ECSEngine::tSystemReturn Run(GameEngineView* engine, GameSceneView* scene) override {
        const float time = mClock.getElapsedTime().asSeconds();
        mBallRotation = time * 0.65f;
        if (auto* input = FindInput(scene)) {
            const bool escape = input->keydown[ECSEngine::Key::Escape] &&
                                !input->lastKeydown[ECSEngine::Key::Escape];
            if (escape) engine->AddScene(MakePauseScene(engine, mBallRotation));
        }
        auto window = scene->GetWindowManager().GetWindow();
        if (window) DrawLevelMock(*window, scene->GetShaderManager(), mBallRotation, time);
        return ECSEngine::kContinue;
    }

private:
    sf::Clock mClock;
    float mBallRotation = 0.0f;
};

class PauseMenuSystem final : public ECSEngine::System<ROLLING_GAME_COMPONENTS> {
public:
    explicit PauseMenuSystem(float ballRotation) : mBallRotation(ballRotation) {}

    const std::string& GetName() const override {
        static const std::string name("PauseMenuSystem");
        return name;
    }
    ECSEngine::tSystemReturn Run(GameEngineView* engine, GameSceneView* scene) override {
        if (auto* input = FindInput(scene)) {
            const bool up = input->keydown[ECSEngine::Key::Up];
            const bool down = input->keydown[ECSEngine::Key::Down];
            const bool enter = input->keydown[ECSEngine::Key::Enter] ||
                               input->keydown[ECSEngine::Key::NumpadEnter] ||
                               input->keydown[ECSEngine::Key::Space];
            const bool enterBefore = input->lastKeydown[ECSEngine::Key::Enter] ||
                                     input->lastKeydown[ECSEngine::Key::NumpadEnter] ||
                                     input->lastKeydown[ECSEngine::Key::Space];
            const bool escape = input->keydown[ECSEngine::Key::Escape];
            if (up && !input->lastKeydown[ECSEngine::Key::Up]) mSelected = (mSelected + 2) % 3;
            if (down && !input->lastKeydown[ECSEngine::Key::Down]) mSelected = (mSelected + 1) % 3;

            if (escape && !input->lastKeydown[ECSEngine::Key::Escape]) {
                engine->PopScene();
            } else if (enter && !enterBefore) {
                if (mSelected == 0) {
                    engine->PopScene();
                } else if (mSelected == 1) {
                    engine->PopScene();
                    engine->PopScene();
                    engine->AddScene(MakeLevelScene(engine));
                } else {
                    engine->PopScene();
                    engine->PopScene();
                }
            }
        }
        auto window = scene->GetWindowManager().GetWindow();
        if (window) {
            DrawLevelMock(*window, scene->GetShaderManager(), mBallRotation,
                          mClock.getElapsedTime().asSeconds());
            DrawPauseMenu(*window, mSelected);
        }
        return ECSEngine::kContinue;
    }

private:
    sf::Clock mClock;
    float mBallRotation;
    int mSelected = 0;
};

inline void AddBallAvatarPreview(const std::shared_ptr<GameSceneView>& scene) {
    auto& sprites = scene->GetSpriteManager();
    const auto idle = sprites.RegisterTexture(
        AssetPath("spritesheet-characters-default.png"), ECSEngine::Rect(0, 0, 128, 128));
    const auto walk = sprites.RegisterTexture(
        AssetPath("spritesheet-characters-default.png"), ECSEngine::Rect(128, 0, 128, 128));
    const auto windowSize = scene->GetWindowManager().GetWindow()->getSize();
    const auto worldCenter = scene->GetWindowManager().GetWorldCenter();
    const float playerScreenX = static_cast<float>(windowSize.x) * 0.5f - 228.0f;
    const float playerScreenY = static_cast<float>(windowSize.y) * 0.5f + 53.0f;
    const auto player = scene->GetEntityManager().CreateEntity("BallAvatarPreview");
    scene->GetEntityManager().AddComponent(player, ECSEngine::LocationComponent{
        {playerScreenX - static_cast<float>(windowSize.x) * 0.5f + worldCenter.x,
         playerScreenY - static_cast<float>(windowSize.y) * 0.5f + worldCenter.y}});
    ECSEngine::SpriteComponent avatar;
    avatar.textureID = idle;
    avatar.bounds = ECSEngine::Rect(0.0f, 0.0f, 82.0f, 82.0f);
    avatar.layer = 3;
    avatar.shaderName = "pulse";
    avatar.animationFrames = {idle, walk};
    avatar.framesPerAnimationFrame = 12;
    scene->GetEntityManager().AddComponent(player, std::move(avatar));
}

inline std::shared_ptr<GameSceneView> MakeLevelScene(GameEngineView* engine) {
    auto scene = engine->MakeScene();
    DrawSkyBackdrop(scene);
    RegisterCourseShaders(scene);
    AddInputEntity(scene);
    auto& systems = scene->GetSystemManager();
    systems.AddSystem(std::make_unique<ECSEngine::CollisionLateSystem<ROLLING_GAME_COMPONENTS>>());
    systems.AddSystem(std::make_unique<ECSEngine::GravitySystem<ROLLING_GAME_COMPONENTS>>());
    systems.AddSystem(std::make_unique<ECSEngine::MovementSystem<ROLLING_GAME_COMPONENTS>>());
    systems.AddSystem(std::make_unique<ECSEngine::CollisionSystem<ROLLING_GAME_COMPONENTS>>());
    systems.AddSystem(std::make_unique<ECSEngine::CameraSystem<ROLLING_GAME_COMPONENTS>>());
    systems.AddSystem(std::make_unique<ECSEngine::SpriteSystem<ROLLING_GAME_COMPONENTS>>());
    systems.AddSystem(std::make_unique<LevelPlaceholderSystem>());
    AddBallAvatarPreview(scene);
    return scene;
}

inline std::shared_ptr<GameSceneView> MakePauseScene(GameEngineView* engine, float ballRotation) {
    auto scene = engine->MakeScene();
    DrawSkyBackdrop(scene);
    RegisterCourseShaders(scene);
    AddInputEntity(scene);
    scene->GetSystemManager().AddSystem(std::make_unique<ECSEngine::SpriteSystem<ROLLING_GAME_COMPONENTS>>());
    scene->GetSystemManager().AddSystem(std::make_unique<PauseMenuSystem>(ballRotation));
    AddBallAvatarPreview(scene);
    return scene;
}

} // namespace RollingGame
