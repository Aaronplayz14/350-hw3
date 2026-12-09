#pragma once

#include "SystemComponents.h"

#include "Scene.h"
#include "PhysicsComponent.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <string>
#include <utility>
#include <vector>

#include "ECSEngine.h"

namespace ECSEngine {

/**
 * @brief Resolves static/dynamic and star/player collisions.
 *
 * The system uses bounds saved before movement to identify the face crossed,
 * rather than relying only on the smallest overlap after movement. Players
 * stop at solid tiles, respawn at damaging tiles, and collect stars. Stars
 * bounce from static tiles and other stars while losing speed.
 */
template <typename... Components>
class CollisionSystem : public System<Components...> {
public:
    const std::string& GetName() const override {
        static const std::string name("CollisionSystem");
        return name;
    }

    //-------------------------------------------------------------------
    /**
     * @brief Resolves overlaps and publishes this frame's contact flags.
     * Defers collected-star removal until pair traversal has finished.
     *
     * @param engine Borrowed managers, valid throughout this call.
     * @return kContinue after updating contacts, sounds, score, and entities.
     */
    //-------------------------------------------------------------------
    tSystemReturn Run(EngineView<Components...>* engine, SceneView<Components...>* scene) override {
        EntityManager<Components...>& entities = scene->GetEntityManager();
        const std::size_t entityCount = entities.GetEntityCount();

        // InputSystem consumes the preceding frame's flags. Clear them only
        // after it has run, while preserving ground state for landing audio.
        std::vector<PreviousFlags> previousFlags(entityCount);
        std::vector<std::uint8_t> pendingStarRemoval(entityCount, 0);
        for (EntityID id = 0; id < entityCount; ++id) {
            if (!IsCollidable(entities, id)) {
                continue;
            }
            CollisionComponent& collision =
                entities.template GetComponent<CollisionComponent>(id);
            previousFlags[id] = PreviousFlags{collision.onGround, collision.onCeiling,
                                              collision.onLeftWall, collision.onRightWall};
            collision.onGround = 0;
            collision.onCeiling = 0;
            collision.onLeftWall = 0;
            collision.onRightWall = 0;
            collision.resting = 0;
        }

        for (EntityID first = 0; first < entityCount; ++first) {
            if (!IsCollidable(entities, first) || pendingStarRemoval[first]) {
                continue;
            }

            for (EntityID second = first + 1; second < entityCount; ++second) {
                if (!IsCollidable(entities, second) || pendingStarRemoval[second]) {
                    continue;
                }

                // Rebuild bounds for each pair because an earlier resolution
                // may already have moved either dynamic entity.
                Rect overlap = WorldBounds(entities, first);
                overlap &= WorldBounds(entities, second);
                if (std::isnan(overlap.width)) {
                    continue;
                }

                CollisionComponent& firstCollision =
                    entities.template GetComponent<CollisionComponent>(first);
                CollisionComponent& secondCollision =
                    entities.template GetComponent<CollisionComponent>(second);

                if (firstCollision.staticEntity != secondCollision.staticEntity) {
                    const EntityID dynamicID = firstCollision.staticEntity ? second : first;
                    const EntityID staticID = firstCollision.staticEntity ? first : second;

                    // Spawner tiles are solid level geometry for the player,
                    // but stars must fall through their source tile instead
                    // of bouncing and becoming parked on top of it.
                    const Entity* dynamicEntity = entities.GetEntity(dynamicID);
                    if (dynamicEntity != nullptr && dynamicEntity->GetName() == "star" &&
                        entities.template HasComponent<SpawnComponent>(staticID)) {
                        continue;
                    }
                    ResolveStaticDynamic(engine, entities, dynamicID, staticID, overlap,
                                         previousFlags[dynamicID]);
                } else if (!firstCollision.staticEntity) {
                    ResolveDynamicPair(engine, entities, first, second, overlap,
                                       pendingStarRemoval);
                }
            }
        }

        // Defer removals until all entity ids have been examined.
        for (EntityID id = 0; id < entityCount; ++id) {
            if (pendingStarRemoval[id] && entities.IsValid(id)) {
                entities.RemoveEntity(id);
            }
        }
        RefreshPlayerWallContacts(entities);
        return kContinue;
    }

private:
    struct PreviousFlags {
        std::uint8_t onGround = 0;
        std::uint8_t onCeiling = 0;
        std::uint8_t onLeftWall = 0;
        std::uint8_t onRightWall = 0;
    };

