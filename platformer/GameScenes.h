#pragma once

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <filesystem>
#include <iostream>
#include <memory>
#include <random>
#include <string>
#include <unordered_map>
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
#include "Keyboard.h"
#include "MovementSystem.h"
#include "OutOfBoundsSystem.h"
#include "PhysicsComponent.h"
#include "PixelFont.h"
#include "Scene.h"
#include "SpriteAtlas.h"
#include "SpriteSystem.h"

namespace RollingGame {

#define ROLLING_GAME_COMPONENTS ECSEngine::LocationComponent, ECSEngine::MovementComponent, \
    ECSEngine::CollisionComponent, ECSEngine::SpriteComponent, \
    ECSEngine::CameraComponent, ECSEngine::CameraFollower, ECSEngine::InputComponent, \
    ECSEngine::GravityComponent, ECSEngine::RespawnComponent, ECSEngine::PhysicsComponent

using GameEngineView = ECSEngine::EngineView<ROLLING_GAME_COMPONENTS>;
using GameSceneView = ECSEngine::SceneView<ROLLING_GAME_COMPONENTS>;

constexpr float kBallRadius = 59.0f;
constexpr float kRespawnMargin = 8.0f;
// Level 7's spring should clear the upper platform slightly without reaching
// the top of the wall on its left. Adjust this one value to tune the launch.
constexpr float kSpringBounceHeight = 520.0f;
constexpr sf::Time kSpringAnimationDuration = sf::milliseconds(500);

struct CourseInfo {
    const char* mapFile;
    const char* subtitle;
};

//-----------------------------------------------------------------------
/**
 * @brief Lists the playable courses in level-select order.
 *
 * Implemented with the help of AI.
 */
//-----------------------------------------------------------------------
inline constexpr std::array kPlayableCourses = {
    CourseInfo{"course_01.map", "THE FIRST ROLL"},
    CourseInfo{"course_02.map", ""},
    CourseInfo{"course_03.map", ""},
    CourseInfo{"course_04.map", ""},
    CourseInfo{"course_05.map", ""},
    CourseInfo{"course_06.map", ""},
    CourseInfo{"course_07.map", ""},
    CourseInfo{"course_08.map", ""},
    CourseInfo{"course_09.map", ""},
    CourseInfo{"course_10.map", ""}
};
inline std::array<bool, kPlayableCourses.size()> gCompletedCourses{};

inline std::string CourseNumber(int courseIndex) {
    const int number = courseIndex + 1;
    return (number < 10 ? "0" : "") + std::to_string(number);
}

extern std::string gResourcePath;
extern std::string gExecutablePath;

inline std::string AssetPath(const std::string& file) {
    const std::filesystem::path executable(gExecutablePath);
    const std::array<std::string, 9> candidates = {
        (std::filesystem::path(gResourcePath) / file).string(),
        (executable.parent_path() / "assets" / file).string(),
        (executable.parent_path() / ".." / "assets" / file).string(),
        (executable.parent_path() / ".." / ".." / "assets" / file).string(),
        (std::filesystem::path("assets") / file).string(),
        (std::filesystem::path("../assets") / file).string(),
        (std::filesystem::path("350-hw3/assets") / file).string(),
        (std::filesystem::path("build/assets") / file).string(),
        (std::filesystem::path("../350-hw3/assets") / file).string()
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
                            ECSEngine::EntityID target, const CourseMap& course,
                            float cameraScale, bool clampToBounds) {
    using namespace ECSEngine;
    auto& entities = scene->GetEntityManager();
    const auto id = entities.CreateEntity("Camera");
    CameraComponent camera{};
    camera.worldUnitsPerPixel = cameraScale;
    camera.followTargetCenter = true;
    camera.clampToBounds = clampToBounds;
    camera.hardExclusion = Rect(0.0f, 0.0f, 1024.0f, 768.0f);
    camera.softExclusion = Rect(307.0f, 230.0f, 410.0f, 308.0f);
    camera.speed = 1.0f;

    auto window = scene->GetWindowManager().GetWindow();
    scene->GetWindowManager().SetWorldScale(cameraScale);
    const float halfWidth = static_cast<float>(window->getSize().x) * 0.5f *
                            camera.worldUnitsPerPixel;
    const float halfHeight = static_cast<float>(window->getSize().y) * 0.5f *
                             camera.worldUnitsPerPixel;
    const Point2D mapMin = course.origin;
    const Point2D mapMax = course.origin + Point2D(
        static_cast<float>(course.columns) * course.tileSize.x,
        static_cast<float>(course.rows) * course.tileSize.y);

    // If the map is smaller than the view on an axis, lock the camera to its center.
    auto clampAxis = [](float mapLow, float mapHigh, float halfView) {
        const float low = mapLow + halfView;
        const float high = mapHigh - halfView;
        if (low > high) {
            const float center = (mapLow + mapHigh) * 0.5f;
            return std::pair<float, float>{center, center};
        }
        return std::pair<float, float>{low, high};
    };
    const auto [minX, maxX] = clampAxis(mapMin.x, mapMax.x, halfWidth);
    const auto [minY, maxY] = clampAxis(mapMin.y, mapMax.y, halfHeight);

    camera.minPosition = Point2D(minX, minY);
    camera.maxPosition = Point2D(maxX, maxY);
    const auto& targetLocation = entities.GetComponent<LocationComponent>(target).loc;
    const auto& targetBounds = entities.GetComponent<CollisionComponent>(target).collisionBox;
    camera.position = targetLocation + targetBounds.topLeft +
        Point2D(targetBounds.width / 2.0f, targetBounds.height / 2.0f);
    if (clampToBounds) {
        camera.position.x = std::clamp(camera.position.x, minX, maxX);
        camera.position.y = std::clamp(camera.position.y, minY, maxY);
    }
    scene->GetWindowManager().SetWorldCenter(camera.position);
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

//-----------------------------------------------------------------------
/**
 * @brief Checks the ball against the goal bounds loaded from the course map.
 *
 * Implemented with the help of AI.
 */
//-----------------------------------------------------------------------
inline bool BallOverlapsGoal(const ECSEngine::Point2D& location,
                             const ECSEngine::Rect& goal) {
    const ECSEngine::Point2D center = location + kBallRadius;
    const float closestX = std::clamp(center.x, goal.topLeft.x, goal.topLeft.x + goal.width);
    const float closestY = std::clamp(center.y, goal.topLeft.y, goal.topLeft.y + goal.height);
    const float dx = center.x - closestX;
    const float dy = center.y - closestY;
    return dx * dx + dy * dy <= kBallRadius * kBallRadius;
}

inline CourseGoal RegisterCourseGoal(GameSceneView& scene, const CourseMap& course) {
    const auto& flag = course.dictionary.at('F');
    const auto flagSprite = scene.GetSpriteManager().RegisterTexture(
        AssetPath(flag.texture), flag.source);
    const auto flagEntity = scene.GetEntityManager().CreateEntity("CourseGoalFlag");
    scene.GetEntityManager().AddComponent(flagEntity,
        ECSEngine::LocationComponent{course.goalMarker});
    ECSEngine::SpriteComponent sprite;
    sprite.textureID = flagSprite;
    sprite.bounds = ECSEngine::Rect(0.0f, 0.0f, course.tileSize.x, course.tileSize.y);
    // Terrain is layer 3. The flag follows the terrain and precedes the avatar,
    // which is also layer 3 but is created after the flag entity.
    sprite.layer = 3;
    scene.GetEntityManager().AddComponent(flagEntity, std::move(sprite));
    return {course.goalMarker + course.tileSize * 0.5f,
            flag.collision + course.goalMarker,
            flagSprite};
}

//-----------------------------------------------------------------------
/**
 * @brief Places course tiles and merges adjacent solid platform hitboxes.
 *
 * Implemented with the help of AI.
 */
//-----------------------------------------------------------------------
inline void AddCourseTerrain(GameSceneView& scene, const CourseMap& course, bool addCollisions) {
    using namespace ECSEngine;
    auto& entities = scene.GetEntityManager();
    auto& sprites = scene.GetSpriteManager();
    std::vector<Rect> floorBounds;
    for (const CourseTile& tile : course.terrain) {
        const auto& definition = course.dictionary.at(tile.symbol);
        const auto id = entities.CreateEntity(tile.symbol == 'S' ? "SpringTile" : "CourseTile");
        entities.AddComponent(id, LocationComponent{tile.position});
        SpriteComponent sprite;
        sprite.textureID = sprites.RegisterTexture(AssetPath(definition.texture), definition.source);
        sprite.idleTextureID = sprite.textureID;
        sprite.bounds = Rect(0.0f, 0.0f, course.tileSize.x, course.tileSize.y);
        sprite.layer = 3;
        entities.AddComponent(id, std::move(sprite));

        if (!addCollisions || definition.collision.width <= 0.0f ||
            definition.collision.height <= 0.0f) continue;
        auto collision = MakeMapCollision(tile.symbol, definition.collision,
                                          course.tileSize.x, course.tileSize.y);
        collision.previousCollisionBox = collision.collisionBox + tile.position;
        if (collision.preserveHorizontalVelocity || collision.doesDamage ||
            collision.shape != CollisionShape::Rectangle) {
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

class SpringSystem final : public ECSEngine::System<ROLLING_GAME_COMPONENTS> {
public:
    explicit SpringSystem(ECSEngine::SpriteID activeTextureID)
        : mActiveTextureID(activeTextureID) {}

    const std::string& GetName() const override {
        static const std::string name("SpringSystem");
        return name;
    }

    ECSEngine::tSystemReturn Run(GameEngineView*, GameSceneView* scene) override {
        using namespace ECSEngine;
        auto& entities = scene->GetEntityManager();
        EntityID playerID = 0;
        bool foundPlayer = false;
        for (auto it = entities.begin(); it != entities.end(); ++it) {
            if (!it->IsValid() || it->GetName() != "player") continue;
            playerID = it->GetID();
            foundPlayer = true;
            break;
        }

        const sf::Time now = mClock.getElapsedTime();
        bool touchingSpring = false;
        EntityID launchSpringID = 0;
        bool foundLaunchSpring = false;
        for (auto it = entities.begin(); it != entities.end(); ++it) {
            if (!it->IsValid() || it->GetName() != "SpringTile") continue;
            const EntityID springID = it->GetID();
            if (!entities.HasComponent<SpriteComponent>(springID) ||
                !entities.HasComponent<LocationComponent>(springID)) continue;
            // Restore the idle spring sprite after half a second.
            // Implemented with the help of AI.
            const auto animation = mAnimationEnds.find(springID);
            if (animation != mAnimationEnds.end() && now >= animation->second) {
                auto& sprite = entities.GetComponent<SpriteComponent>(springID);
                sprite.textureID = sprite.idleTextureID;
                mAnimationEnds.erase(animation);
            }
            if (foundPlayer && entities.HasComponent<LocationComponent>(playerID) &&
                entities.HasComponent<MovementComponent>(playerID) &&
                entities.HasComponent<CollisionComponent>(playerID) &&
                entities.HasComponent<CollisionComponent>(springID)) {
                const Rect playerBounds = entities.GetComponent<CollisionComponent>(playerID).collisionBox +
                    entities.GetComponent<LocationComponent>(playerID).loc;
                const Rect springBounds = entities.GetComponent<CollisionComponent>(springID).collisionBox +
                    entities.GetComponent<LocationComponent>(springID).loc;
                const float horizontalContact =
                    std::min(playerBounds.topLeft.x + playerBounds.width,
                             springBounds.topLeft.x + springBounds.width) -
                    std::max(playerBounds.topLeft.x, springBounds.topLeft.x);
                const float verticalContact =
                    std::min(playerBounds.topLeft.y + playerBounds.height,
                             springBounds.topLeft.y + springBounds.height) -
                    std::max(playerBounds.topLeft.y, springBounds.topLeft.y);
                if (horizontalContact >= -2.0f && verticalContact >= -2.0f) {
                    touchingSpring = true;
                    if (!foundLaunchSpring) {
                        launchSpringID = springID;
                        foundLaunchSpring = true;
                    }
                }
            }
        }

        // Launch on first contact with the spring, including side contact.
        // Keep one launch per continuous contact so it cannot retrigger each frame.
        if (touchingSpring && !mWasTouchingSpring && foundPlayer && foundLaunchSpring &&
            entities.HasComponent<MovementComponent>(playerID) &&
            entities.HasComponent<CollisionComponent>(playerID)) {
            float gravity = kDefaultGravityMagnitude;
            if (entities.HasComponent<GravityComponent>(playerID)) {
                const float gravityY = std::abs(
                    entities.GetComponent<GravityComponent>(playerID).acceleration.y);
                if (gravityY > 0.01f) gravity = gravityY;
            }
            entities.GetComponent<MovementComponent>(playerID).velocity.y =
                -std::sqrt(2.0f * gravity * kSpringBounceHeight);
            entities.GetComponent<CollisionComponent>(playerID).onGround = 0;
            auto& sounds = scene->GetSoundManager();
            if (sounds.HasSound("spring")) sounds.PlaySound("spring");
            entities.GetComponent<SpriteComponent>(launchSpringID).textureID = mActiveTextureID;
            mAnimationEnds[launchSpringID] = now + kSpringAnimationDuration;
        }
        mWasTouchingSpring = touchingSpring;

        return ::ECSEngine::kContinue;
    }

private:
    ECSEngine::SpriteID mActiveTextureID;
    sf::Clock mClock;
    std::unordered_map<ECSEngine::EntityID, sf::Time> mAnimationEnds;
    bool mWasTouchingSpring = false;
};

inline void DrawSkyBackdrop(const std::shared_ptr<GameSceneView>& scene,
                            const ECSEngine::SpriteAtlas& atlas,
                            ECSEngine::Point2D worldOrigin,
                            ECSEngine::Point2D worldSize,
                            ECSEngine::Point2D cameraPosition,
                            ECSEngine::Point2D cameraMin,
                            ECSEngine::Point2D cameraMax) {
    using namespace ECSEngine;
    auto& entities = scene->GetEntityManager();
    auto window = scene->GetWindowManager().GetWindow();
    scene->GetWindowManager().SetWorldCenter(cameraPosition);

    // The art is authored as 256x256 tiles. Keep that native size at 1:1
    // zoom instead of stretching it to 768-pixel segments, which was causing
    // the blocky background.
    const float worldScale = scene->GetWindowManager().GetWorldScale();
    const float tileSize = 256.0f * worldScale;
    const Point2D viewSize(static_cast<float>(window->getSize().x) * worldScale,
                           static_cast<float>(window->getSize().y) * worldScale);
    const Point2D halfView = viewSize * 0.5f;
    const Point2D mapBottomRight = worldOrigin + worldSize;

    // Ease each band at a different horizontal rate for depth. Vertical
    // parallax is disabled so the sky/hills/ground bands stay pinned to the
    // screen and never slide apart while the camera moves up or down.
    constexpr float skyParallax = 0.08f;
    constexpr float hillsParallax = 0.16f;
    constexpr float groundParallax = 0.28f;
    const float skyY = cameraPosition.y - halfView.y;
    const float hillsY = skyY + tileSize;
    const float groundY = hillsY + tileSize;
    const float groundHeight = std::max(tileSize, viewSize.y - 2.0f * tileSize);

    auto addLayer = [&](float parallax, int layer, float y, float height,
                        auto textureForColumn) {
        const Point2D backgroundCameraMin = cameraPosition +
            (cameraMin - cameraPosition) * parallax;
        const Point2D backgroundCameraMax = cameraPosition +
            (cameraMax - cameraPosition) * parallax;
        const float left = std::min(worldOrigin.x,
            backgroundCameraMin.x - halfView.x);
        const float right = std::max(mapBottomRight.x,
            backgroundCameraMax.x + halfView.x);
        const long firstColumn = static_cast<long>(std::floor(left / tileSize)) - 1;
        const long lastColumn = static_cast<long>(std::ceil(right / tileSize)) + 1;

        for (long column = firstColumn; column <= lastColumn; ++column) {
            const float x = static_cast<float>(column) * tileSize;
            const EntityID id = entities.CreateEntity("ParallaxBackground");
            entities.AddComponent(id, LocationComponent{Point2D(x, y)});
            SpriteComponent sprite;
            sprite.textureID = textureForColumn(column);
            sprite.bounds = Rect(0.0f, 0.0f, tileSize, height);
            sprite.layer = layer;
            sprite.parallaxFactor = parallax;
            sprite.parallaxFactorY = 0.0f;
            entities.AddComponent(id, std::move(sprite));
        }
    };

    // Top: blue sky with clouds. Middle: hills. Bottom: solid green fill.
    addLayer(skyParallax, 0, skyY, tileSize, [&](long) {
        return atlas.Get("background.sky_clouds");
    });
    addLayer(hillsParallax, 1, hillsY, tileSize, [&](long column) {
        return column % 2 == 0 ? atlas.Get("background.grass_hills")
                               : atlas.Get("background.grass_hills_trees");
    });
    addLayer(groundParallax, 2, groundY, groundHeight, [&](long) {
        return atlas.Get("background.green_fill");
    });
}

/// Menu backdrop: one screen of background at the level's default framing.
inline void DrawSkyBackdrop(const std::shared_ptr<GameSceneView>& scene,
                            const ECSEngine::SpriteAtlas& atlas) {
    const auto window = scene->GetWindowManager().GetWindow();
    const float scale = scene->GetWindowManager().GetWorldScale();
    const ECSEngine::Point2D worldOrigin(-512.0f, -256.0f);
    // Keep the menu's sky, hills, and ground bands within its one-screen view.
    const ECSEngine::Point2D worldSize(1024.0f, 512.0f);
    const ECSEngine::Point2D cameraPosition = worldOrigin + ECSEngine::Point2D(
        static_cast<float>(window->getSize().x) * 0.5f * scale,
        static_cast<float>(window->getSize().y) * 0.5f * scale);
    DrawSkyBackdrop(scene, atlas, worldOrigin, worldSize, cameraPosition,
                    cameraPosition, cameraPosition);
}

inline void DrawTitleScreen(sf::RenderWindow& window) {
    const float scale = UiScale(window);
    const float centerX = static_cast<float>(window.getSize().x) * 0.5f;
    const float centerY = static_cast<float>(window.getSize().y) * 0.5f;
    const sf::Color outline(11, 35, 52);
    DrawPixelText(window, "GRAVITY SHIFT", centerX, centerY - 116.0f * scale,
                  11.0f * scale, {255, 204, 92}, outline);
    DrawPixelText(window, "ROLL TILT REACH THE FLAG", centerX,
                  centerY - 10.0f * scale, 4.0f * scale, {125, 239, 162}, outline);
    DrawPixelText(window, "PRESS SPACE TO START", centerX,
                  centerY + 146.0f * scale, 5.0f * scale, {255, 126, 112}, outline);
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
        const bool isComplete = isReady && gCompletedCourses[static_cast<std::size_t>(course)];
        FillRect(window, {{x, y}, {cardWidth * scale, cardHeight * scale}},
                 isSelected ? sf::Color(15, 50, 66, 255) : sf::Color(9, 27, 45, 245),
                 isSelected ? sf::Color(130, 241, 229) : sf::Color(37, 68, 88),
                 (isSelected ? 3.0f : 1.0f) * scale);
        DrawPixelText(window, CourseNumber(course), x + cardWidth * scale * 0.5f,
                      y + 17.0f * scale, 7.0f * scale,
                      isReady ? sf::Color(255, 205, 113) : sf::Color(144, 166, 183));
        const std::string availability = !isReady ? "SOON" : (isComplete ? "COMPLETE" : "READY");
        DrawPixelText(window, availability, x + cardWidth * scale * 0.5f,
                      y + 72.0f * scale, 3.0f * scale,
                      isComplete ? sf::Color(255, 205, 113)
                                 : (isReady ? sf::Color(130, 241, 229)
                                            : sf::Color(117, 139, 154)));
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

inline bool AllCoursesCompleted() {
    return std::all_of(gCompletedCourses.begin(), gCompletedCourses.end(),
                       [](bool completed) { return completed; });
}

inline void DrawAllCoursesCompletePrompt(sf::RenderWindow& window) {
    const float scale = UiScale(window);
    const float centerX = static_cast<float>(window.getSize().x) * 0.5f;
    const float centerY = static_cast<float>(window.getSize().y) * 0.5f;
    FillRect(window, {{centerX - 270.0f * scale, centerY + 232.0f * scale},
                      {540.0f * scale, 66.0f * scale}},
             {6, 24, 39, 250}, {130, 241, 229}, 2.0f * scale);
    DrawPixelText(window, "ALL COURSES COMPLETE!", centerX,
                  centerY + 239.0f * scale, 3.0f * scale, {255, 205, 113});
    DrawPixelText(window, "E ENDING   ENTER RETRIES", centerX,
                  centerY + 263.0f * scale, 2.5f * scale, {130, 241, 229});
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
        std::cerr << "Audio asset unavailable for '" << name << "': " << asset << '\n';
        return;
    }
    try {
        sounds.RegisterSound(path, name);
    } catch (const std::exception& exception) {
        std::cerr << "Could not load audio asset for '" << name << "' from "
                  << path << ": " << exception.what() << '\n';
    }
}

inline void RegisterGameplaySounds(const std::shared_ptr<GameSceneView>& scene) {
    auto& sounds = scene->GetSoundManager();
    RegisterSoundIfAvailable(sounds, "midspeed.mp3", "midspeed");
    RegisterSoundIfAvailable(sounds, "fastspeed.mp3", "fastspeed");
    RegisterSoundIfAvailable(sounds, "levelfinish.mp3", "levelfinish");
    RegisterSoundIfAvailable(sounds, "spiringsound.mp3", "spring");
    RegisterSoundIfAvailable(sounds, "sfx_jump-high.ogg", "ricochet");
    if (sounds.HasSound("ricochet")) sounds.SetVolume("ricochet", 55.0f);
}

inline void DrawLevel(GameSceneView& scene, sf::RenderWindow& window, int courseIndex,
                      const CourseGoal& goal, ECSEngine::SpriteID gravityArrowSprite,
                      ECSEngine::Point2D ballPosition, float ballRotation,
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
    const sf::Color hudOutline(11, 35, 52);
    DrawPixelText(window, title, centerX, 34.0f * scale, 4.0f * scale,
                  {255, 204, 92}, hudOutline);
    DrawPixelText(window, "ESC  PAUSE", width - 120.0f * scale,
                  36.0f * scale, 3.0f * scale, {255, 126, 112}, hudOutline);

    // Convert the ball's world position and radius to window coordinates.
    // Implemented with the help of AI.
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
    DrawPixelText(window, "GOAL", goalX, goalY - camera.WorldToWindow(57.0f),
                  2.5f * scale, {255, 226, 94}, hudOutline);

    const auto& arrowRect = sprites.GetTextureRect(gravityArrowSprite);
    sf::Sprite gravityArrow(sprites.GetTexture(), arrowRect);
    gravityArrow.setOrigin({static_cast<float>(arrowRect.size.x) * 0.5f,
                            static_cast<float>(arrowRect.size.y) * 0.5f});
    gravityArrow.setPosition({76.0f * scale, 115.0f * scale});
    const float arrowSize = 58.0f * scale;
    gravityArrow.setScale({arrowSize / static_cast<float>(arrowRect.size.x),
                           arrowSize / static_cast<float>(arrowRect.size.y)});
    gravityArrow.setColor({112, 255, 112});
    // SFML rotates clockwise for positive angles; negate so the down-pointing
    // sprite tilts toward the same direction as the gravity vector.
    gravityArrow.setRotation(sf::degrees(-gravityAngle * 180.0f / 3.14159265358979323846f));
    window.draw(gravityArrow);
    DrawPixelText(window, "GRAVITY", 76.0f * scale,
                  64.0f * scale, 3.0f * scale, {125, 239, 162}, hudOutline);

    DrawPixelText(window, "ARROWS: SLIGHT TILT", centerX,
                  height - 104.0f * scale, 3.0f * scale, {113, 220, 255}, hudOutline);
    DrawPixelText(window, "SPACE + ARROWS: HARD TILT", centerX,
                  height - 70.0f * scale, 2.5f * scale, {255, 169, 111}, hudOutline);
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
inline std::shared_ptr<GameSceneView> MakeEndingScene(GameEngineView* engine);
inline std::shared_ptr<GameSceneView> MakePauseScene(GameEngineView* engine, int courseIndex,
                                                    const CourseMap& course,
                                                    float ballRotation, float gravityAngle,
                                                    ECSEngine::Point2D ballPosition,
                                                    ECSEngine::Point2D cameraPosition,
                                                    float cameraScale);
inline void SyncBallAvatarPreview(GameSceneView* scene, ECSEngine::Point2D ballPosition);

class MainMenuSystem final : public ECSEngine::System<ROLLING_GAME_COMPONENTS> {
public:
    explicit MainMenuSystem(bool showTitle = true) : mShowingTitle(showTitle) {}

    const std::string& GetName() const override {
        static const std::string name("CourseSelectSystem");
        return name;
    }
    ECSEngine::tSystemReturn Run(GameEngineView* engine, GameSceneView* scene) override {
        auto window = scene->GetWindowManager().GetWindow();
        if (!window) return ECSEngine::kContinue;
        auto* input = FindInput(scene);
        if (mShowingTitle) {
            if (input && input->keydown[ECSEngine::Key::Space] &&
                !input->lastKeydown[ECSEngine::Key::Space]) {
                mShowingTitle = false;
            }
            if (mShowingTitle) DrawTitleScreen(*window);
            else DrawCourseSelect(*window, mSelected);
            return ECSEngine::kContinue;
        }
        if (input) {
            const bool endingPressed = input->keydown[ECSEngine::Key::E] &&
                                       !input->lastKeydown[ECSEngine::Key::E];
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
            if (AllCoursesCompleted() && endingPressed)
                engine->AddScene(MakeEndingScene(engine));
            if (up && !input->lastKeydown[ECSEngine::Key::Up]) mSelected = (mSelected + 5) % 10;
            if (down && !input->lastKeydown[ECSEngine::Key::Down]) mSelected = (mSelected + 5) % 10;
            if (left && !input->lastKeydown[ECSEngine::Key::Left]) mSelected = (mSelected + 9) % 10;
            if (right && !input->lastKeydown[ECSEngine::Key::Right]) mSelected = (mSelected + 1) % 10;
            // Launch the map for the selected course.
            // Implemented with the help of AI.
            if (enter && !enterBefore && !endingPressed &&
                mSelected < static_cast<int>(kPlayableCourses.size())) {
                engine->AddScene(MakeLevelScene(engine, mSelected));
            }
        }
        DrawCourseSelect(*window, mSelected);
        if (AllCoursesCompleted()) DrawAllCoursesCompletePrompt(*window);
        return ECSEngine::kContinue;
    }

private:
    int mSelected = 0;
    bool mShowingTitle = true;
};

inline std::shared_ptr<GameSceneView> MakeCourseSelectScene(GameEngineView* engine,
                                                            bool showTitle = true) {
    auto scene = engine->MakeScene();
    auto atlas = RegisterCourseAtlas(scene);
    DrawSkyBackdrop(scene, atlas);
    AddInputEntity(scene);
    auto& systems = scene->GetSystemManager();
    systems.AddSystem(std::make_unique<ECSEngine::SpriteSystem<ROLLING_GAME_COMPONENTS>>());
    systems.AddSystem(std::make_unique<MainMenuSystem>(showTitle));
    return scene;
}

class EndingScreenSystem final : public ECSEngine::System<ROLLING_GAME_COMPONENTS> {
public:
    EndingScreenSystem(ECSEngine::SpriteID idleSprite, ECSEngine::SpriteID springSprite,
                       std::array<ECSEngine::SpriteID, 2> walkSprites)
        : mIdleSprite(idleSprite), mSpringSprite(springSprite),
          mWalkSprites(walkSprites) {}

    const std::string& GetName() const override {
        static const std::string name("EndingScreenSystem");
        return name;
    }

    ECSEngine::tSystemReturn Run(GameEngineView* engine, GameSceneView* scene) override {
        auto window = scene->GetWindowManager().GetWindow();
        if (!window) return ECSEngine::kContinue;

        auto* input = FindInput(scene);
        if (input && (Pressed(input, ECSEngine::Key::Enter) ||
                      Pressed(input, ECSEngine::Key::NumpadEnter) ||
                      Pressed(input, ECSEngine::Key::Escape))) {
            engine->PopScene();
        }

        const float scale = UiScale(*window);
        const auto windowSize = window->getSize();
        const float width = static_cast<float>(windowSize.x);
        const float height = static_cast<float>(windowSize.y);
        const float dt = std::clamp(mClock.restart().asSeconds(), 0.0f, 0.05f);
        const float ballSize = 116.0f * scale;
        const float floorY = height - 116.0f * scale;

        if (!mInitialized) {
            mBallX = (width - ballSize) * 0.5f;
            mBallY = floorY - ballSize;
            mInitialized = true;
        }

        UpdatePlayer(input, dt, width, floorY, ballSize, scale);
        UpdateConfetti(dt, width, height, scale);
        DrawSprings(*window, scene, width, floorY, scale);
        DrawBall(*window, scene, height, ballSize);
        DrawPlayer(*window, scene, scale, ballSize);
        DrawConfetti(*window);
        DrawEndingMessage(*window, scale, width, height);
        return ECSEngine::kContinue;
    }

private:
    struct Particle {
        sf::Vector2f position;
        sf::Vector2f velocity;
        sf::Color color;
        float size = 8.0f;
        float rotation = 0.0f;
        float spin = 0.0f;
        float age = 0.0f;
        float lifetime = 2.0f;
    };

    static bool Pressed(const ECSEngine::InputComponent* input, unsigned int key) {
        return input->keydown[key] && !input->lastKeydown[key];
    }

    void UpdatePlayer(const ECSEngine::InputComponent* input, float dt, float width,
                      float floorY, float ballSize, float scale) {
        const bool left = input && input->keydown[ECSEngine::Key::Left];
        const bool right = input && input->keydown[ECSEngine::Key::Right];
        const float moveSpeed = 390.0f * scale;
        if (left != right) {
            mHorizontalVelocity = right ? moveSpeed : -moveSpeed;
            mFacingLeft = left;
        } else {
            const float drag = 900.0f * scale * dt;
            if (std::abs(mHorizontalVelocity) <= drag) mHorizontalVelocity = 0.0f;
            else mHorizontalVelocity -= std::copysign(drag, mHorizontalVelocity);
        }

        if (input && Pressed(input, ECSEngine::Key::Space)) {
            mVerticalVelocity = -760.0f * scale;
            ActivateSpring(width);
        }

        mBallX += mHorizontalVelocity * dt;
        if (mBallX < 0.0f) {
            mBallX = 0.0f;
            mHorizontalVelocity = std::abs(mHorizontalVelocity);
            mFacingLeft = false;
        } else if (mBallX + ballSize > width) {
            mBallX = std::max(0.0f, width - ballSize);
            mHorizontalVelocity = -std::abs(mHorizontalVelocity);
            mFacingLeft = true;
        }

        mVerticalVelocity += 1500.0f * scale * dt;
        mBallY += mVerticalVelocity * dt;
        mBallRotation += mHorizontalVelocity * dt / std::max(1.0f, ballSize * 0.5f);
        if (mBallY + ballSize >= floorY && mVerticalVelocity > 0.0f) {
            mBallY = floorY - ballSize;
            mVerticalVelocity = -710.0f * scale;
            ActivateSpring(width);
        }

        mSpringPulse = std::max(0.0f, mSpringPulse - dt);
        mAnimationTime += dt;
    }

    void ActivateSpring(float width) {
        const float normalizedX = width > 0.0f ? (mBallX + 58.0f) / width : 0.5f;
        mActiveSpring = std::clamp(static_cast<int>(normalizedX * kSpringCount),
                                   0, kSpringCount - 1);
        mSpringPulse = 0.18f;
    }

    void UpdateConfetti(float dt, float width, float height, float scale) {
        mNextBurst -= dt;
        if (mNextBurst <= 0.0f) {
            SpawnConfettiBurst(width, height, scale);
            std::uniform_real_distribution<float> delay(0.65f, 1.25f);
            mNextBurst = delay(mRandom);
        }
        for (auto& particle : mParticles) {
            particle.age += dt;
            particle.velocity.y += 340.0f * scale * dt;
            particle.position += particle.velocity * dt;
            particle.rotation += particle.spin * dt;
        }
        std::erase_if(mParticles, [](const Particle& particle) {
            return particle.age >= particle.lifetime;
        });
    }

    void SpawnConfettiBurst(float width, float height, float scale) {
        static constexpr std::array colors = {
            sf::Color(255, 88, 116), sf::Color(255, 202, 74),
            sf::Color(73, 218, 190), sf::Color(102, 164, 255),
            sf::Color(192, 126, 255), sf::Color(255, 145, 67)
        };
        std::uniform_real_distribution<float> xPosition(width * 0.12f, width * 0.88f);
        std::uniform_real_distribution<float> yPosition(height * 0.12f, height * 0.52f);
        std::uniform_real_distribution<float> horizontal(-260.0f, 260.0f);
        std::uniform_real_distribution<float> upward(-300.0f, -80.0f);
        std::uniform_real_distribution<float> size(5.0f, 11.0f);
        std::uniform_real_distribution<float> spin(-7.0f, 7.0f);
        std::uniform_int_distribution<std::size_t> colorIndex(0, colors.size() - 1);

        const sf::Vector2f origin(xPosition(mRandom), yPosition(mRandom));
        for (int i = 0; i < 26; ++i) {
            Particle particle;
            particle.position = origin;
            particle.velocity = {horizontal(mRandom) * scale, upward(mRandom) * scale};
            particle.color = colors[colorIndex(mRandom)];
            particle.size = size(mRandom) * scale;
            particle.rotation = horizontal(mRandom) * 0.01f;
            particle.spin = spin(mRandom);
            particle.lifetime = 1.5f + size(mRandom) * 0.07f;
            mParticles.push_back(particle);
        }
    }

    void DrawSprings(sf::RenderWindow& window, GameSceneView* scene,
                    float width, float floorY, float scale) const {
        FillRect(window, {{0.0f, floorY + 8.0f * scale},
                          {width, 22.0f * scale}},
                 {51, 139, 94}, {30, 85, 65}, 2.0f * scale);
        const float spacing = width / static_cast<float>(kSpringCount + 1);
        for (int spring = 0; spring < kSpringCount; ++spring) {
            const float centerX = spacing * static_cast<float>(spring + 1);
            const float pulse = spring == mActiveSpring ? mSpringPulse / 0.18f : 0.0f;
            auto& springSprite = scene->GetSpriteManager().GetSprite(mSpringSprite);
            const auto source = springSprite.getLocalBounds();
            if (source.size.x <= 0.0f || source.size.y <= 0.0f) continue;
            const float springWidth = 64.0f * scale;
            const float springHeight = (64.0f - 14.0f * pulse) * scale;
            springSprite.setOrigin(source.position);
            springSprite.setScale({springWidth / source.size.x,
                                   springHeight / source.size.y});
            springSprite.setPosition({centerX - springWidth * 0.5f,
                                      floorY - springHeight});
            window.draw(springSprite);
        }
    }

    void DrawBall(sf::RenderWindow& window, GameSceneView* scene, float height,
                  float ballSize) const {
        const float radius = ballSize * 0.5f;
        sf::CircleShape ball(radius);
        ball.setPosition({mBallX, mBallY});
        ball.setFillColor(sf::Color::White);
        if (auto* shader = scene->GetShaderManager().GetShader("ball-fill")) {
            shader->setUniform("effectCenter", sf::Glsl::Vec2(
                mBallX + radius, height - mBallY - radius));
            shader->setUniform("ballRadius", radius);
            shader->setUniform("splitAngle", mBallRotation);
            sf::RenderStates states;
            states.shader = shader;
            window.draw(ball, states);
        } else {
            ball.setFillColor({86, 160, 214});
            window.draw(ball);
        }

        sf::CircleShape outline(radius);
        outline.setPosition(ball.getPosition());
        outline.setFillColor(sf::Color::Transparent);
        outline.setOutlineColor({235, 246, 246});
        outline.setOutlineThickness(4.0f);
        window.draw(outline);
    }

    void DrawPlayer(sf::RenderWindow& window, GameSceneView* scene, float scale,
                    float ballSize) const {
        const bool walking = std::abs(mHorizontalVelocity) > 12.0f * scale;
        const std::size_t walkFrame = static_cast<std::size_t>(mAnimationTime / 0.14f) %
                                      mWalkSprites.size();
        const ECSEngine::SpriteID spriteID = walking ? mWalkSprites[walkFrame] : mIdleSprite;
        auto& avatar = scene->GetSpriteManager().GetSprite(spriteID);
        const auto source = avatar.getLocalBounds();
        if (source.size.x <= 0.0f || source.size.y <= 0.0f) return;

        const float avatarWidth = 74.0f * scale;
        const float avatarHeight = 78.0f * scale;
        avatar.setOrigin({source.position.x + source.size.x * 0.5f,
                          source.position.y + source.size.y * 0.5f});
        const float scaleX = avatarWidth / source.size.x;
        const float scaleY = avatarHeight / source.size.y;
        avatar.setScale({mFacingLeft ? -scaleX : scaleX, scaleY});
        avatar.setPosition({mBallX + ballSize * 0.5f,
                            mBallY + ballSize * 0.5f});

        sf::RenderStates states;
        auto* pulse = scene->GetShaderManager().GetShader("pulse");
        if (pulse) {
            pulse->setUniform("time", mAnimationTime);
            states.shader = pulse;
        }
        window.draw(avatar, states);
    }

    void DrawConfetti(sf::RenderWindow& window) const {
        sf::VertexArray pieces(sf::PrimitiveType::Triangles);
        for (const auto& particle : mParticles) {
            sf::Color color = particle.color;
            if (particle.age > particle.lifetime - 0.35f) {
                const float fade = std::clamp(
                    (particle.lifetime - particle.age) / 0.35f, 0.0f, 1.0f);
                color.a = static_cast<std::uint8_t>(255.0f * fade);
            }
            const float half = particle.size * 0.5f;
            const float cosine = std::cos(particle.rotation);
            const float sine = std::sin(particle.rotation);
            const auto corner = [&](float x, float y) {
                return sf::Vector2f(particle.position.x + x * cosine - y * sine,
                                    particle.position.y + x * sine + y * cosine);
            };
            const auto topLeft = corner(-half, -half * 0.55f);
            const auto topRight = corner(half, -half * 0.55f);
            const auto bottomRight = corner(half, half * 0.55f);
            const auto bottomLeft = corner(-half, half * 0.55f);
            const std::size_t first = pieces.getVertexCount();
            pieces.resize(first + 6);
            pieces[first + 0] = {topLeft, color};
            pieces[first + 1] = {topRight, color};
            pieces[first + 2] = {bottomRight, color};
            pieces[first + 3] = {topLeft, color};
            pieces[first + 4] = {bottomRight, color};
            pieces[first + 5] = {bottomLeft, color};
        }
        window.draw(pieces);
    }

    static void DrawEndingMessage(sf::RenderWindow& window, float scale,
                                  float width, float height) {
        const float centerX = width * 0.5f;
        FillRect(window, {{centerX - 350.0f * scale, 28.0f * scale},
                          {700.0f * scale, 154.0f * scale}},
                 {6, 24, 39, 222}, {49, 91, 119}, 2.0f * scale);
        DrawPixelText(window, "THANK YOU FOR PLAYING", centerX,
                      48.0f * scale, 6.0f * scale, {255, 205, 113});
        DrawPixelText(window, "YOU COMPLETED EVERY LEVEL!", centerX,
                      88.0f * scale, 3.5f * scale, {130, 241, 229});
        DrawPixelText(window, "LEFT RIGHT MOVE   SPACE BOUNCE", centerX,
                      height - 73.0f * scale, 2.5f * scale, {240, 246, 255});
        DrawPixelText(window, "ENTER RETURN TO COURSE SELECT", centerX,
                      height - 43.0f * scale, 2.5f * scale, {255, 145, 112});
    }

    static constexpr int kSpringCount = 7;
    ECSEngine::SpriteID mIdleSprite;
    ECSEngine::SpriteID mSpringSprite;
    std::array<ECSEngine::SpriteID, 2> mWalkSprites;
    std::vector<Particle> mParticles;
    std::mt19937 mRandom{0x51A7u};
    sf::Clock mClock;
    float mBallX = 0.0f;
    float mBallY = 0.0f;
    float mHorizontalVelocity = 0.0f;
    float mVerticalVelocity = 0.0f;
    float mBallRotation = 0.0f;
    float mAnimationTime = 0.0f;
    float mNextBurst = 0.2f;
    float mSpringPulse = 0.0f;
    int mActiveSpring = 0;
    bool mFacingLeft = false;
    bool mInitialized = false;
};

inline std::shared_ptr<GameSceneView> MakeEndingScene(GameEngineView* engine) {
    auto scene = engine->MakeScene();
    auto atlas = RegisterCourseAtlas(scene);
    const CourseMap springCourse = LoadCourseMap(AssetPath("course_07.map"));
    const auto& springDefinition = springCourse.dictionary.at('S');
    const auto springSprite = scene->GetSpriteManager().RegisterTexture(
        AssetPath(springDefinition.texture), springDefinition.source);
    RegisterCourseShaders(scene);
    DrawSkyBackdrop(scene, atlas);
    AddInputEntity(scene);
    auto& systems = scene->GetSystemManager();
    systems.AddSystem(std::make_unique<ECSEngine::SpriteSystem<ROLLING_GAME_COMPONENTS>>());
    systems.AddSystem(std::make_unique<EndingScreenSystem>(
        atlas.Get("avatar.idle"), springSprite,
        std::array<ECSEngine::SpriteID, 2>{atlas.Get("avatar.walk_1"),
                                          atlas.Get("avatar.walk_2")}));
    return scene;
}

/// A short, scene-owned confetti burst that starts when the player reaches the
/// course flag. Particle positions and velocities are in world coordinates.
class GoalConfettiSystem final : public ECSEngine::System<ROLLING_GAME_COMPONENTS> {
public:
    explicit GoalConfettiSystem(CourseGoal goal) : mGoal(goal) {}

    const std::string& GetName() const override {
        static const std::string name("GoalConfettiSystem");
        return name;
    }

    ECSEngine::tSystemReturn Run(GameEngineView*, GameSceneView* scene) override {
        const auto ballPosition = CurrentBallLocation(scene);
        // Trigger once at the goal, then advance particles in world space.
        if (!mTriggered && BallOverlapsGoal(ballPosition, mGoal.trigger)) {
            mTriggered = true;
            SpawnBurst();
        }

        // Clamp long frame gaps so returning to the game does not jump
        // particles through the whole celebration at once.
        const float dt = std::clamp(mClock.restart().asSeconds(), 0.0f, 0.05f);
        for (auto& particle : mParticles) {
            if (particle.age >= particle.lifetime) continue;
            particle.age += dt;
            particle.velocity.y += kGravity * dt;
            particle.position += particle.velocity * dt;
            particle.rotation += particle.spin * dt;
        }

        DrawParticles(scene);
        return ECSEngine::kContinue;
    }

private:
    struct Particle {
        ECSEngine::Point2D position;
        ECSEngine::Point2D velocity;
        sf::Color color;
        float width = 12.0f;
        float height = 6.0f;
        float rotation = 0.0f;
        float spin = 0.0f;
        float age = 0.0f;
        float lifetime = 2.4f;
    };

    void SpawnBurst() {
        static constexpr std::array colors = {
            sf::Color(255, 88, 116), sf::Color(255, 202, 74),
            sf::Color(73, 218, 190), sf::Color(102, 164, 255),
            sf::Color(192, 126, 255), sf::Color(255, 145, 67)
        };
        std::uniform_real_distribution<float> horizontal(-300.0f, 300.0f);
        std::uniform_real_distribution<float> upward(-430.0f, -150.0f);
        std::uniform_real_distribution<float> width(9.0f, 17.0f);
        std::uniform_real_distribution<float> height(4.0f, 8.0f);
        std::uniform_real_distribution<float> spin(-9.0f, 9.0f);
        std::uniform_int_distribution<std::size_t> colorIndex(0, colors.size() - 1);

        mParticles.reserve(kParticleCount);
        for (std::size_t i = 0; i < kParticleCount; ++i) {
            Particle particle;
            particle.position = mGoal.center + ECSEngine::Point2D(0.0f, -28.0f);
            particle.velocity = {horizontal(mRandom), upward(mRandom)};
            particle.color = colors[colorIndex(mRandom)];
            particle.width = width(mRandom);
            particle.height = height(mRandom);
            particle.rotation = horizontal(mRandom) * 0.01f;
            particle.spin = spin(mRandom);
            particle.lifetime = 1.9f + width(mRandom) * 0.035f;
            mParticles.push_back(particle);
        }
    }

    void DrawParticles(GameSceneView* scene) const {
        auto window = scene->GetWindowManager().GetWindow();
        if (!window || !mTriggered) return;

        sf::VertexArray ribbons(sf::PrimitiveType::Triangles);
        const auto& camera = scene->GetWindowManager();
        for (const auto& particle : mParticles) {
            if (particle.age >= particle.lifetime) continue;

            sf::Color color = particle.color;
            const float fadeStart = particle.lifetime - 0.45f;
            if (particle.age > fadeStart) {
                const float fade = std::clamp(
                    (particle.lifetime - particle.age) / 0.45f, 0.0f, 1.0f);
                color.a = static_cast<std::uint8_t>(255.0f * fade);
            }

            const auto center = camera.WorldToWindow(particle.position);
            const float halfWidth = camera.WorldToWindow(particle.width) * 0.5f;
            const float halfHeight = camera.WorldToWindow(particle.height) * 0.5f;
            const float cosine = std::cos(particle.rotation);
            const float sine = std::sin(particle.rotation);
            const auto corner = [&](float x, float y) {
                return sf::Vector2f(center.x + x * cosine - y * sine,
                                    center.y + x * sine + y * cosine);
            };
            const auto topLeft = corner(-halfWidth, -halfHeight);
            const auto topRight = corner(halfWidth, -halfHeight);
            const auto bottomRight = corner(halfWidth, halfHeight);
            const auto bottomLeft = corner(-halfWidth, halfHeight);
            const std::size_t start = ribbons.getVertexCount();
            ribbons.resize(start + 6);
            ribbons[start + 0] = {topLeft, color};
            ribbons[start + 1] = {topRight, color};
            ribbons[start + 2] = {bottomRight, color};
            ribbons[start + 3] = {topLeft, color};
            ribbons[start + 4] = {bottomRight, color};
            ribbons[start + 5] = {bottomLeft, color};
        }
        window->draw(ribbons);
    }

    static constexpr std::size_t kParticleCount = 72;
    static constexpr float kGravity = 720.0f;
    CourseGoal mGoal;
    std::vector<Particle> mParticles;
    std::mt19937 mRandom{0xC0FFEEu};
    sf::Clock mClock;
    bool mTriggered = false;
};

class CourseSystem final : public ECSEngine::System<ROLLING_GAME_COMPONENTS> {
public:
    CourseSystem(int courseIndex, CourseMap course, CourseGoal goal,
                 ECSEngine::SpriteID gravityArrowSprite)
        : mCourseIndex(courseIndex), mCourse(std::move(course)), mGoal(goal),
          mGravityArrowSprite(gravityArrowSprite) {}

    const std::string& GetName() const override {
        static const std::string name("CourseSystem");
        return name;
    }
    ECSEngine::tSystemReturn Run(GameEngineView* engine, GameSceneView* scene) override {
        const float ballRotation = CurrentBallRotation(scene);
        const auto ballPosition = CurrentBallLocation(scene);
        const float gravityAngle = CurrentGravityAngle(scene);
        if (!mFinished && BallOverlapsGoal(ballPosition, mGoal.trigger)) {
            // Lock completion once so the sound, marker, and celebratory timer
            // are initialized exactly once while confetti continues to draw.
            mFinished = true;
            gCompletedCourses[static_cast<std::size_t>(mCourseIndex)] = true;
            mCompletionClock.restart();
            if (scene->GetSoundManager().HasSound("levelfinish")) {
                mCompletionDuration = scene->GetSoundManager()
                    .GetSound("levelfinish").getBuffer().getDuration().asSeconds();
                scene->GetSoundManager().PlaySound("levelfinish");
            }
            auto& entities = scene->GetEntityManager();
            for (auto it = entities.begin(); it != entities.end(); ++it) {
                if (!it->IsValid() || it->GetName() != "player") continue;
                const auto id = it->GetID();
                if (entities.HasComponent<ECSEngine::MovementComponent>(id))
                    entities.GetComponent<ECSEngine::MovementComponent>(id).velocity = {};
            }
        }
        if (!mFinished) if (auto* input = FindInput(scene)) {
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
        if (window) DrawLevel(*scene, *window, mCourseIndex, mGoal, mGravityArrowSprite,
                              ballPosition, ballRotation,
                              mClock.getElapsedTime().asSeconds(), gravityAngle);
        if (window && mFinished)
            DrawPixelText(*window, "COURSE COMPLETE!", static_cast<float>(window->getSize().x) * 0.5f,
                          static_cast<float>(window->getSize().y) * 0.5f - 82.0f * UiScale(*window),
                          6.0f * UiScale(*window), {255, 204, 92}, {11, 35, 52});
        if (mFinished) {
            const float elapsed = mCompletionClock.getElapsedTime().asSeconds();
            constexpr float celebrationMinimum = 2.6f;
            bool fanfareFinished = elapsed >=
                std::max({1.25f, mCompletionDuration, celebrationMinimum});
            if (scene->GetSoundManager().HasSound("levelfinish") && elapsed >= 0.25f) {
                fanfareFinished = elapsed >= celebrationMinimum &&
                    scene->GetSoundManager().GetSound("levelfinish").getStatus() ==
                        sf::SoundSource::Status::Stopped;
            }
            if (fanfareFinished) engine->PopScene();
        }
        return ECSEngine::kContinue;
    }

private:
    sf::Clock mClock;
    int mCourseIndex;
    CourseMap mCourse;
    CourseGoal mGoal;
    ECSEngine::SpriteID mGravityArrowSprite;
    sf::Clock mCompletionClock;
    float mCompletionDuration = 0.0f;
    bool mFinished = false;
};

class PauseMenuSystem final : public ECSEngine::System<ROLLING_GAME_COMPONENTS> {
public:
    PauseMenuSystem(int courseIndex, float ballRotation, float gravityAngle,
                    ECSEngine::Point2D ballPosition, CourseGoal goal,
                    ECSEngine::SpriteID gravityArrowSprite)
        : mCourseIndex(courseIndex), mBallRotation(ballRotation), mGravityAngle(gravityAngle),
          mBallPosition(ballPosition), mGoal(goal), mGravityArrowSprite(gravityArrowSprite) {}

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
                    // Remove pause and old level, then queue a fresh level.
                    // Implemented with the help of AI.
                    engine->PopScene();
                    engine->PopScene();
                    engine->AddScene(MakeLevelScene(engine, mCourseIndex));
                } else {
                    // Remove both overlays to reveal course selection below.
                    engine->PopScene();
                    engine->PopScene();
                }
            }
        }
        auto window = scene->GetWindowManager().GetWindow();
        if (window) {
            DrawLevel(*scene, *window, mCourseIndex, mGoal, mGravityArrowSprite,
                      mBallPosition, mBallRotation,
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
    ECSEngine::SpriteID mGravityArrowSprite;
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
    avatar.idleTextureID = idle;
    avatar.bounds = ECSEngine::Rect(0.0f, 0.0f, 82.0f, 82.0f);
    avatar.layer = 3;
    avatar.shaderName = "pulse";
    avatar.animationFrames = {walk, walkAlt};
    avatar.framesPerAnimationFrame = 8;
    avatar.animationEnabled = false;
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
        ECSEngine::Point2D ballVelocity;
        bool foundBall = false;
        for (auto it = entities.begin(); it != entities.end(); ++it) {
            if (!it->IsValid() || it->GetName() != "player") continue;
            const auto id = it->GetID();
            if (!entities.HasComponent<ECSEngine::LocationComponent>(id)) continue;
            ballPosition = entities.GetComponent<ECSEngine::LocationComponent>(id).loc;
            if (entities.HasComponent<ECSEngine::MovementComponent>(id))
                ballVelocity = entities.GetComponent<ECSEngine::MovementComponent>(id).velocity;
            foundBall = true;
            break;
        }
        if (foundBall) {
            SyncBallAvatarPreview(scene, ballPosition);
            UpdateAvatarAnimation(scene, ballVelocity);
        } else {
            UpdateAvatarAnimation(scene, {});
        }
        return ECSEngine::kContinue;
    }

private:
    static void UpdateAvatarAnimation(GameSceneView* scene, ECSEngine::Point2D velocity) {
        auto& entities = scene->GetEntityManager();
        for (auto it = entities.begin(); it != entities.end(); ++it) {
            if (!it->IsValid() || it->GetName() != "BallAvatarPreview") continue;
            const auto id = it->GetID();
            if (!entities.HasComponent<ECSEngine::SpriteComponent>(id)) return;
            auto& avatar = entities.GetComponent<ECSEngine::SpriteComponent>(id);
            constexpr float movementThreshold = 0.75f;
            const float horizontalSpeed = std::abs(velocity.x);
            const bool moving = horizontalSpeed > movementThreshold;
            if (horizontalSpeed > 0.05f) avatar.flipX = velocity.x < 0.0f;
            if (!moving) {
                avatar.animationEnabled = false;
                avatar.animationFrameIndex = 0;
                avatar.animationTicks = 0;
                avatar.textureID = avatar.idleTextureID;
            } else if (!avatar.animationEnabled) {
                avatar.animationEnabled = true;
                avatar.animationFrameIndex = 0;
                avatar.animationTicks = 0;
                if (!avatar.animationFrames.empty())
                    avatar.textureID = avatar.animationFrames.front();
            }
            if (moving) {
                constexpr float maxAnimatedSpeed = 8.0f;
                constexpr float slowFrameDelay = 12.0f;
                constexpr float fastFrameDelay = 3.0f;
                const float speedRatio = std::clamp(
                    (horizontalSpeed - movementThreshold) /
                        (maxAnimatedSpeed - movementThreshold),
                    0.0f, 1.0f);
                avatar.framesPerAnimationFrame = static_cast<unsigned int>(
                    std::lround(slowFrameDelay -
                                speedRatio * (slowFrameDelay - fastFrameDelay)));
            }
            return;
        }
    }
};

inline std::shared_ptr<GameSceneView> MakeLevelScene(GameEngineView* engine, int courseIndex) {
    auto course = LoadCourseMap(AssetPath(kPlayableCourses.at(courseIndex).mapFile));
    const bool hasSprings = std::any_of(course.terrain.begin(), course.terrain.end(),
        [](const CourseTile& tile) { return tile.symbol == 'S'; });
    // Keep every course at the same 1:1 zoom so the pixel art stays crisp and
    // the player sees a consistent amount of the level.
    constexpr float cameraScale = 1.0f;
    constexpr bool clampCameraToCourse = true;
    // Keep the ball aligned with the bottom of the player marker's sprite.
    // Implemented with the help of AI.
    const auto start = course.playerMarker + ECSEngine::Point2D(
        0.0f, course.dictionary.at('P').source.height - 2.0f * kBallRadius);
    auto scene = engine->MakeScene();
    auto atlas = RegisterCourseAtlas(scene);
    RegisterCourseShaders(scene);
    RegisterGameplaySounds(scene);
    const auto player = AddGravityInputEntity(scene, start);
    AddCourseCamera(scene, player, course, cameraScale, clampCameraToCourse);

    const ECSEngine::Point2D mapSize(
        static_cast<float>(course.columns) * course.tileSize.x,
        static_cast<float>(course.rows) * course.tileSize.y);
    const ECSEngine::Point2D cameraPosition = scene->GetWindowManager().GetWorldCenter();
    // Cover the whole course so the parallax backdrop stays filled while the
    // camera scrolls horizontally.
    const ECSEngine::Point2D cameraMin = course.origin;
    const ECSEngine::Point2D cameraMax = course.origin + mapSize;
    DrawSkyBackdrop(scene, atlas, course.origin, mapSize, cameraPosition,
                    cameraMin, cameraMax);
    AddCourseTerrain(*scene, course, true);
    const auto goal = RegisterCourseGoal(*scene, course);
    auto& systems = scene->GetSystemManager();
    systems.AddSystem(std::make_unique<ECSEngine::CollisionLateSystem<ROLLING_GAME_COMPONENTS>>());
    systems.AddSystem(std::make_unique<ECSEngine::GravityControlSystem<ROLLING_GAME_COMPONENTS>>());
    systems.AddSystem(std::make_unique<ECSEngine::GravitySystem<ROLLING_GAME_COMPONENTS>>());
    systems.AddSystem(std::make_unique<ECSEngine::MovementSystem<ROLLING_GAME_COMPONENTS>>());
    systems.AddSystem(std::make_unique<ECSEngine::CollisionSystem<ROLLING_GAME_COMPONENTS>>());
    if (hasSprings) {
        systems.AddSystem(std::make_unique<SpringSystem>(atlas.Get("terrain.spring_active")));
    }
    systems.AddSystem(std::make_unique<ECSEngine::OutOfBoundsSystem<ROLLING_GAME_COMPONENTS>>(
        course.bottom + kRespawnMargin));
    systems.AddSystem(std::make_unique<BallAvatarFollowSystem>());
    systems.AddSystem(std::make_unique<ECSEngine::CameraSystem<ROLLING_GAME_COMPONENTS>>());
    systems.AddSystem(std::make_unique<ECSEngine::SpriteSystem<ROLLING_GAME_COMPONENTS>>());
    systems.AddSystem(std::make_unique<GoalConfettiSystem>(goal));
    systems.AddSystem(std::make_unique<CourseSystem>(
        courseIndex, std::move(course), goal, atlas.Get("control.gravity_arrow")));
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
    scene->GetWindowManager().SetWorldScale(cameraScale);
    scene->GetWindowManager().SetWorldCenter(cameraPosition);
    DrawSkyBackdrop(scene, atlas, course.origin,
                    {static_cast<float>(course.columns) * course.tileSize.x,
                     static_cast<float>(course.rows) * course.tileSize.y},
                    cameraPosition, cameraPosition, cameraPosition);
    // Freeze the paused frame at the same camera position as gameplay.
    RegisterCourseShaders(scene);
    AddCourseTerrain(*scene, course, false);
    const auto goal = RegisterCourseGoal(*scene, course);
    AddInputEntity(scene);
    scene->GetSystemManager().AddSystem(std::make_unique<BallAvatarFollowSystem>());
    scene->GetSystemManager().AddSystem(std::make_unique<ECSEngine::SpriteSystem<ROLLING_GAME_COMPONENTS>>());
    scene->GetSystemManager().AddSystem(std::make_unique<PauseMenuSystem>(
        courseIndex, ballRotation, gravityAngle, ballPosition, goal,
        atlas.Get("control.gravity_arrow")));
    AddBallAvatarPreview(scene, atlas, ballPosition);
    return scene;
}

} // namespace RollingGame
