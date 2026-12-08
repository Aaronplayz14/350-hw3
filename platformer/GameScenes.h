#pragma once

#include <algorithm>
#include <array>
#include <cmath>
#include <filesystem>
#include <memory>
#include <string>
#include <utility>
#include <vector>

#include <SFML/Graphics.hpp>

#include "CameraSystem.h"
#include "CollisionLateSystem.h"
#include "CollisionSystem.h"
#include "CourseMap.h"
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

constexpr float kBallRadius = 59.0f;
constexpr float kRespawnMargin = 8.0f;

struct CourseInfo {
    const char* mapFile;
    const char* subtitle;
};

inline constexpr std::array kPlayableCourses = {
    CourseInfo{"course_01.map", "THE FIRST ROLL"},
    CourseInfo{"course_02.map", ""},
    CourseInfo{"course_03.map", ""},
    CourseInfo{"course_04.map", ""}
};

inline std::string CourseNumber(int courseIndex) {
    const int number = courseIndex + 1;
    return (number < 10 ? "0" : "") + std::to_string(number);
}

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

inline ECSEngine::EntityID AddGravityInputEntity(const std::shared_ptr<GameSceneView>& scene,
                                                 ECSEngine::Point2D start) {
    auto& entities = scene->GetEntityManager();
    const auto id = entities.CreateEntity("player");
    entities.AddComponent(id, ECSEngine::InputComponent(id));
    entities.AddComponent(id, ECSEngine::LocationComponent{start});
    entities.AddComponent(id, ECSEngine::MovementComponent{ECSEngine::Point2D()});
    entities.AddComponent(id, ECSEngine::GravityComponent(
        ECSEngine::Point2D(0.0f, ECSEngine::kDefaultGravityMagnitude)));
    auto ballCollision = ECSEngine::MakeCircleCollision(kBallRadius, false);
    ballCollision.previousCollisionBox = ballCollision.collisionBox + start;
    entities.AddComponent(id, ballCollision);
    entities.AddComponent(id, ECSEngine::PhysicsComponent{});
    entities.AddComponent(id, ECSEngine::RespawnComponent{start});
    return id;
}

