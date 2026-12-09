#pragma once

#include "SystemComponents.h"

#include <algorithm>
#include <string>
#include <vector>

#include "Scene.h"
#include "SpriteComponent.h"
#include <SFML/Graphics/RenderStates.hpp>
#include <SFML/Graphics/VertexArray.hpp>
#include <SFML/System/Clock.hpp>

namespace ECSEngine {

//-----------------------------------------------------------------------
/**
 * @brief Advances sprite animation and draws all sprite components in batches.
 *
 * Draw items are grouped by layer and shader, then emitted as one vertex array
 * per shader batch. Parallax is measured relative to the camera center sampled
 * on the first run, and a shader batch receives the shared time uniform. The
 * system draws into the current scene view but never clears or presents the
 * window.
 *
 * Implemented with the help of AI.
 */
//-----------------------------------------------------------------------
template <typename... Components>
class SpriteSystem : public System<Components...> {
public:
    const std::string& GetName() const override {
        static const std::string name("SpriteSystem");
        return name;
    }

    //-------------------------------------------------------------------
    /**
     * @brief Animates, sorts, batches, and draws this scene's sprites.
     * @param engine Unused by this system.
     * @param scene Active scene supplying entities and sprite/shader managers.
     * @return kContinue.
     */
    //-------------------------------------------------------------------
    tSystemReturn Run(EngineView<Components...>*, SceneView<Components...>* scene) override {
        auto& entities = scene->GetEntityManager();
        auto& sprites = scene->GetSpriteManager();
        auto& windowManager = scene->GetWindowManager();
        auto window = windowManager.GetWindow();
        if (!window) return kContinue;

        struct DrawItem { EntityID id; int layer; std::string shader; };
        std::vector<DrawItem> items;
        for (const auto& entity : entities) {
            if (!entity.IsValid()) continue;
            const EntityID id = entity.GetID();
            if (!entities.template HasComponent<SpriteComponent>(id)) continue;
            auto& sprite = entities.template GetComponent<SpriteComponent>(id);
            if (sprite.animationEnabled && !sprite.animationFrames.empty() &&
                sprite.framesPerAnimationFrame > 0) {
                if (++sprite.animationTicks >= sprite.framesPerAnimationFrame) {
                    sprite.animationTicks = 0;
                    sprite.animationFrameIndex = (sprite.animationFrameIndex + 1) % sprite.animationFrames.size();
                    sprite.textureID = sprite.animationFrames[sprite.animationFrameIndex];
                }
            }
            items.push_back({id, sprite.layer, sprite.shaderName});
        }
        std::stable_sort(items.begin(), items.end(), [](const DrawItem& a, const DrawItem& b) {
            if (a.layer != b.layer) return a.layer < b.layer;
            return a.shader < b.shader;
        });

        sf::VertexArray batch(sf::PrimitiveType::Triangles);
        std::string activeShader;
        bool hasBatch = false;
        auto flush = [&]() {
            if (batch.getVertexCount() == 0) return;
            sf::RenderStates states;
            states.texture = &sprites.GetTexture();
            sf::Shader* shader = activeShader.empty() ? nullptr : scene->GetShaderManager().GetShader(activeShader);
            if (shader) shader->setUniform("time", mClock.getElapsedTime().asSeconds());
            states.shader = shader;
            window->draw(batch, states);
            batch.clear();
        };

        const Point2D camera = windowManager.GetWorldCenter();
        if (!mCameraInitialized) {
            mInitialCamera = camera;
            mCameraInitialized = true;
        }
        for (const DrawItem& item : items) {
            auto& sprite = entities.template GetComponent<SpriteComponent>(item.id);
            if (!sprites.IsValid(sprite.textureID)) continue;
            if (hasBatch && item.shader != activeShader) flush();
            if (!hasBatch || item.shader != activeShader) activeShader = item.shader;
            hasBatch = true;

            Point2D worldTopLeft = sprite.bounds.topLeft;
            if (entities.template HasComponent<LocationComponent>(item.id))
                worldTopLeft = entities.template GetComponent<LocationComponent>(item.id).loc + worldTopLeft;
            Rect bounds(worldTopLeft, sprite.bounds.width, sprite.bounds.height);
            Rect screen = bounds;
            if (sprite.worldSpace) {
                if (sprite.parallaxFactor != 1.0f || sprite.parallaxFactorY != 1.0f) {
                    // WorldToWindow() subtracts the current camera again, so
                    // pre-compensate here. A factor of 1 follows the world
                    // normally; 0 stays fixed on screen; values between move
                    // at proportionally slower speeds. X and Y are separate so
                    // a backdrop can stay vertically pinned while easing
                    // horizontally.
                    const Point2D cameraDisplacement = camera - mInitialCamera;
                    const Point2D parallaxPosition = worldTopLeft + Point2D(
                        cameraDisplacement.x * (1.0f - sprite.parallaxFactor),
                        cameraDisplacement.y * (1.0f - sprite.parallaxFactorY));
                    screen.topLeft = windowManager.WorldToWindow(parallaxPosition);
                    screen.width = windowManager.WorldToWindow(bounds.width);
                    screen.height = windowManager.WorldToWindow(bounds.height);
                } else {
                    screen = windowManager.WorldToWindow(bounds);
                }
            }

            const auto& uv = sprites.GetTextureRect(sprite.textureID);
            // Match the previous engine behavior: a zero-sized component rect
            // means draw at the sprite's natural pixel size.
            if (screen.width <= 0.0f) screen.width = static_cast<float>(uv.size.x);
            if (screen.height <= 0.0f) screen.height = static_cast<float>(uv.size.y);
            const float left = screen.topLeft.x, top = screen.topLeft.y;
            const float right = left + screen.width, bottom = top + screen.height;
            const float u0 = static_cast<float>(sprite.flipX
                ? uv.position.x + uv.size.x : uv.position.x);
            const float u1 = static_cast<float>(sprite.flipX
                ? uv.position.x : uv.position.x + uv.size.x);
            const float v0 = static_cast<float>(uv.position.y);
            const float v1 = v0 + static_cast<float>(uv.size.y);
            const std::size_t start = batch.getVertexCount();
            batch.resize(start + 6);
            batch[start + 0] = {{left, top}, sf::Color::White, {u0, v0}};
            batch[start + 1] = {{right, top}, sf::Color::White, {u1, v0}};
            batch[start + 2] = {{right, bottom}, sf::Color::White, {u1, v1}};
            batch[start + 3] = {{left, top}, sf::Color::White, {u0, v0}};
            batch[start + 4] = {{right, bottom}, sf::Color::White, {u1, v1}};
            batch[start + 5] = {{left, bottom}, sf::Color::White, {u0, v1}};
        }
        flush();
        return kContinue;
    }

private:
    Point2D mInitialCamera{};
    bool mCameraInitialized = false;
    sf::Clock mClock;
};

} // namespace ECSEngine