    // Stars lose much more energy than the player on every hit. Ground hits
    // are damped hardest so a star settles instead of bouncing around forever.
    static constexpr float kStarWallBounce = 0.5F;
    static constexpr float kStarGroundBounce = 0.28F;
    static constexpr float kStarCeilingBounce = 0.4F;
    static constexpr float kStarGroundFriction = 0.78F;
    static constexpr float kStarStarDamping = 0.7F;
    static constexpr float kStarRestVerticalSpeed = 1.2F;
    static constexpr float kStarRestHorizontalSpeed = 1.0F;
    static constexpr float kMinStarSpeed = 0.1F;
    static constexpr float kSideEpsilon = 0.01F;
    static constexpr int kShakeFrames = 14;
    static constexpr float kMaxShakeMagnitude = 4.0F;

    enum class CollisionSide { Left, Right, Top, Bottom };

    static bool IsCollidable(const EntityManager<Components...>& entities, EntityID id) {
        return entities.IsValid(id) &&
               entities.template HasComponent<CollisionComponent>(id) &&
               entities.template HasComponent<LocationComponent>(id);
    }

    static Rect WorldBounds(const EntityManager<Components...>& entities, EntityID id) {
        const CollisionComponent& collision =
            entities.template GetComponent<CollisionComponent>(id);
        const LocationComponent& location =
            entities.template GetComponent<LocationComponent>(id);
        return collision.collisionBox + location.loc;
    }

    //-------------------------------------------------------------------
    /**
     * @brief Rebuilds player wall flags from actual contacts after separation.
     *
     * Snapping to a wall removes all penetration. Input then stops pushing
     * horizontally, so overlap tests alone would lose contact on the next
     * frame. Recognize touching faces with positive vertical overlap, without
     * moving the player or treating floor edges and damage tiles as walls.
     *
     * @param entities Borrowed collision/location storage after pair resolution.
     */
    //-------------------------------------------------------------------
    static void RefreshPlayerWallContacts(EntityManager<Components...>& entities) {
        for (EntityID id = 0; id < entities.GetEntityCount(); ++id) {
            if (!IsCollidable(entities, id) || entities.GetEntity(id)->GetName() != "player") {
                continue;
            }
            CollisionComponent& playerCollision =
                entities.template GetComponent<CollisionComponent>(id);
            // The ball's contacts already come from the actual surface normals.
            const bool usesBallPhysics = playerCollision.shape == CollisionShape::Circle &&
                entities.template HasComponent<PhysicsComponent>(id);
            if (playerCollision.staticEntity || usesBallPhysics) continue;
            playerCollision.onLeftWall = 0;
            playerCollision.onRightWall = 0;
            const Rect playerBounds = WorldBounds(entities, id);
            for (EntityID tile = 0; tile < entities.GetEntityCount(); ++tile) {
                if (!IsCollidable(entities, tile)) continue;
                const CollisionComponent& tileCollision =
                    entities.template GetComponent<CollisionComponent>(tile);
                if (!tileCollision.staticEntity || tileCollision.doesDamage) continue;
                const Rect tileBounds = WorldBounds(entities, tile);
                const float verticalOverlap =
                    std::min(playerBounds.topLeft.y + playerBounds.height,
                             tileBounds.topLeft.y + tileBounds.height) -
                    std::max(playerBounds.topLeft.y, tileBounds.topLeft.y);
                if (verticalOverlap <= kSideEpsilon) continue;
                if (std::fabs(playerBounds.topLeft.x + playerBounds.width -
                              tileBounds.topLeft.x) <= kSideEpsilon) {
                    playerCollision.onRightWall = 1;
                }
                if (std::fabs(playerBounds.topLeft.x -
                              (tileBounds.topLeft.x + tileBounds.width)) <= kSideEpsilon) {
                    playerCollision.onLeftWall = 1;
                }
            }
        }
    }