/// Adds a camera that centers on the player but stays inside the course map.
/// Course maps are tile grids, so the view is clamped to the map's world rect.
inline void AddCourseCamera(const std::shared_ptr<GameSceneView>& scene,
                            ECSEngine::EntityID target, const CourseMap& course) {
    using namespace ECSEngine;
    auto& entities = scene->GetEntityManager();
    const auto id = entities.CreateEntity("Camera");
    CameraComponent camera{};
    camera.worldUnitsPerPixel = 1.0f;
    camera.followTargetCenter = true;
    camera.clampToBounds = true;
    camera.hardExclusion = Rect(0.0f, 0.0f, 1024.0f, 768.0f);
    camera.softExclusion = Rect(307.0f, 230.0f, 410.0f, 308.0f);
    camera.speed = 1.0f;

    auto window = scene->GetWindowManager().GetWindow();
    const float halfWidth = static_cast<float>(window->getSize().x) * 0.5f *
                            camera.worldUnitsPerPixel;
    const float halfHeight = static_cast<float>(window->getSize().y) * 0.5f *
                             camera.worldUnitsPerPixel;
    const Point2D mapMin = course.origin;
    const Point2D mapMax = course.origin + Point2D(
        static_cast<float>(course.columns) * course.tileSize.x,
        static_cast<float>(course.rows) * course.tileSize.y);

    // If the map is smaller than the view on an axis, lock the camera to its center.
    auto clampAxis = [](float low, float high) {
        if (low > high) {
            const float center = (low + high) * 0.5f;
            return std::pair<float, float>{center, center};
        }
        return std::pair<float, float>{low, high};
    };
    const auto [minX, maxX] = clampAxis(mapMin.x + halfWidth, mapMax.x - halfWidth);
    const auto [minY, maxY] = clampAxis(mapMin.y + halfHeight, mapMax.y - halfHeight);

    camera.minPosition = Point2D(minX, minY);
    camera.maxPosition = Point2D(maxX, maxY);
    camera.position = Point2D(minX, minY);
    entities.AddComponent(id, camera);
    entities.AddComponent(id, CameraFollower{target});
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
    return {};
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

struct CourseGoal {
    ECSEngine::Point2D center;
    ECSEngine::Rect trigger;
    ECSEngine::SpriteID sprite;
};

inline CourseGoal RegisterCourseGoal(GameSceneView& scene, const CourseMap& course) {
    const auto& flag = course.dictionary.at('F');
    return {course.goalMarker + course.tileSize * 0.5f,
            flag.collision + course.goalMarker,
            scene.GetSpriteManager().RegisterTexture(AssetPath(flag.texture), flag.source)};
}

inline void AddCourseTerrain(GameSceneView& scene, const CourseMap& course, bool addCollisions) {
    using namespace ECSEngine;
    auto& entities = scene.GetEntityManager();
    auto& sprites = scene.GetSpriteManager();
    std::vector<Rect> floorBounds;
    for (const CourseTile& tile : course.terrain) {
        const auto& definition = course.dictionary.at(tile.symbol);
        const auto id = entities.CreateEntity("CourseTile");
        entities.AddComponent(id, LocationComponent{tile.position});
        SpriteComponent sprite;
        sprite.textureID = sprites.RegisterTexture(AssetPath(definition.texture), definition.source);
        sprite.bounds = Rect(0.0f, 0.0f, course.tileSize.x, course.tileSize.y);
        sprite.layer = 3;
        entities.AddComponent(id, std::move(sprite));

        if (!addCollisions || definition.collision.width <= 0.0f ||
            definition.collision.height <= 0.0f) continue;
        auto collision = MakeMapCollision(tile.symbol, definition.collision,
                                          course.tileSize.x, course.tileSize.y);
        collision.previousCollisionBox = collision.collisionBox + tile.position;
        if (collision.doesDamage || collision.shape != CollisionShape::Rectangle) {
            entities.AddComponent(id, collision);
            continue;
        }

        // Merge adjacent rectangles so rolling across a continuous floor has no tile seams.
        const Rect& bounds = collision.previousCollisionBox;
        if (!floorBounds.empty()) {
            Rect& previous = floorBounds.back();
            if (previous.topLeft.y == bounds.topLeft.y && previous.height == bounds.height &&
                previous.topLeft.x + previous.width == bounds.topLeft.x) {
                previous.width += bounds.width;
                continue;
            }
        }
        floorBounds.push_back(bounds);
    }
    for (const Rect& bounds : floorBounds) {
        const auto id = entities.CreateEntity("CoursePlatform");
        entities.AddComponent(id, LocationComponent{bounds.topLeft});
        CollisionComponent collision{};
        collision.staticEntity = 1;
        collision.collisionBox = Rect(0.0f, 0.0f, bounds.width, bounds.height);
        collision.previousCollisionBox = bounds;
        entities.AddComponent(id, collision);
    }
}

inline void DrawSkyBackdrop(const std::shared_ptr<GameSceneView>& scene,
                            const ECSEngine::SpriteAtlas& atlas,
                            ECSEngine::Point2D worldOrigin,
                            ECSEngine::Point2D worldSize) {
    using namespace ECSEngine;
    auto& entities = scene->GetEntityManager();
    auto window = scene->GetWindowManager().GetWindow();
    const float worldScale = scene->GetWindowManager().GetWorldScale();
    scene->GetWindowManager().SetWorldCenter(
        worldOrigin + Point2D(window->getSize().x * 0.5f * worldScale,
                              window->getSize().y * 0.5f * worldScale));

    constexpr float tileWidth = 1024.0f / 3.0f;
    constexpr float tileHeight = 256.0f;
    // Cover the whole map so the parallax layers never expose empty space
    // while the camera follows the player across it. One extra column on each
    // side also keeps the backdrop filled during collision shake at the edges.
    const std::size_t mapColumns = std::max<std::size_t>(
        1, static_cast<std::size_t>(std::ceil(worldSize.x / tileWidth)));
    const std::size_t columns = mapColumns + 2;
    const std::size_t rows = std::max<std::size_t>(
        1, static_cast<std::size_t>(std::lround(worldSize.y / tileHeight)));
    const Point2D backdropOrigin = worldOrigin - Point2D(tileWidth, 0.0f);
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
                backdropOrigin + Point2D(static_cast<float>(column) * tileWidth,
                                         static_cast<float>(row) * tileHeight)});
            SpriteComponent sprite;
            sprite.textureID = textureID;
            sprite.bounds = Rect(0.0f, 0.0f, tileWidth, tileHeight);
            sprite.layer = layer;
            sprite.parallaxFactor = parallax;
            entities.AddComponent(id, std::move(sprite));
        }
    }
}

