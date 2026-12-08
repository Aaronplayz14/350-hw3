#pragma once

#include <algorithm>
#include <array>
#include <cmath>
#include <filesystem>
#include <memory>
#include <string>
#include <unordered_map>

#include <SFML/Graphics.hpp>

#include "CameraSystem.h"
#include "CollisionLateSystem.h"
#include "CollisionSystem.h"
#include "GravitySystem.h"
#include "GravityControlSystem.h"
#include "InputComponent.h"
#include "InputSystem.h"
#include "MovementSystem.h"
#include "OutOfBoundsSystem.h"
#include "PhysicsComponent.h"
#include "PixelFont.h"
#include "Scene.h"
#include "SpawnSystem.h"
#include "SpriteAtlas.h"
#include "SpriteSystem.h"

namespace RollingGame {

#define ROLLING_GAME_COMPONENTS ECSEngine::LocationComponent, ECSEngine::MovementComponent, \
    ECSEngine::CollisionComponent, ECSEngine::SpriteComponent, ECSEngine::SpawnComponent, \
    ECSEngine::CameraComponent, ECSEngine::CameraFollower, ECSEngine::InputComponent, \
    ECSEngine::GravityComponent, ECSEngine::CameraShake, ECSEngine::ScoreComponent, \
    ECSEngine::RespawnComponent, ECSEngine::PhysicsComponent

using GameEngineView = ECSEngine::EngineView<ROLLING_GAME_COMPONENTS>;
using GameSceneView = ECSEngine::SceneView<ROLLING_GAME_COMPONENTS>;

// Placeholder level bound: once the ball's top-left falls past this world y it
// is below the stage and returns to its spawn. Real levels should supply their
// own bound when the map loader is added.
constexpr float kPreviewOutOfBoundsY = 520.0f;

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

inline void AddGravityInputEntity(const std::shared_ptr<GameSceneView>& scene) {
    auto& entities = scene->GetEntityManager();
    const auto id = entities.CreateEntity("player");
    const ECSEngine::Point2D start(-320.0f, 138.0f);
    entities.AddComponent(id, ECSEngine::InputComponent(id));
    entities.AddComponent(id, ECSEngine::LocationComponent{start});
    entities.AddComponent(id, ECSEngine::MovementComponent{ECSEngine::Point2D()});
    entities.AddComponent(id, ECSEngine::GravityComponent(
        ECSEngine::Point2D(0.0f, ECSEngine::kDefaultGravityMagnitude)));
    ECSEngine::CollisionComponent ballCollision{};
    ballCollision.collisionBox = ECSEngine::Rect(0.0f, 0.0f, 118.0f, 118.0f);
    ballCollision.previousCollisionBox = ballCollision.collisionBox + start;
    ballCollision.shape = ECSEngine::CollisionShape::Circle;
    ballCollision.circleRadius = 59.0f;
    entities.AddComponent(id, ballCollision);
    entities.AddComponent(id, ECSEngine::PhysicsComponent{});
    entities.AddComponent(id, ECSEngine::RespawnComponent{start});

    const auto platform = entities.CreateEntity("PreviewPlatform");
    entities.AddComponent(platform, ECSEngine::LocationComponent{ECSEngine::Point2D()});
    ECSEngine::CollisionComponent platformCollision{};
    platformCollision.staticEntity = 1;
    platformCollision.collisionBox = ECSEngine::Rect(-384.0f, 256.0f, 768.0f, 64.0f);
    platformCollision.previousCollisionBox = platformCollision.collisionBox;
    entities.AddComponent(platform, platformCollision);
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

inline float CurrentGravityAngle(GameSceneView* scene) {
    auto& entities = scene->GetEntityManager();
    for (auto it = entities.begin(); it != entities.end(); ++it) {
        if (!it->IsValid()) continue;
        const auto id = it->GetID();
        if (!entities.HasComponent<ECSEngine::GravityComponent>(id)) continue;
        const auto& acceleration = entities.GetComponent<ECSEngine::GravityComponent>(id).acceleration;
        return std::atan2(acceleration.x, acceleration.y);
    }
    return 0.0f;
}

inline ECSEngine::Point2D CurrentBallLocation(GameSceneView* scene) {
    auto& entities = scene->GetEntityManager();
    for (auto it = entities.begin(); it != entities.end(); ++it) {
        if (!it->IsValid() || it->GetName() != "player") continue;
        const auto id = it->GetID();
        if (entities.HasComponent<ECSEngine::LocationComponent>(id))
            return entities.GetComponent<ECSEngine::LocationComponent>(id).loc;
    }
    return {-320.0f, 138.0f};
}

inline float CurrentBallRotation(GameSceneView* scene) {
    auto& entities = scene->GetEntityManager();
    for (auto it = entities.begin(); it != entities.end(); ++it) {
        if (!it->IsValid() || it->GetName() != "player") continue;
        const auto id = it->GetID();
        if (entities.HasComponent<ECSEngine::PhysicsComponent>(id))
            return entities.GetComponent<ECSEngine::PhysicsComponent>(id).rotation;
    }
    return 0.0f;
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

inline ECSEngine::SpriteAtlas RegisterCourseAtlas(const std::shared_ptr<GameSceneView>& scene) {
    return ECSEngine::SpriteAtlas(scene->GetSpriteManager(), AssetPath("atlas.png"),
                                  AssetPath("atlas.json"), AssetPath("sprite_catalog.json"));
}

inline void DrawSkyBackdrop(const std::shared_ptr<GameSceneView>& scene,
                            const ECSEngine::SpriteAtlas& atlas) {
    using namespace ECSEngine;
    auto& entities = scene->GetEntityManager();
    scene->GetWindowManager().SetWorldCenter({0.0f, 128.0f});
    constexpr float tileWidth = 1024.0f / 3.0f;
    constexpr float tileHeight = 256.0f;
    constexpr std::size_t columns = 3;
    constexpr std::size_t rows = 3;
    for (std::size_t row = 0; row < rows; ++row) {
        const int layer = row == 0 ? 0 : (row + 1 == rows ? 2 : 1);
        const float parallax = layer == 0 ? 0.0f : (layer == 1 ? 0.25f : 1.0f);
        for (std::size_t column = 0; column < columns; ++column) {
            SpriteID textureID;
            if (row == 0) {
                textureID = atlas.Get("background.sky_clouds");
            } else if (row + 1 == rows) {
                textureID = atlas.Get("background.green_fill");
            } else {
                textureID = (column + row + 1) % 2 == 0
                    ? atlas.Get("background.grass_hills")
                    : atlas.Get("background.grass_hills_trees");
            }
            const EntityID id = entities.CreateEntity("ParallaxBackground");
            entities.AddComponent(id, LocationComponent{
                Point2D(-512.0f + static_cast<float>(column) * tileWidth,
                        -256.0f + static_cast<float>(row) * tileHeight)});
            SpriteComponent sprite;
            sprite.textureID = textureID;
            sprite.bounds = Rect(0.0f, 0.0f, tileWidth, tileHeight);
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

inline void RegisterSoundIfAvailable(ECSEngine::SoundManager& sounds,
                                     const std::string& asset, const std::string& name) {
    const std::string path = AssetPath(asset);
    std::error_code error;
    if (!std::filesystem::exists(path, error) || error ||
        std::filesystem::file_size(path, error) == 0 || error) {
        return;
    }
    sounds.RegisterSound(path, name);
}

inline void RegisterGameplaySounds(const std::shared_ptr<GameSceneView>& scene) {
    auto& sounds = scene->GetSoundManager();
    RegisterSoundIfAvailable(sounds, "midspeed.mp3", "midspeed");
    RegisterSoundIfAvailable(sounds, "fastspeed.mp3", "fastspeed");
    RegisterSoundIfAvailable(sounds, "levelfinish.mp3", "levelfinish");
}

inline void DrawLevelMock(sf::RenderWindow& window, ECSEngine::ShaderManager& shaders,
                          ECSEngine::SpriteManager& sprites, ECSEngine::SpriteID goalFlagSprite,
                          ECSEngine::SpriteID platformGroundSprite,
                          ECSEngine::Point2D ballPosition, float ballRotation,
                          float glowTime, float gravityAngle) {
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
    const float platformY = centerY + 128.0f * scale;
    const auto& groundRect = sprites.GetTextureRect(platformGroundSprite);
    for (int column = 0; column < 12; ++column) {
        sf::Sprite ground(sprites.GetTexture(), groundRect);
        ground.setPosition({centerX + (-384.0f + 64.0f * column) * scale, platformY});
        ground.setScale({64.0f * scale / static_cast<float>(groundRect.size.x),
                         64.0f * scale / static_cast<float>(groundRect.size.y)});
        window.draw(ground);
    }

    sf::CircleShape ball(59.0f * scale);
    const float ballLeft = centerX + ballPosition.x * scale;
    const float ballTop = centerY + (ballPosition.y - 128.0f) * scale;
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

    const float goalX = centerX + 352.0f * scale;
    const float goalY = platformY - 32.0f * scale;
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
    const auto& flagRect = sprites.GetTextureRect(goalFlagSprite);
    sf::Sprite goalFlag(sprites.GetTexture(), flagRect);
    goalFlag.setPosition({goalX - 25.0f * scale, goalY - 32.0f * scale});
    goalFlag.setScale({50.0f * scale / static_cast<float>(flagRect.size.x),
                       50.0f * scale / static_cast<float>(flagRect.size.y)});
    window.draw(goalFlag);
    DrawPixelText(window, "GOAL", goalX, goalY - 57.0f * scale,
                  2.5f * scale, {255, 230, 173});

    // Gravity direction follows the currently selected control angle.
    const sf::Vector2f anchor(76.0f * scale, 114.0f * scale);
    const sf::Vector2f direction(std::sin(gravityAngle), std::cos(gravityAngle));
    const sf::Vector2f perpendicular(direction.y, -direction.x);
    const sf::Vector2f shaftEnd = anchor + direction * (38.0f * scale);
    sf::ConvexShape shaft(4);
    shaft.setPoint(0, anchor + perpendicular * (2.5f * scale));
    shaft.setPoint(1, anchor - perpendicular * (2.5f * scale));
    shaft.setPoint(2, shaftEnd - perpendicular * (2.5f * scale));
    shaft.setPoint(3, shaftEnd + perpendicular * (2.5f * scale));
    shaft.setFillColor({130, 241, 229});
    window.draw(shaft);
    const sf::Vector2f tip = anchor + direction * (55.0f * scale);
    const sf::Vector2f headBase = anchor + direction * (37.0f * scale);
    sf::ConvexShape arrow(3);
    arrow.setPoint(0, tip);
    arrow.setPoint(1, headBase + perpendicular * (10.0f * scale));
    arrow.setPoint(2, headBase - perpendicular * (10.0f * scale));
    arrow.setFillColor({130, 241, 229});
    window.draw(arrow);

    const float angleMagnitude = std::abs(gravityAngle);
    const std::string directionLabel = angleMagnitude < 0.01f
        ? "DOWN"
        : (gravityAngle < 0.0f ? "LEFT " : "RIGHT ") +
          std::string(angleMagnitude > 0.392699082f ? "HARD" : "SLIGHT");
    DrawPixelText(window, "GRAVITY: " + directionLabel, 173.0f * scale,
                  179.0f * scale, 2.5f * scale, {202, 232, 234});

    FillRect(window, {{centerX - 290.0f * scale, centerY - 27.0f * scale},
                      {580.0f * scale, 77.0f * scale}}, {5, 15, 30, 220},
             {88, 145, 165}, 2.0f * scale);
    DrawPixelText(window, "LEVEL PLACEHOLDER", centerX,
                  centerY - 12.0f * scale, 6.0f * scale, {255, 205, 113});
    DrawPixelText(window, "COURSE GEOMETRY IS BEING BUILT", centerX,
                  centerY + 26.0f * scale, 2.5f * scale, {222, 236, 241});

    DrawPixelText(window, "ARROWS: SLIGHT TILT", centerX,
                  height - 104.0f * scale, 3.0f * scale, {232, 246, 255});
    DrawPixelText(window, "SPACE + ARROWS: HARD TILT", centerX,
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
inline std::shared_ptr<GameSceneView> MakePauseScene(GameEngineView* engine, float ballRotation,
                                                     float gravityAngle,
                                                     ECSEngine::Point2D ballPosition);
inline void SyncBallAvatarPreview(GameSceneView* scene, ECSEngine::Point2D ballPosition);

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
    LevelPlaceholderSystem(ECSEngine::SpriteID goalFlagSprite,
                           ECSEngine::SpriteID platformGroundSprite)
        : mGoalFlagSprite(goalFlagSprite), mPlatformGroundSprite(platformGroundSprite) {}

    const std::string& GetName() const override {
        static const std::string name("LevelPlaceholderSystem");
        return name;
    }
    ECSEngine::tSystemReturn Run(GameEngineView* engine, GameSceneView* scene) override {
        const float time = mClock.getElapsedTime().asSeconds();
        mBallRotation = CurrentBallRotation(scene);
        mBallPosition = CurrentBallLocation(scene);
        if (!mFinished && BallOverlapsGoal(scene)) {
            mFinished = true;
            if (scene->GetSoundManager().HasSound("levelfinish"))
                scene->GetSoundManager().PlaySound("levelfinish");
            auto& entities = scene->GetEntityManager();
            for (auto it = entities.begin(); it != entities.end(); ++it) {
                if (!it->IsValid() || it->GetName() != "player") continue;
                const auto id = it->GetID();
                if (entities.HasComponent<ECSEngine::MovementComponent>(id))
                    entities.GetComponent<ECSEngine::MovementComponent>(id).velocity = {};
            }
        }
        if (auto* input = FindInput(scene)) {
            const bool escape = input->keydown[ECSEngine::Key::Escape] &&
                                !input->lastKeydown[ECSEngine::Key::Escape];
            if (escape) {
                engine->AddScene(MakePauseScene(
                    engine, mBallRotation, CurrentGravityAngle(scene), mBallPosition));
            }
        }
        auto window = scene->GetWindowManager().GetWindow();
        if (window) DrawLevelMock(*window, scene->GetShaderManager(), scene->GetSpriteManager(),
                                  mGoalFlagSprite, mPlatformGroundSprite, mBallPosition,
                                  mBallRotation, time, CurrentGravityAngle(scene));
        if (window && mFinished)
            DrawPixelText(*window, "COURSE COMPLETE!", static_cast<float>(window->getSize().x) * 0.5f,
                          static_cast<float>(window->getSize().y) * 0.5f - 82.0f * UiScale(*window),
                          6.0f * UiScale(*window), {130, 241, 229});
        return ECSEngine::kContinue;
    }

private:
    static bool BallOverlapsGoal(GameSceneView* scene) {
        auto& entities = scene->GetEntityManager();
        for (auto it = entities.begin(); it != entities.end(); ++it) {
            if (!it->IsValid() || it->GetName() != "player") continue;
            const auto id = it->GetID();
            if (!entities.HasComponent<ECSEngine::LocationComponent>(id)) return false;
            const auto& location = entities.GetComponent<ECSEngine::LocationComponent>(id).loc;
            constexpr float radius = 59.0f;
            constexpr float goalLeft = 320.0f;
            constexpr float goalTop = 192.0f;
            constexpr float goalRight = 384.0f;
            constexpr float goalBottom = 256.0f;
            const ECSEngine::Point2D center(location.x + radius, location.y + radius);
            const float closestX = std::clamp(center.x, goalLeft, goalRight);
            const float closestY = std::clamp(center.y, goalTop, goalBottom);
            const float dx = center.x - closestX;
            const float dy = center.y - closestY;
            return dx * dx + dy * dy <= radius * radius;
        }
        return false;
    }

    sf::Clock mClock;
    float mBallRotation = 0.0f;
    ECSEngine::Point2D mBallPosition{-320.0f, 138.0f};
    bool mFinished = false;
    ECSEngine::SpriteID mGoalFlagSprite;
    ECSEngine::SpriteID mPlatformGroundSprite;
};

class PauseMenuSystem final : public ECSEngine::System<ROLLING_GAME_COMPONENTS> {
public:
    PauseMenuSystem(float ballRotation, float gravityAngle, ECSEngine::Point2D ballPosition,
                    ECSEngine::SpriteID goalFlagSprite,
                    ECSEngine::SpriteID platformGroundSprite)
        : mBallRotation(ballRotation), mGravityAngle(gravityAngle), mBallPosition(ballPosition),
          mGoalFlagSprite(goalFlagSprite), mPlatformGroundSprite(platformGroundSprite) {}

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
            DrawLevelMock(*window, scene->GetShaderManager(), scene->GetSpriteManager(),
                          mGoalFlagSprite, mPlatformGroundSprite, mBallPosition, mBallRotation,
                          mClock.getElapsedTime().asSeconds(), mGravityAngle);
            DrawPauseMenu(*window, mSelected);
        }
        return ECSEngine::kContinue;
    }

private:
    sf::Clock mClock;
    float mBallRotation;
    float mGravityAngle;
    ECSEngine::Point2D mBallPosition;
    ECSEngine::SpriteID mGoalFlagSprite;
    ECSEngine::SpriteID mPlatformGroundSprite;
    int mSelected = 0;
};

inline void AddBallAvatarPreview(const std::shared_ptr<GameSceneView>& scene,
                                const ECSEngine::SpriteAtlas& atlas,
                                ECSEngine::Point2D ballPosition = {-320.0f, 138.0f}) {
    const auto idle = atlas.Get("avatar.idle");
    const auto walk = atlas.Get("avatar.walk_1");
    const auto walkAlt = atlas.Get("avatar.walk_2");
    const auto player = scene->GetEntityManager().CreateEntity("BallAvatarPreview");
    scene->GetEntityManager().AddComponent(player, ECSEngine::LocationComponent{
        ballPosition + ECSEngine::Point2D(18.0f, 18.0f)});
    ECSEngine::SpriteComponent avatar;
    avatar.textureID = idle;
    avatar.bounds = ECSEngine::Rect(0.0f, 0.0f, 82.0f, 82.0f);
    avatar.layer = 3;
    avatar.shaderName = "pulse";
    avatar.animationFrames = {idle, walk, walkAlt};
    avatar.framesPerAnimationFrame = 8;
    scene->GetEntityManager().AddComponent(player, std::move(avatar));
}

inline void SyncBallAvatarPreview(GameSceneView* scene, ECSEngine::Point2D ballPosition) {
    auto& entities = scene->GetEntityManager();
    for (auto it = entities.begin(); it != entities.end(); ++it) {
        if (!it->IsValid() || it->GetName() != "BallAvatarPreview") continue;
        const auto id = it->GetID();
        if (entities.HasComponent<ECSEngine::LocationComponent>(id)) {
            entities.GetComponent<ECSEngine::LocationComponent>(id).loc =
                ballPosition + ECSEngine::Point2D(18.0f, 18.0f);
        }
    }
}

class BallAvatarFollowSystem final : public ECSEngine::System<ROLLING_GAME_COMPONENTS> {
public:
    const std::string& GetName() const override {
        static const std::string name("BallAvatarFollowSystem");
        return name;
    }
    ECSEngine::tSystemReturn Run(GameEngineView*, GameSceneView* scene) override {
        auto& entities = scene->GetEntityManager();
        ECSEngine::Point2D ballPosition;
        bool foundBall = false;
        for (auto it = entities.begin(); it != entities.end(); ++it) {
            if (!it->IsValid() || it->GetName() != "player") continue;
            const auto id = it->GetID();
            if (!entities.HasComponent<ECSEngine::LocationComponent>(id)) continue;
            ballPosition = entities.GetComponent<ECSEngine::LocationComponent>(id).loc;
            foundBall = true;
            break;
        }
        if (foundBall) SyncBallAvatarPreview(scene, ballPosition);
        return ECSEngine::kContinue;
    }
};

inline std::shared_ptr<GameSceneView> MakeLevelScene(GameEngineView* engine) {
    auto scene = engine->MakeScene();
    auto atlas = RegisterCourseAtlas(scene);
    DrawSkyBackdrop(scene, atlas);
    RegisterCourseShaders(scene);
    RegisterGameplaySounds(scene);
    AddGravityInputEntity(scene);
    auto& systems = scene->GetSystemManager();
    systems.AddSystem(std::make_unique<ECSEngine::CollisionLateSystem<ROLLING_GAME_COMPONENTS>>());
    systems.AddSystem(std::make_unique<ECSEngine::GravityControlSystem<ROLLING_GAME_COMPONENTS>>());
    systems.AddSystem(std::make_unique<ECSEngine::GravitySystem<ROLLING_GAME_COMPONENTS>>());
    systems.AddSystem(std::make_unique<ECSEngine::MovementSystem<ROLLING_GAME_COMPONENTS>>());
    systems.AddSystem(std::make_unique<ECSEngine::CollisionSystem<ROLLING_GAME_COMPONENTS>>());
    systems.AddSystem(std::make_unique<ECSEngine::OutOfBoundsSystem<ROLLING_GAME_COMPONENTS>>(
        kPreviewOutOfBoundsY));
    systems.AddSystem(std::make_unique<BallAvatarFollowSystem>());
    systems.AddSystem(std::make_unique<ECSEngine::CameraSystem<ROLLING_GAME_COMPONENTS>>());
    systems.AddSystem(std::make_unique<ECSEngine::SpriteSystem<ROLLING_GAME_COMPONENTS>>());
    systems.AddSystem(std::make_unique<LevelPlaceholderSystem>(
        atlas.Get("goal.flag"), atlas.Get("terrain.platform_ground")));
    AddBallAvatarPreview(scene, atlas);
    return scene;
}

inline std::shared_ptr<GameSceneView> MakePauseScene(GameEngineView* engine, float ballRotation,
                                                     float gravityAngle,
                                                     ECSEngine::Point2D ballPosition) {
    auto scene = engine->MakeScene();
    auto atlas = RegisterCourseAtlas(scene);
    DrawSkyBackdrop(scene, atlas);
    RegisterCourseShaders(scene);
    AddInputEntity(scene);
    scene->GetSystemManager().AddSystem(std::make_unique<ECSEngine::SpriteSystem<ROLLING_GAME_COMPONENTS>>());
    scene->GetSystemManager().AddSystem(std::make_unique<PauseMenuSystem>(
        ballRotation, gravityAngle, ballPosition, atlas.Get("goal.flag"),
        atlas.Get("terrain.platform_ground")));
    AddBallAvatarPreview(scene, atlas, ballPosition);
    return scene;
}

} // namespace RollingGame