    //-------------------------------------------------------------------
    /**
     * @brief Chooses a collision face from saved world bounds and crossing times.
     * Preserves established surface contact across tile seams and uses
     * least penetration when the entity already overlaps the tile.
     *
     * @param dynamicCollision Contains the previous world-space collision box.
     * @return Side of the static box used to separate the dynamic entity.
     */
    //-------------------------------------------------------------------
    static CollisionSide DetermineSide(const CollisionComponent& dynamicCollision,
                                       const Rect& dynamicBounds, const Rect& staticBounds,
                                       const Rect& overlap, const PreviousFlags& previousFlags) {
        const Rect& previousBounds = dynamicCollision.previousCollisionBox;
        const float deltaX = dynamicBounds.topLeft.x - previousBounds.topLeft.x;
        const float deltaY = dynamicBounds.topLeft.y - previousBounds.topLeft.y;
        // Gravity deliberately probes into the floor each frame. At a seam,
        // that probe must not turn an adjacent coplanar floor into a wall.
        if (previousFlags.onGround && deltaY >= 0.0F &&
            std::fabs(previousBounds.topLeft.y + previousBounds.height -
                      staticBounds.topLeft.y) <= kSideEpsilon) {
            return CollisionSide::Top;
        }
        if (previousFlags.onCeiling && deltaY <= 0.0F &&
            std::fabs(previousBounds.topLeft.y -
                      (staticBounds.topLeft.y + staticBounds.height)) <= kSideEpsilon) {
            return CollisionSide::Bottom;
        }
        // Input may keep pressing into a contacted wall while the player
        // slides or jumps. Crossing a coplanar wall tile's vertical boundary
        // must not turn that wall into a floor or ceiling.
        if (previousFlags.onRightWall && deltaX >= 0.0F &&
            std::fabs(previousBounds.topLeft.x + previousBounds.width -
                      staticBounds.topLeft.x) <= kSideEpsilon) {
            return CollisionSide::Left;
        }
        if (previousFlags.onLeftWall && deltaX <= 0.0F &&
            std::fabs(previousBounds.topLeft.x -
                      (staticBounds.topLeft.x + staticBounds.width)) <= kSideEpsilon) {
            return CollisionSide::Right;
        }
        float firstContact = -1.0F;
        CollisionSide enteredSide = CollisionSide::Top;

        // A diagonal collision starts only when BOTH axis intervals overlap.
        // Select the later entry time. The earlier boundary can be crossed
        // while the entity is still above/beside the tile and is not a hit.
        const auto consider = [&firstContact, &enteredSide](float time, CollisionSide side) {
            if (time >= -kSideEpsilon && time <= 1.0F + kSideEpsilon && time > firstContact) {
                firstContact = std::max(0.0F, time);
                enteredSide = side;
            }
        };
        if (deltaX > kSideEpsilon &&
            previousBounds.topLeft.x + previousBounds.width <=
                staticBounds.topLeft.x + kSideEpsilon) {
            consider((staticBounds.topLeft.x -
                      (previousBounds.topLeft.x + previousBounds.width)) / deltaX,
                     CollisionSide::Left);
        }
        if (deltaX < -kSideEpsilon &&
            previousBounds.topLeft.x >=
                staticBounds.topLeft.x + staticBounds.width - kSideEpsilon) {
            consider((staticBounds.topLeft.x + staticBounds.width - previousBounds.topLeft.x) /
                         deltaX,
                     CollisionSide::Right);
        }
        if (deltaY > kSideEpsilon &&
            previousBounds.topLeft.y + previousBounds.height <=
                staticBounds.topLeft.y + kSideEpsilon) {
            consider((staticBounds.topLeft.y -
                      (previousBounds.topLeft.y + previousBounds.height)) / deltaY,
                     CollisionSide::Top);
        }
        if (deltaY < -kSideEpsilon &&
            previousBounds.topLeft.y >=
                staticBounds.topLeft.y + staticBounds.height - kSideEpsilon) {
            consider((staticBounds.topLeft.y + staticBounds.height - previousBounds.topLeft.y) /
                         deltaY,
                     CollisionSide::Bottom);
        }
        if (firstContact >= 0.0F) {
            return enteredSide;
        }

        // Teleported/spawned entities can start inside a tile. Use the least
        // penetration and the current centre as a deterministic fallback.
        if (overlap.width < overlap.height) {
            const float dynamicCenter = dynamicBounds.topLeft.x + dynamicBounds.width * 0.5F;
            const float staticCenter = staticBounds.topLeft.x + staticBounds.width * 0.5F;
            return dynamicCenter < staticCenter ? CollisionSide::Left : CollisionSide::Right;
        }
        const float dynamicCenter = dynamicBounds.topLeft.y + dynamicBounds.height * 0.5F;
        const float staticCenter = staticBounds.topLeft.y + staticBounds.height * 0.5F;
        return dynamicCenter < staticCenter ? CollisionSide::Top : CollisionSide::Bottom;
    }