/// Menu backdrop: one screen of background at the level's default framing.
inline void DrawSkyBackdrop(const std::shared_ptr<GameSceneView>& scene,
                            const ECSEngine::SpriteAtlas& atlas) {
    DrawSkyBackdrop(scene, atlas, {-512.0f, -256.0f}, {1024.0f, 768.0f});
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
        const bool isReady = course < static_cast<int>(kPlayableCourses.size());
        FillRect(window, {{x, y}, {cardWidth * scale, cardHeight * scale}},
                 isSelected ? sf::Color(15, 50, 66, 255) : sf::Color(9, 27, 45, 245),
                 isSelected ? sf::Color(130, 241, 229) : sf::Color(37, 68, 88),
                 (isSelected ? 3.0f : 1.0f) * scale);
        DrawPixelText(window, CourseNumber(course), x + cardWidth * scale * 0.5f,
                      y + 17.0f * scale, 7.0f * scale,
                      isReady ? sf::Color(255, 205, 113) : sf::Color(144, 166, 183));
        DrawPixelText(window, isReady ? "READY" : "SOON", x + cardWidth * scale * 0.5f,
                      y + 72.0f * scale, 3.0f * scale,
                      isReady ? sf::Color(130, 241, 229) : sf::Color(117, 139, 154));
    }

    std::string status = "COMING SOON";
    if (selected < static_cast<int>(kPlayableCourses.size())) {
        const std::string subtitle = kPlayableCourses[selected].subtitle;
        status = subtitle.empty() ? "COURSE " + CourseNumber(selected) : subtitle;
    }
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

inline void DrawLevel(GameSceneView& scene, sf::RenderWindow& window, int courseIndex,
                      const CourseGoal& goal, ECSEngine::Point2D ballPosition, float ballRotation,
                      float glowTime, float gravityAngle) {
    auto& shaders = scene.GetShaderManager();
    auto& sprites = scene.GetSpriteManager();
    auto& camera = scene.GetWindowManager();
    const float scale = UiScale(window);
    const float width = static_cast<float>(window.getSize().x);
    const float height = static_cast<float>(window.getSize().y);
    const float centerX = width * 0.5f;

    std::string title = "COURSE " + CourseNumber(courseIndex);
    const std::string subtitle = kPlayableCourses[courseIndex].subtitle;
    if (!subtitle.empty()) title += " - " + subtitle;
    DrawPixelText(window, title, centerX, 34.0f * scale, 4.0f * scale, {247, 246, 232});
    DrawPixelText(window, "ESC  PAUSE", width - 120.0f * scale,
                  36.0f * scale, 3.0f * scale, {130, 241, 229});

    const auto ballTopLeft = camera.WorldToWindow(ballPosition);
    const float ballRadius = camera.WorldToWindow(kBallRadius);
    sf::CircleShape ball(ballRadius);
    ball.setPosition({ballTopLeft.x, ballTopLeft.y});
    ball.setFillColor(sf::Color::White);
    if (auto* shader = shaders.GetShader("ball-fill")) {
        shader->setUniform("effectCenter", sf::Glsl::Vec2(
            ballTopLeft.x + ballRadius, height - ballTopLeft.y - ballRadius));
        shader->setUniform("ballRadius", ballRadius);
        shader->setUniform("splitAngle", ballRotation);
        sf::RenderStates states;
        states.shader = shader;
        window.draw(ball, states);
    } else {
        window.draw(ball);
    }
    sf::CircleShape outline(ballRadius);
    outline.setPosition(ball.getPosition());
    outline.setFillColor(sf::Color::Transparent);
    outline.setOutlineColor({235, 246, 246});
    outline.setOutlineThickness(camera.WorldToWindow(5.0f));
    window.draw(outline);

    const auto [goalX, goalY] = camera.WorldToWindow(goal.center);
    const float glowRadius = camera.WorldToWindow(38.0f);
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
    const auto& flagRect = sprites.GetTextureRect(goal.sprite);
    sf::Sprite goalFlag(sprites.GetTexture(), flagRect);
    goalFlag.setPosition({goalX - camera.WorldToWindow(25.0f),
                          goalY - camera.WorldToWindow(32.0f)});
    const float flagSize = camera.WorldToWindow(50.0f);
    goalFlag.setScale({flagSize / static_cast<float>(flagRect.size.x),
                       flagSize / static_cast<float>(flagRect.size.y)});
    window.draw(goalFlag);
    DrawPixelText(window, "GOAL", goalX, goalY - camera.WorldToWindow(57.0f),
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

    DrawPixelText(window, "ARROWS: SLIGHT TILT", centerX,
                  height - 104.0f * scale, 3.0f * scale, {232, 246, 255});
    DrawPixelText(window, "SPACE + ARROWS: HARD TILT", centerX,
                  height - 70.0f * scale, 2.5f * scale, {186, 211, 224});
}

inline void DrawPauseMenu(sf::RenderWindow& window, int selected, int courseIndex) {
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
    DrawPixelText(window, "COURSE " + CourseNumber(courseIndex), centerX, centerY - 84.0f * scale,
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

inline std::shared_ptr<GameSceneView> MakeLevelScene(GameEngineView* engine, int courseIndex);
inline std::shared_ptr<GameSceneView> MakePauseScene(GameEngineView* engine, int courseIndex,
                                                    const CourseMap& course,
                                                    float ballRotation, float gravityAngle,
                                                    ECSEngine::Point2D ballPosition,
                                                    ECSEngine::Point2D cameraPosition,
                                                    float cameraScale);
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
            if (enter && !enterBefore && mSelected < static_cast<int>(kPlayableCourses.size())) {
                engine->AddScene(MakeLevelScene(engine, mSelected));
            }
        }
        DrawCourseSelect(*window, mSelected);
        return ECSEngine::kContinue;
    }

private:
    int mSelected = 0;
};

