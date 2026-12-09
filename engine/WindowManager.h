#pragma once

#include <unordered_map>
#include <cassert>

#include "MathUtil.h"
#include <SFML/Graphics.hpp>
#include <SFML/Window.hpp>

namespace ECSEngine {

//-----------------------------------------------------------------------
/**
 * @brief Owns the render window and converts between world and screen space.
 *
 * Points include camera translation and scale; scalar overloads convert only
 * lengths. Returned points/rectangles are independent values. Sprites use
 * these conversions before drawing; camera setters do not change SFML's view.
 */
//-----------------------------------------------------------------------
class WindowManager {
public:
    /// @brief Opens an SFML window of the given pixel size and title.
    WindowManager(unsigned int width, unsigned int height, const std::string& title);
    explicit WindowManager(std::shared_ptr<sf::RenderWindow> window);
    ~WindowManager() = default;
    /// @brief Returns shared ownership of the window. Closing it still affects all users.
    /// The object survives while any shared_ptr remains; normal gameplay lets
    /// the engine manage its lifetime and does not retain it after shutdown.
    std::shared_ptr<sf::RenderWindow> GetWindow() const;
    /// @brief Visible window rectangle expressed in world coordinates.
    Rect GetWindowBounds() const;

    //-------------------------------------------------------------------
    /**
     * @brief Scene-viewport API added for Project 3.
     *
     * A scene rectangle is stored in normalized window coordinates. Pixel
     * helpers round the edges, and GetSceneView returns a view that keeps
     * absolute window-pixel drawing coordinates while mapping them into the
     * viewport. The default rectangle covers the entire window.
     *
     */
    //-------------------------------------------------------------------
    /// @brief Sets this scene's viewport as a normalized rectangle in the window.
    /// The default rectangle covers the entire window. Position and size must
    /// be finite, positive, and remain within the [0, 1] window bounds.
    /// @throws std::invalid_argument when the rectangle is invalid or sub-pixel.
    void SetSceneRect(const sf::FloatRect& sceneRect);
    /// @brief Returns this scene's normalized window rectangle by value.
    sf::FloatRect GetSceneRect() const;
    /// @brief Returns the viewport in integer window pixels, rounded at its edges.
    sf::IntRect GetSceneViewportPixels() const;
    /// @brief Returns a view that maps global window-pixel coordinates into this viewport.
    sf::View GetSceneView() const;

    /// @brief Converts an absolute window-pixel point to scene-local pixels.
    Point2D WindowToScene(const Point2D& windowPoint) const;
    /// @brief Converts a scene-local pixel point to absolute window pixels.
    Point2D SceneToWindow(const Point2D& scenePoint) const;
    /// @brief Rect overload; preserves size and converts the top-left position.
    Rect WindowToScene(const Rect& windowRect) const;
    /// @brief Rect overload; preserves size and converts the top-left position.
    Rect SceneToWindow(const Rect& sceneRect) const;
    /// @brief Converts a scene-local point to world coordinates using this camera.
    Point2D SceneToWorld(const Point2D& scenePoint) const;
    /// @brief Converts a world point to scene-local pixel coordinates.
    Point2D WorldToScene(const Point2D& worldPoint) const;
    /// @brief Rect overload; converts the top-left and scales its dimensions.
    Rect SceneToWorld(const Rect& sceneRect) const;
    /// @brief Rect overload; converts the top-left and scales its dimensions.
    Rect WorldToScene(const Rect& worldRect) const;

    /// @brief Positions the camera so worldPt appears at screenPt (pixels).
    void SetCamera(const Point2D& worldPt, const Point2D& screenPt);
    /// @brief Copies the world-space center; later changes to the argument have no effect.
    void SetWorldCenter(const Point2D& worldCenter);
    /// @brief Sets center and scale from a rectangle with the scene viewport's aspect ratio.
    void SetWorldRect(const Rect& worldCameraRect);
    /// @brief Sets positive world units per screen pixel; 1 means pixel-for-pixel.
    void SetWorldScale(float worldUnitsPerPixel);
    /// @brief Returns an independent copy of the current world center.
    Point2D GetWorldCenter() const;
    /// @brief Returns world units per screen pixel.
    float GetWorldScale() const;

    /// @brief Converts a pixel length to world units without camera translation.
    float WindowToWorld(float x) const;
    /// @brief Converts a world length to pixels without camera translation.
    float WorldToWindow(float x) const;
    /// @brief Converts screen position and size to a world rectangle.
    Rect WindowToWorld(const Rect& rect) const;
    /// @brief Converts world position and size to a screen rectangle.
    Rect WorldToWindow(const Rect& rect) const;
    /// @brief Converts a world point using the current center, scale, and window size.
    Point2D WorldToWindow(const Point2D& pt) const;

    Point2D WorldToWindow(const Point2D& pt, float kx, float ky) const;
    /// @brief Converts a pixel point back into world coordinates.
    Point2D WindowToWorld(const Point2D& pt) const;

    /// @brief Converts a world rectangle to screen coordinates and fills it; channels are 0..255.
    void DebugDrawRect(const Rect& r, int red, int green, int blue, int alpha = 255);
    /// @brief Converts a world rectangle and draws its outline; caller presents afterward.
    void DebugFrameRect(const Rect& r, int red, int green, int blue, int alpha = 255);

private:
    std::shared_ptr<sf::RenderWindow> mWindow;
    Point2D mWorldCenter; // Center of the world in pixels
    float mWorldUnitsPerPixel = 1.0f; // How many world units per pixel
    sf::FloatRect mSceneRect{{0.0f, 0.0f}, {1.0f, 1.0f}};
};

}  // namespace ECSEngine