    //-------------------------------------------------------------------
    /**
     * @brief Separates a moving entity from a static tile and updates contact state.
     * Handles damage respawning, landing audio, star settling, and impact shake.
     *
     * @param overlap Positive intersection of the current world boxes.
     * @param previousFlags Last frame's contacts, used for event detection.
     */
    //-------------------------------------------------------------------
    static void ResolveStaticDynamic(EngineView<Components...>* engine,
                                     EntityManager<Components...>& entities,
                                     EntityID dynamicID, EntityID staticID,
                                     const Rect& overlap,
                                     const PreviousFlags& previousFlags) {
        if (!entities.template HasComponent<MovementComponent>(dynamicID)) {
            return;
        }

        CollisionComponent& dynamicCollision =
            entities.template GetComponent<CollisionComponent>(dynamicID);
        const CollisionComponent& staticCollision =
            entities.template GetComponent<CollisionComponent>(staticID);
        LocationComponent& dynamicLocation =
            entities.template GetComponent<LocationComponent>(dynamicID);
        MovementComponent& dynamicMovement =
            entities.template GetComponent<MovementComponent>(dynamicID);
        const Rect staticBounds = WorldBounds(entities, staticID);
        if (dynamicCollision.shape == CollisionShape::Circle &&
            entities.template HasComponent<PhysicsComponent>(dynamicID)) {
            ResolveBallCollision(engine, entities, dynamicID, staticID, dynamicCollision,
                                 staticCollision, dynamicLocation, dynamicMovement,
                                 staticBounds);
            return;
        }
        const CollisionSide side = DetermineSide(dynamicCollision, WorldBounds(entities, dynamicID),
                                                 staticBounds, overlap, previousFlags);

        const Entity* dynamicEntity = entities.GetEntity(dynamicID);
        const bool isPlayer = dynamicEntity != nullptr && dynamicEntity->GetName() == "player";
        const bool isStar = dynamicEntity != nullptr && dynamicEntity->GetName() == "star";

        if (isPlayer && staticCollision.doesDamage) {
            RespawnPlayer(entities, dynamicID);
            PlaySoundIfPresent(engine, "error");
            return;
        }

        const float impactSpeed = side == CollisionSide::Left || side == CollisionSide::Right
                                      ? std::fabs(dynamicMovement.velocity.x)
                                      : std::fabs(dynamicMovement.velocity.y);
        switch (side) {
            case CollisionSide::Left:
                dynamicLocation.loc.x = staticBounds.topLeft.x -
                    dynamicCollision.collisionBox.topLeft.x - dynamicCollision.collisionBox.width;
                dynamicCollision.onRightWall = 1;
                ResolveVelocity(dynamicMovement, isStar, true, true);
                break;
            case CollisionSide::Right:
                dynamicLocation.loc.x = staticBounds.topLeft.x + staticBounds.width -
                    dynamicCollision.collisionBox.topLeft.x;
                dynamicCollision.onLeftWall = 1;
                ResolveVelocity(dynamicMovement, isStar, true, false);
                break;
            case CollisionSide::Top:
                dynamicLocation.loc.y = staticBounds.topLeft.y -
                    dynamicCollision.collisionBox.topLeft.y - dynamicCollision.collisionBox.height;
                dynamicCollision.onGround = 1;
                if (isPlayer && !previousFlags.onGround && dynamicMovement.velocity.y > 0.5F) {
                    PlaySoundIfPresent(engine, "footstep-grass");
                }
                ResolveVelocity(dynamicMovement, isStar, false, true);
                break;
            case CollisionSide::Bottom:
                dynamicLocation.loc.y = staticBounds.topLeft.y + staticBounds.height -
                    dynamicCollision.collisionBox.topLeft.y;
                dynamicCollision.onCeiling = 1;
                ResolveVelocity(dynamicMovement, isStar, false, false);
                break;
        }

        if (isStar) {
            dynamicCollision.resting = dynamicCollision.onGround &&
                                      dynamicMovement.velocity.x == 0.0F &&
                                      dynamicMovement.velocity.y == 0.0F;
        }
        if (isPlayer && impactSpeed > 3.0F && !HadContactOnSide(previousFlags, side)) {
            TriggerScreenShake(entities, side, impactSpeed);
        }
    }