class CourseSystem final : public ECSEngine::System<ROLLING_GAME_COMPONENTS> {
public:
    CourseSystem(int courseIndex, CourseMap course, CourseGoal goal)
        : mCourseIndex(courseIndex), mCourse(std::move(course)), mGoal(goal) {}

    const std::string& GetName() const override {
        static const std::string name("CourseSystem");
        return name;
    }
    ECSEngine::tSystemReturn Run(GameEngineView* engine, GameSceneView* scene) override {
        const float ballRotation = CurrentBallRotation(scene);
        const auto ballPosition = CurrentBallLocation(scene);
        const float gravityAngle = CurrentGravityAngle(scene);
        if (!mFinished && BallOverlapsGoal(ballPosition, mGoal.trigger)) {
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
                const auto cameraPosition = scene->GetWindowManager().GetWorldCenter();
                const float cameraScale = scene->GetWindowManager().GetWorldScale();
                engine->AddScene(MakePauseScene(engine, mCourseIndex, mCourse, ballRotation,
                                                gravityAngle, ballPosition, cameraPosition,
                                                cameraScale));
            }
        }
        auto window = scene->GetWindowManager().GetWindow();
        if (window) DrawLevel(*scene, *window, mCourseIndex, mGoal, ballPosition, ballRotation,
                              mClock.getElapsedTime().asSeconds(), gravityAngle);
        if (window && mFinished)
            DrawPixelText(*window, "COURSE COMPLETE!", static_cast<float>(window->getSize().x) * 0.5f,
                          static_cast<float>(window->getSize().y) * 0.5f - 82.0f * UiScale(*window),
                          6.0f * UiScale(*window), {130, 241, 229});
        return ECSEngine::kContinue;
    }

private:
    static bool BallOverlapsGoal(const ECSEngine::Point2D& location, const ECSEngine::Rect& goal) {
        const ECSEngine::Point2D center = location + kBallRadius;
        const float closestX = std::clamp(center.x, goal.topLeft.x, goal.topLeft.x + goal.width);
        const float closestY = std::clamp(center.y, goal.topLeft.y, goal.topLeft.y + goal.height);
        const float dx = center.x - closestX;
        const float dy = center.y - closestY;
        return dx * dx + dy * dy <= kBallRadius * kBallRadius;
    }

    sf::Clock mClock;
    int mCourseIndex;
    CourseMap mCourse;
    CourseGoal mGoal;
    bool mFinished = false;
};

class PauseMenuSystem final : public ECSEngine::System<ROLLING_GAME_COMPONENTS> {
public:
    PauseMenuSystem(int courseIndex, float ballRotation, float gravityAngle,
                    ECSEngine::Point2D ballPosition, CourseGoal goal)
        : mCourseIndex(courseIndex), mBallRotation(ballRotation), mGravityAngle(gravityAngle),
          mBallPosition(ballPosition), mGoal(goal) {}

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
                    engine->AddScene(MakeLevelScene(engine, mCourseIndex));
                } else {
                    engine->PopScene();
                    engine->PopScene();
                }
            }
        }
        auto window = scene->GetWindowManager().GetWindow();
        if (window) {
            DrawLevel(*scene, *window, mCourseIndex, mGoal, mBallPosition, mBallRotation,
                      mClock.getElapsedTime().asSeconds(), mGravityAngle);
            DrawPauseMenu(*window, mSelected, mCourseIndex);
        }
        return ECSEngine::kContinue;
    }

