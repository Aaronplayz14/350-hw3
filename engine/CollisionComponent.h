#pragma once

#include <algorithm>
#include <array>
#include <cstdint>

#include "MathUtil.h"

namespace ECSEngine {

enum class CollisionShape { Rectangle, Circle, Triangle, Trapezoid };

/// @brief Contact flags from the latest collision pass, static/damage tags,
/// and collision bounds. collisionBox is entity-relative; previousCollisionBox
/// is saved in world coordinates before movement. resting is a star status,
/// not a request to skip gravity or freeze the entity permanently.
struct CollisionComponent {
    std::uint8_t staticEntity : 1;
    std::uint8_t doesDamage : 1;
    std::uint8_t onGround : 1;
    std::uint8_t onCeiling : 1;
    std::uint8_t onLeftWall : 1;
    std::uint8_t onRightWall : 1;
    std::uint8_t resting : 1;   // Fully settled after floor collision resolution
    std::uint8_t preserveHorizontalVelocity : 1 = 0;
    Rect collisionBox;          // The bounding box for collision detection
    Rect previousCollisionBox;  // The previous bounding box for collision detection
    CollisionShape shape = CollisionShape::Rectangle;
    float circleRadius = 0.0f;
    std::array<Point2D, 4> polygonVertices{}; // Entity-relative vertices in perimeter order
};

inline CollisionComponent MakeTriangleCollision(const Rect& bounds,
                                                const std::array<Point2D, 3>& vertices,
                                                bool doesDamage = false) {
    CollisionComponent collision{};
    collision.staticEntity = 1;
    collision.doesDamage = doesDamage;
    collision.shape = CollisionShape::Triangle;
    collision.collisionBox = bounds;
    collision.previousCollisionBox = bounds;
    std::copy(vertices.begin(), vertices.end(), collision.polygonVertices.begin());
    return collision;
}

//-----------------------------------------------------------------------
/**
 * @brief Builds a triangular or trapezoidal collider from a tile's slope endpoints.
 *
 * Implemented with the help of AI.
 */
//-----------------------------------------------------------------------
inline CollisionComponent MakeSlopeCollision(float width, float height,
                                             float leftTopFraction, float rightTopFraction) {
    const Point2D upperLeft(0.0f, leftTopFraction * height);
    const Point2D upperRight(width, rightTopFraction * height);
    const Point2D lowerLeft(0.0f, height);
    const Point2D lowerRight(width, height);
    const float top = std::min(upperLeft.y, upperRight.y);
    const Rect bounds(0.0f, top, width, height - top);

    if (leftTopFraction == 1.0f)
        return MakeTriangleCollision(bounds, {upperLeft, upperRight, lowerRight});
    if (rightTopFraction == 1.0f)
        return MakeTriangleCollision(bounds, {upperLeft, upperRight, lowerLeft});

    CollisionComponent collision{};
    collision.staticEntity = 1;
    collision.shape = CollisionShape::Trapezoid;
    collision.collisionBox = bounds;
    collision.previousCollisionBox = bounds;
    collision.polygonVertices = {upperLeft, upperRight, lowerRight, lowerLeft};
    return collision;
}

//-----------------------------------------------------------------------
/**
 * @brief Builds static map collision data from the tile symbol and local bounds.
 *
 * The six slope symbols follow the atlas silhouettes, with surface endpoints
 * at the top, middle, or bottom of the left and right tile edges.
 * Lowercase x is the spike/saw hazard in world.map. Its supplied rectangle
 * overhangs the sprite by one pixel on both sides; clip it to the tile so a
 * player sliding beside the neighboring wall cannot touch invisible edges.
 * Spike/saw x and uppercase X tiles deal damage and respawn the player on
 * contact. Spring tiles (S) preserve the ball's horizontal velocity. Other
 * solids use their dictionary bounds unchanged.
 *
 * @param symbol Map dictionary character.
 * @param bounds Entity-relative dictionary hitbox.
 * @param tileWidth Width of the tile's drawn sprite in world units.
 * @param tileHeight Height of the tile's drawn sprite in world units.
 * @return Static collision data; the snapshot pass initializes previous world bounds.
 */
//-----------------------------------------------------------------------
inline CollisionComponent MakeMapCollision(char symbol, const Rect& bounds,
                                           float tileWidth, float tileHeight) {
    switch (symbol) {
        case '/':  return MakeSlopeCollision(tileWidth, tileHeight, 1.0f, 0.0f);
        case '\\': return MakeSlopeCollision(tileWidth, tileHeight, 0.0f, 1.0f);
        case '<':  return MakeSlopeCollision(tileWidth, tileHeight, 1.0f, 0.5f);
        case '>':  return MakeSlopeCollision(tileWidth, tileHeight, 0.5f, 1.0f);
        case '{':  return MakeSlopeCollision(tileWidth, tileHeight, 0.5f, 0.0f);
        case '}':  return MakeSlopeCollision(tileWidth, tileHeight, 0.0f, 0.5f);
    }

    CollisionComponent collision{};
    collision.staticEntity = 1;
    collision.doesDamage = symbol == 'x' || symbol == 'X';
    collision.preserveHorizontalVelocity = symbol == 'S';
    collision.collisionBox = bounds;
    if (symbol == 'x') {
        const float left = std::clamp(bounds.topLeft.x, 0.0F, tileWidth);
        const float top = std::clamp(bounds.topLeft.y, 0.0F, tileHeight);
        const float right = std::clamp(bounds.topLeft.x + bounds.width, left, tileWidth);
        const float bottom = std::clamp(bounds.topLeft.y + bounds.height, top, tileHeight);
        collision.collisionBox = Rect(left, top, right - left, bottom - top);
    }
    collision.previousCollisionBox = collision.collisionBox;
    return collision;
}

inline CollisionComponent MakeCircleCollision(float radius, bool isStatic = true,
                                              bool doesDamage = false) {
    CollisionComponent collision{};
    collision.staticEntity = isStatic;
    collision.doesDamage = doesDamage;
    collision.shape = CollisionShape::Circle;
    collision.circleRadius = radius;
    collision.collisionBox = Rect(0.0f, 0.0f, radius * 2.0f, radius * 2.0f);
    collision.previousCollisionBox = collision.collisionBox;
    return collision;
}

}  // namespace ECSEngine