    static Point2D ClosestPointOnSegment(const Point2D& point, const Point2D& start,
                                         const Point2D& end) {
        const Point2D edge = end - start;
        const float lengthSquared = edge.Dot(edge);
        if (lengthSquared <= 0.0f) return start;
        const float amount = std::clamp((point - start).Dot(edge) / lengthSquared, 0.0f, 1.0f);
        return start + edge * amount;
    }

    static Point2D UnitVector(Point2D vector) {
        const float length = std::sqrt(vector.Dot(vector));
        if (length > 0.0f) vector /= length;
        return vector;
    }

    static bool PointInsidePolygon(const Point2D& point, const Point2D* vertices,
                                   std::size_t count) {
        bool hasPositive = false;
        bool hasNegative = false;
        for (std::size_t i = 0; i < count; ++i) {
            const Point2D edge = vertices[(i + 1) % count] - vertices[i];
            const float side = edge.Cross(point - vertices[i]);
            hasPositive = hasPositive || side > kSideEpsilon;
            hasNegative = hasNegative || side < -kSideEpsilon;
        }
        return !(hasPositive && hasNegative);
    }

    static void ResolveBallCollision(EngineView<Components...>* engine,
                                    EntityManager<Components...>& entities, EntityID ballID,
                                    EntityID surfaceID, CollisionComponent& ballCollision,
                                    const CollisionComponent& surfaceCollision,
                                    LocationComponent& ballLocation,
                                    MovementComponent& ballMovement,
                                    const Rect& surfaceBounds) {
        const float radius = ballCollision.circleRadius > 0.0f
                                 ? ballCollision.circleRadius
                                 : std::min(ballCollision.collisionBox.width,
                                            ballCollision.collisionBox.height) * 0.5f;
        Point2D center(ballLocation.loc.x + ballCollision.collisionBox.topLeft.x + radius,
                       ballLocation.loc.y + ballCollision.collisionBox.topLeft.y + radius);
        Point2D normal;
        float penetration = 0.0f;

        if (surfaceCollision.shape == CollisionShape::Circle) {
            const float surfaceRadius = surfaceCollision.circleRadius > 0.0f
                ? surfaceCollision.circleRadius
                : std::min(surfaceBounds.width, surfaceBounds.height) * 0.5f;
            const Point2D surfaceCenter(surfaceBounds.topLeft.x + surfaceBounds.width * 0.5f,
                                        surfaceBounds.topLeft.y + surfaceBounds.height * 0.5f);
            const Point2D difference = center - surfaceCenter;
            const float distance = std::sqrt(difference.Dot(difference));
            penetration = radius + surfaceRadius - distance;
            if (penetration <= 0.0f) return;
            normal = distance > kSideEpsilon ? UnitVector(difference) : Point2D(0.0f, -1.0f);
        } else {
            std::array<Point2D, 4> vertices{};
            std::size_t count = 4;
            if (surfaceCollision.shape == CollisionShape::Rectangle) {
                vertices[0] = surfaceBounds.topLeft;
                vertices[1] = Point2D(surfaceBounds.topLeft.x + surfaceBounds.width,
                                      surfaceBounds.topLeft.y);
                vertices[2] = Point2D(surfaceBounds.topLeft.x + surfaceBounds.width,
                                      surfaceBounds.topLeft.y + surfaceBounds.height);
                vertices[3] = Point2D(surfaceBounds.topLeft.x,
                                      surfaceBounds.topLeft.y + surfaceBounds.height);
            } else {
                count = surfaceCollision.shape == CollisionShape::Triangle ? 3 : 4;
                const auto& position =
                    entities.template GetComponent<LocationComponent>(surfaceID).loc;
                for (std::size_t i = 0; i < count; ++i)
                    vertices[i] = surfaceCollision.polygonVertices[i] + position;
            }

            float nearestDistanceSquared = std::numeric_limits<float>::max();
            Point2D closest;
            Point2D edgeNormal;
            for (std::size_t i = 0; i < count; ++i) {
                const Point2D start = vertices[i];
                const Point2D end = vertices[(i + 1) % count];
                const Point2D point = ClosestPointOnSegment(center, start, end);
                const Point2D difference = center - point;
                const float distanceSquared = difference.Dot(difference);
                if (distanceSquared < nearestDistanceSquared) {
                    nearestDistanceSquared = distanceSquared;
                    closest = point;
                    const Point2D edge = end - start;
                    const float edgeLength = std::sqrt(edge.Dot(edge));
                    edgeNormal = edgeLength > 0.0f
                        ? Point2D(edge.y / edgeLength, -edge.x / edgeLength)
                        : Point2D(0.0f, -1.0f);
                    Point2D centroid;
                    for (std::size_t vertex = 0; vertex < count; ++vertex)
                        centroid += vertices[vertex];
                    centroid /= static_cast<float>(count);
                    const Point2D midpoint = (start + end) * 0.5f;
                    if (edgeNormal.Dot(centroid - midpoint) > 0.0f) edgeNormal *= -1.0f;
                }
            }

            const float distance = std::sqrt(nearestDistanceSquared);
            const bool inside = PointInsidePolygon(center, vertices.data(), count);
            if (!inside && distance >= radius) return;
            normal = inside ? edgeNormal : (distance > kSideEpsilon
                ? UnitVector(center - closest) : edgeNormal);
            penetration = inside ? radius + distance : radius - distance;
        }

        const float incomingNormalSpeed = std::max(0.0f, -ballMovement.velocity.Dot(normal));
        PhysicsComponent& physics = entities.template GetComponent<PhysicsComponent>(ballID);
        const Entity* ballEntity = entities.GetEntity(ballID);
        const bool isPlayer = ballEntity != nullptr && ballEntity->GetName() == "player";
        const bool isDamagingPlayer = isPlayer && surfaceCollision.doesDamage;
        if (!isDamagingPlayer && physics.restitution > 0.0f &&
            physics.impactSoundCooldownFrames == 0) {
            if (incomingNormalSpeed >= 22.0f) {
                PlaySoundIfPresent(engine, "fastspeed");
                PlaySoundIfPresent(engine, "ricochet");
                physics.impactSoundCooldownFrames = 6;
            } else if (incomingNormalSpeed >= 8.0f) {
                PlaySoundIfPresent(engine, "midspeed");
                physics.impactSoundCooldownFrames = 6;
            }
        }

        if (isDamagingPlayer) {
            RespawnPlayer(entities, ballID);
            return;
        }

        ballLocation.loc += normal * penetration;
        Point2D resolvedVelocity = ballMovement.velocity;
        const float normalSpeed = resolvedVelocity.Dot(normal);
        if (normalSpeed < 0.0f) {
            if (std::fabs(normalSpeed) < 1.0f) {
                resolvedVelocity -= normal * normalSpeed;
            } else {
                const float restitution = std::clamp(physics.restitution, 0.0f, 1.0f);
                resolvedVelocity -= normal * ((1.0f + restitution) * normalSpeed);
            }
        }
        const float remainingNormalSpeed = resolvedVelocity.Dot(normal);
        const Point2D tangent = resolvedVelocity - normal * remainingNormalSpeed;
        const float friction = std::clamp(physics.surfaceFriction, 0.0f, 1.0f);
        resolvedVelocity -= tangent * (1.0f - friction);
        if (surfaceCollision.preserveHorizontalVelocity) {
            resolvedVelocity.x = ballMovement.velocity.x;
        }
        ballMovement.velocity = resolvedVelocity;

        if (normal.y < -0.5f) ballCollision.onGround = 1;
        else if (normal.y > 0.5f) ballCollision.onCeiling = 1;
        else if (normal.x < -0.5f) ballCollision.onRightWall = 1;
        else if (normal.x > 0.5f) ballCollision.onLeftWall = 1;
    }