private:
    sf::Clock mClock;
    int mCourseIndex;
    float mBallRotation;
    float mGravityAngle;
    ECSEngine::Point2D mBallPosition;
    CourseGoal mGoal;
    int mSelected = 0;
};

inline void AddBallAvatarPreview(const std::shared_ptr<GameSceneView>& scene,
                                 const ECSEngine::SpriteAtlas& atlas,
                                 ECSEngine::Point2D ballPosition) {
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

inline std::shared_ptr<GameSceneView> MakeLevelScene(GameEngineView* engine, int courseIndex) {
    auto course = LoadCourseMap(AssetPath(kPlayableCourses.at(courseIndex).mapFile));
    // Keep the ball aligned with the bottom of the player marker's sprite.
    const auto start = course.playerMarker + ECSEngine::Point2D(
        0.0f, course.dictionary.at('P').source.height - 2.0f * kBallRadius);
    auto scene = engine->MakeScene();
    auto atlas = RegisterCourseAtlas(scene);
    DrawSkyBackdrop(scene, atlas, course.origin,
                    {static_cast<float>(course.columns) * course.tileSize.x,
                     static_cast<float>(course.rows) * course.tileSize.y});
    RegisterCourseShaders(scene);
    RegisterGameplaySounds(scene);
    const auto player = AddGravityInputEntity(scene, start);
    AddCourseCamera(scene, player, course);
    AddCourseTerrain(*scene, course, true);
    const auto goal = RegisterCourseGoal(*scene, course);
    auto& systems = scene->GetSystemManager();
    systems.AddSystem(std::make_unique<ECSEngine::CollisionLateSystem<ROLLING_GAME_COMPONENTS>>());
    systems.AddSystem(std::make_unique<ECSEngine::GravityControlSystem<ROLLING_GAME_COMPONENTS>>());
    systems.AddSystem(std::make_unique<ECSEngine::GravitySystem<ROLLING_GAME_COMPONENTS>>());
    systems.AddSystem(std::make_unique<ECSEngine::MovementSystem<ROLLING_GAME_COMPONENTS>>());
    systems.AddSystem(std::make_unique<ECSEngine::CollisionSystem<ROLLING_GAME_COMPONENTS>>());
    systems.AddSystem(std::make_unique<ECSEngine::OutOfBoundsSystem<ROLLING_GAME_COMPONENTS>>(
        course.bottom + kRespawnMargin));
    systems.AddSystem(std::make_unique<BallAvatarFollowSystem>());
    systems.AddSystem(std::make_unique<ECSEngine::CameraSystem<ROLLING_GAME_COMPONENTS>>());
    systems.AddSystem(std::make_unique<ECSEngine::SpriteSystem<ROLLING_GAME_COMPONENTS>>());
    systems.AddSystem(std::make_unique<CourseSystem>(courseIndex, std::move(course), goal));
    AddBallAvatarPreview(scene, atlas, start);
    return scene;
}

inline std::shared_ptr<GameSceneView> MakePauseScene(GameEngineView* engine, int courseIndex,
                                                    const CourseMap& course,
                                                    float ballRotation, float gravityAngle,
                                                    ECSEngine::Point2D ballPosition,
                                                    ECSEngine::Point2D cameraPosition,
                                                    float cameraScale) {
    auto scene = engine->MakeScene();
    auto atlas = RegisterCourseAtlas(scene);
    DrawSkyBackdrop(scene, atlas, course.origin,
                    {static_cast<float>(course.columns) * course.tileSize.x,
                     static_cast<float>(course.rows) * course.tileSize.y});
    // Freeze the paused frame at the same camera position as gameplay.
    scene->GetWindowManager().SetWorldScale(cameraScale);
    scene->GetWindowManager().SetWorldCenter(cameraPosition);
    RegisterCourseShaders(scene);
    AddCourseTerrain(*scene, course, false);
    const auto goal = RegisterCourseGoal(*scene, course);
    AddInputEntity(scene);
    scene->GetSystemManager().AddSystem(std::make_unique<ECSEngine::SpriteSystem<ROLLING_GAME_COMPONENTS>>());
    scene->GetSystemManager().AddSystem(std::make_unique<PauseMenuSystem>(
        courseIndex, ballRotation, gravityAngle, ballPosition, goal));
    AddBallAvatarPreview(scene, atlas, ballPosition);
    return scene;
}

} // namespace RollingGame
