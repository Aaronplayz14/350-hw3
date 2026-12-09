#include "WindowManager.h"

#include <algorithm>
#include <cmath>
#include <stdexcept>
#include <utility>

namespace ECSEngine {

WindowManager::WindowManager(unsigned int width, unsigned int height, const std::string& title)
    : mWindow(std::make_shared<sf::RenderWindow>(sf::VideoMode({width, height}), title)) {}

WindowManager::WindowManager(std::shared_ptr<sf::RenderWindow> window) : mWindow(std::move(window)) {
    if (!mWindow) throw std::invalid_argument("WindowManager requires a window");
}

std::shared_ptr<sf::RenderWindow> WindowManager::GetWindow() const { return mWindow; }

Rect WindowManager::GetWindowBounds() const {
    const auto viewport = GetSceneViewportPixels();
    return SceneToWorld(Rect(Point2D(0.0f, 0.0f),
                             static_cast<float>(viewport.size.x),
                             static_cast<float>(viewport.size.y)));
}

//-----------------------------------------------------------------------
/**
 * @brief Validates and stores the scene's normalized viewport.
 *
 * Values must be finite, positive, within [0, 1], and cover at least one
 * window pixel after edge rounding.
 *
 * Implemented with the help of AI.
 */
//-----------------------------------------------------------------------
void WindowManager::SetSceneRect(const sf::FloatRect& sceneRect) {
    const float left = sceneRect.position.x;
    const float top = sceneRect.position.y;
    const float width = sceneRect.size.x;
    const float height = sceneRect.size.y;
    if (!std::isfinite(left) || !std::isfinite(top) ||
        !std::isfinite(width) || !std::isfinite(height) ||
        left < 0.0f || top < 0.0f || width <= 0.0f || height <= 0.0f ||
        left + width > 1.0f || top + height > 1.0f) {
        throw std::invalid_argument("Scene rectangle must be a positive area inside the window");
    }

    const auto windowSize = mWindow->getSize();
    const int pixelLeft = static_cast<int>(std::lround(left * windowSize.x));
    const int pixelTop = static_cast<int>(std::lround(top * windowSize.y));
    const int pixelRight = static_cast<int>(std::lround((left + width) * windowSize.x));
    const int pixelBottom = static_cast<int>(std::lround((top + height) * windowSize.y));
    if (pixelRight <= pixelLeft || pixelBottom <= pixelTop)
        throw std::invalid_argument("Scene rectangle must cover at least one window pixel");

    mSceneRect = sceneRect;
}

sf::FloatRect WindowManager::GetSceneRect() const {
    return mSceneRect;
}

/// @brief Converts the normalized scene rectangle to rounded window pixels.
sf::IntRect WindowManager::GetSceneViewportPixels() const {
    const auto windowSize = mWindow->getSize();
    const int left = static_cast<int>(std::lround(mSceneRect.position.x * windowSize.x));
    const int top = static_cast<int>(std::lround(mSceneRect.position.y * windowSize.y));
    const int right = static_cast<int>(std::lround(
        (mSceneRect.position.x + mSceneRect.size.x) * windowSize.x));
    const int bottom = static_cast<int>(std::lround(
        (mSceneRect.position.y + mSceneRect.size.y) * windowSize.y));
    return sf::IntRect({left, top}, {right - left, bottom - top});
}

//-----------------------------------------------------------------------
/**
 * @brief Builds the SFML view used while a scene draws.
 *
 * The view's center and size are the viewport rectangle, while its viewport
 * field maps that rectangle back into the shared window. This keeps absolute
 * window-pixel drawing coordinates valid for full-window scenes.
 */
//-----------------------------------------------------------------------
sf::View WindowManager::GetSceneView() const {
    const auto viewport = GetSceneViewportPixels();
    sf::View sceneView = mWindow->getDefaultView();
    sceneView.setCenter({static_cast<float>(viewport.position.x) +
                             static_cast<float>(viewport.size.x) * 0.5f,
                         static_cast<float>(viewport.position.y) +
                             static_cast<float>(viewport.size.y) * 0.5f});
    sceneView.setSize({static_cast<float>(viewport.size.x),
                       static_cast<float>(viewport.size.y)});
    sceneView.setViewport(mSceneRect);
    return sceneView;
}

/// @brief Subtracts the viewport origin to reach scene-local pixels.
Point2D WindowManager::WindowToScene(const Point2D& windowPoint) const {
    const auto viewport = GetSceneViewportPixels();
    return {windowPoint.x - static_cast<float>(viewport.position.x),
            windowPoint.y - static_cast<float>(viewport.position.y)};
}

/// @brief Adds the viewport origin to reach absolute window pixels.
Point2D WindowManager::SceneToWindow(const Point2D& scenePoint) const {
    const auto viewport = GetSceneViewportPixels();
    return {scenePoint.x + static_cast<float>(viewport.position.x),
            scenePoint.y + static_cast<float>(viewport.position.y)};
}

Rect WindowManager::WindowToScene(const Rect& windowRect) const {
    return Rect(WindowToScene(windowRect.topLeft), windowRect.width, windowRect.height);
}

Rect WindowManager::SceneToWindow(const Rect& sceneRect) const {
    return Rect(SceneToWindow(sceneRect.topLeft), sceneRect.width, sceneRect.height);
}

/// @brief Maps a scene-local point through the camera to world coordinates.
Point2D WindowManager::SceneToWorld(const Point2D& scenePoint) const {
    const auto viewport = GetSceneViewportPixels();
    return {mWorldCenter.x + (scenePoint.x - viewport.size.x * 0.5f) * mWorldUnitsPerPixel,
            mWorldCenter.y + (scenePoint.y - viewport.size.y * 0.5f) * mWorldUnitsPerPixel};
}

/// @brief Maps a world point through the camera into scene-local pixels.
Point2D WindowManager::WorldToScene(const Point2D& worldPoint) const {
    const auto viewport = GetSceneViewportPixels();
    return {(worldPoint.x - mWorldCenter.x) / mWorldUnitsPerPixel + viewport.size.x * 0.5f,
            (worldPoint.y - mWorldCenter.y) / mWorldUnitsPerPixel + viewport.size.y * 0.5f};
}

Rect WindowManager::SceneToWorld(const Rect& sceneRect) const {
    return Rect(SceneToWorld(sceneRect.topLeft), sceneRect.width * mWorldUnitsPerPixel,
                sceneRect.height * mWorldUnitsPerPixel);
}

Rect WindowManager::WorldToScene(const Rect& worldRect) const {
    return Rect(WorldToScene(worldRect.topLeft), worldRect.width / mWorldUnitsPerPixel,
                worldRect.height / mWorldUnitsPerPixel);
}

void WindowManager::DebugDrawRect(const Rect& r, int red, int green, int blue, int alpha) {
    Rect rWindow = WorldToWindow(r);
    sf::RectangleShape rect({rWindow.width, rWindow.height});
    rect.setFillColor(sf::Color(red, green, blue, alpha));
    rect.setPosition({rWindow.topLeft.x, rWindow.topLeft.y});
    mWindow->draw(rect);
}

void WindowManager::DebugFrameRect(const Rect& r, int red, int green, int blue, int alpha) {
    Rect rWindow = WorldToWindow(r);
    sf::RectangleShape rect({rWindow.width, rWindow.height});
    rect.setFillColor(sf::Color::Transparent);
    rect.setOutlineThickness(3);
    rect.setOutlineColor(sf::Color(red, green, blue, alpha));
    rect.setPosition({rWindow.topLeft.x, rWindow.topLeft.y});
    mWindow->draw(rect);
}

Rect WindowManager::WindowToWorld(const Rect& rect) const {
    return SceneToWorld(WindowToScene(rect));
}

Point2D WindowManager::WindowToWorld(const Point2D& pt) const {
    return SceneToWorld(WindowToScene(pt));
}

Rect WindowManager::WorldToWindow(const Rect& rect) const {
    return SceneToWindow(WorldToScene(rect));
}

Point2D WindowManager::WorldToWindow(const Point2D& pt) const {
    return SceneToWindow(WorldToScene(pt));
}

/// @brief Converts a world point with a pre-multiplied parallax camera center.
/// Added for the parallax background work; the current game uses the plain
/// overload and applies its per-sprite parallax inside SpriteSystem.
Point2D WindowManager::WorldToWindow(const Point2D& pt, float kx, float ky) const {
    const auto viewport = GetSceneViewportPixels();
    const Point2D scenePoint(
        (pt.x - kx * mWorldCenter.x) / mWorldUnitsPerPixel + viewport.size.x * 0.5f,
        (pt.y - ky * mWorldCenter.y) / mWorldUnitsPerPixel + viewport.size.y * 0.5f);
    return SceneToWindow(scenePoint);
}


/// @brief Places worldPt at screenPt by shifting the camera center.
void WindowManager::SetCamera(const Point2D& worldPt, const Point2D& screenPt) {
    const Point2D scenePoint = WindowToScene(screenPt);
    const auto viewport = GetSceneViewportPixels();
    SetWorldCenter(Point2D(worldPt.x - (scenePoint.x - viewport.size.x / 2.f) * mWorldUnitsPerPixel,
                           worldPt.y - (scenePoint.y - viewport.size.y / 2.f) * mWorldUnitsPerPixel));
}

Point2D WindowManager::GetWorldCenter() const {
    return mWorldCenter;
}

float WindowManager::GetWorldScale() const {
    return mWorldUnitsPerPixel;
}

void WindowManager::SetWorldCenter(const Point2D& worldCenter) {
    mWorldCenter = worldCenter;
}

void WindowManager::SetWorldScale(float worldUnitsPerPixel) {
    mWorldUnitsPerPixel = worldUnitsPerPixel;
}

/// @brief Sets camera center/scale from a world rectangle with the viewport aspect.
/// @note Debug builds assert that the requested aspect ratio matches the viewport.
void WindowManager::SetWorldRect(const Rect& worldCameraRect) {
    const auto viewport = GetSceneViewportPixels();
    assert(worldCameraRect.width / worldCameraRect.height ==
           static_cast<float>(viewport.size.x) / static_cast<float>(viewport.size.y));
    mWorldUnitsPerPixel = worldCameraRect.width / viewport.size.x;
    mWorldCenter = Point2D(worldCameraRect.topLeft.x + worldCameraRect.width / 2.f,
                           worldCameraRect.topLeft.y + worldCameraRect.height / 2.f);
}

float WindowManager::WindowToWorld(float x) const {
    return x * mWorldUnitsPerPixel; // Scalar conversion scales a length only.
}

float WindowManager::WorldToWindow(float x) const {
    return x / mWorldUnitsPerPixel; // Scalar conversion scales a length only.
}

}  // namespace ECSEngine