    static bool HadContactOnSide(const PreviousFlags& flags, CollisionSide side) {
        switch (side) {
            case CollisionSide::Left: return flags.onRightWall != 0;
            case CollisionSide::Right: return flags.onLeftWall != 0;
            case CollisionSide::Top: return flags.onGround != 0;
            case CollisionSide::Bottom: return flags.onCeiling != 0;
        }
        return false;
    }

    //-------------------------------------------------------------------
    /**
     * @brief Stops a player on the collision axis or damps a star's rebound.
     * Floor friction removes sideways motion and small rebounds become zero.
     *
     * @param movement Borrowed movement component modified in place.
     * @param hitPositiveFace True for a rightward or downward impact.
     */
    //-------------------------------------------------------------------
    static void ResolveVelocity(MovementComponent& movement, bool isStar, bool horizontal,
                                bool hitPositiveFace) {
        float& normalVelocity = horizontal ? movement.velocity.x : movement.velocity.y;
        const bool movingIntoSurface = hitPositiveFace ? normalVelocity > 0.0F
                                                       : normalVelocity < 0.0F;
        if (isStar) {
            if (movingIntoSurface) {
                const float restitution = horizontal ? kStarWallBounce
                    : (hitPositiveFace ? kStarGroundBounce : kStarCeilingBounce);
                normalVelocity = -normalVelocity * restitution;
                if (!horizontal && hitPositiveFace) {
                    movement.velocity.x *= kStarGroundFriction;
                    if (std::fabs(normalVelocity) < kStarRestVerticalSpeed) {
                        normalVelocity = 0.0F;
                    }
                    if (std::fabs(movement.velocity.x) < kStarRestHorizontalSpeed) {
                        movement.velocity.x = 0.0F;
                    }
                }
            }
        } else {
            normalVelocity = 0.0F;
        }
    }

    //-------------------------------------------------------------------
    /**
     * @brief Collects player/star overlaps or separates and damps two stars.
     * Only approaching stars exchange velocities.
     *
     * @param pendingStarRemoval Marks stars for removal after pair traversal.
     * @return None; positions, velocities, score, and sounds may change.
     */
    //-------------------------------------------------------------------
    static void ResolveDynamicPair(EngineView<Components...>* engine,
                                   EntityManager<Components...>& entities, EntityID first,
                                   EntityID second, const Rect& overlap,
                                   std::vector<std::uint8_t>& pendingStarRemoval) {
        const Entity* firstEntity = entities.GetEntity(first);
        const Entity* secondEntity = entities.GetEntity(second);
        const bool firstPlayer = firstEntity != nullptr && firstEntity->GetName() == "player";
        const bool secondPlayer = secondEntity != nullptr && secondEntity->GetName() == "player";
        const bool firstStar = firstEntity != nullptr && firstEntity->GetName() == "star";
        const bool secondStar = secondEntity != nullptr && secondEntity->GetName() == "star";

        if ((firstPlayer && secondStar) || (secondPlayer && firstStar)) {
            pendingStarRemoval[firstPlayer ? second : first] = 1;
            PlaySoundIfPresent(engine, "gem");
            return;
        }

        if (!firstStar || !secondStar ||
            !entities.template HasComponent<MovementComponent>(first) ||
            !entities.template HasComponent<MovementComponent>(second)) {
            return;
        }

        LocationComponent& firstLocation =
            entities.template GetComponent<LocationComponent>(first);
        LocationComponent& secondLocation =
            entities.template GetComponent<LocationComponent>(second);
        MovementComponent& firstMovement =
            entities.template GetComponent<MovementComponent>(first);
        MovementComponent& secondMovement =
            entities.template GetComponent<MovementComponent>(second);

        bool approaching = false;
        if (overlap.width < overlap.height) {
            const float displacement = overlap.width * 0.5F;
            const bool firstOnLeft = firstLocation.loc.x <= secondLocation.loc.x;
            firstLocation.loc.x += firstOnLeft ? -displacement : displacement;
            secondLocation.loc.x += firstOnLeft ? displacement : -displacement;
            approaching = firstOnLeft ? firstMovement.velocity.x > secondMovement.velocity.x
                                      : firstMovement.velocity.x < secondMovement.velocity.x;
            if (approaching) std::swap(firstMovement.velocity.x, secondMovement.velocity.x);
        } else {
            const float displacement = overlap.height * 0.5F;
            const bool firstAbove = firstLocation.loc.y <= secondLocation.loc.y;
            firstLocation.loc.y += firstAbove ? -displacement : displacement;
            secondLocation.loc.y += firstAbove ? displacement : -displacement;
            approaching = firstAbove ? firstMovement.velocity.y > secondMovement.velocity.y
                                     : firstMovement.velocity.y < secondMovement.velocity.y;
            if (approaching) std::swap(firstMovement.velocity.y, secondMovement.velocity.y);
        }
        if (approaching) {
            DampStarVelocity(firstMovement);
            DampStarVelocity(secondMovement);
            entities.template GetComponent<CollisionComponent>(first).resting = 0;
            entities.template GetComponent<CollisionComponent>(second).resting = 0;
        }
    }

    //-------------------------------------------------------------------
    /**
     * @brief Returns a player to its spawn and clears velocity and contact flags.
     *
     * @param entities Manager owning the player's components.
     * @param id Player id; missing respawn/movement data makes this a no-op.
     */
    //-------------------------------------------------------------------
    static void RespawnPlayer(EntityManager<Components...>& entities, EntityID id) {
        if (!entities.template HasComponent<RespawnComponent>(id) ||
            !entities.template HasComponent<MovementComponent>(id)) {
            return;
        }
        entities.template GetComponent<LocationComponent>(id).loc =
            entities.template GetComponent<RespawnComponent>(id).loc;
        entities.template GetComponent<MovementComponent>(id).velocity = Point2D(0.0F, 0.0F);
        CollisionComponent& collision = entities.template GetComponent<CollisionComponent>(id);
        collision.onGround = 0;
        collision.onCeiling = 0;
        collision.onLeftWall = 0;
        collision.onRightWall = 0;
    }

    //-------------------------------------------------------------------
    /**
     * @brief Starts a bounded directional shake on the first camera entity.
     * Retains a stronger visible shake; amplitude scales with impact speed.
     *
     * @param side Collision direction used for the shake axis and sign.
     * @param impactSpeed Absolute pre-resolution velocity on the collision axis.
     */
    //-------------------------------------------------------------------
    static void TriggerScreenShake(EntityManager<Components...>& entities, CollisionSide side,
                                   float impactSpeed) {
        const float magnitude = std::min(kMaxShakeMagnitude, impactSpeed * 0.18F);
        Point2D offset;
        switch (side) {
            case CollisionSide::Left: offset.x = magnitude; break;
            case CollisionSide::Right: offset.x = -magnitude; break;
            case CollisionSide::Top: offset.y = magnitude; break;
            case CollisionSide::Bottom: offset.y = -magnitude; break;
        }

        for (EntityID id = 0; id < entities.GetEntityCount(); ++id) {
            if (entities.IsValid(id) && entities.template HasComponent<CameraComponent>(id)) {
                if (entities.template HasComponent<CameraShake>(id)) {
                    const CameraShake& current = entities.template GetComponent<CameraShake>(id);
                    const Point2D currentOffset = current.GetOffset();
                    if (currentOffset.Dot(currentOffset) > offset.Dot(offset)) return;
                }
                entities.template AddComponent<CameraShake>(id,
                    CameraShake{kShakeFrames, offset, kShakeFrames});
                return;
            }
        }
    }

    static void DampStarVelocity(MovementComponent& movement) {
        movement.velocity.x *= kStarStarDamping;
        movement.velocity.y *= kStarStarDamping;
        if (std::fabs(movement.velocity.x) < kMinStarSpeed) movement.velocity.x = 0.0F;
        if (std::fabs(movement.velocity.y) < kMinStarSpeed) movement.velocity.y = 0.0F;
    }

    static void PlaySoundIfPresent(EngineView<Components...>* engine, const std::string& name) {
        SoundManager& sounds = engine->GetSoundManager();
        if (sounds.HasSound(name)) sounds.PlaySound(name);
    }
};

}  // namespace ECSEngine
