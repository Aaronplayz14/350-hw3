#pragma once

#include <cstddef>
#include <memory>
#include <string>
#include <unordered_map>
#include <vector>

#include "MathUtil.h"
#include <SFML/Graphics/Image.hpp>
#include <SFML/Graphics/Sprite.hpp>
#include <SFML/Graphics/Texture.hpp>

namespace ECSEngine {

using SpriteID = std::size_t;

//-----------------------------------------------------------------------
/**
 * @brief Owns one atlas texture and every sprite registered in that atlas.
 *
 * Sprite IDs and atlas rectangles remain stable until this manager is
 * destroyed. RegisterTexture copies the requested source area into the atlas,
 * so source files can be released immediately afterwards. Sprite IDs are
 * scene-local and must not be used with another SpriteManager.
 *
 * Implemented with the help of AI.
 */
//-----------------------------------------------------------------------
class SpriteManager {
public:
    SpriteManager();
    SpriteManager(const SpriteManager&) = delete;
    SpriteManager& operator=(const SpriteManager&) = delete;
    /// @brief Copies a source rectangle (or the whole image) into the atlas.
    /// @return Stable SpriteID; duplicate path/rectangle requests reuse an ID.
    /// @throws std::runtime_error on a failed image load.
    /// @throws std::out_of_range on an invalid source rectangle.
    /// @throws std::length_error when the sprite or atlas is too large.
    [[nodiscard]] SpriteID RegisterTexture(const std::string& texturePath, const Rect& sourceRect);
    /// @brief Returns a mutable manager-owned sprite; invalid IDs throw.
    sf::Sprite& GetSprite(SpriteID id);
    /// @brief Returns the manager-owned atlas texture.
    sf::Texture& GetTexture() { return mTexture; }
    /// @brief Returns the atlas rectangle for an ID; invalid IDs throw.
    const sf::IntRect& GetTextureRect(SpriteID id) const;
    /// @brief True when id refers to a registered sprite.
    [[nodiscard]] bool IsValid(SpriteID id) const { return id < mRects.size(); }
    /// @brief Number of registered sprites.
    [[nodiscard]] std::size_t GetSpriteCount() const { return mRects.size(); }

private:
    static constexpr unsigned int kAtlasSize = 2048;
    unsigned int mRowMinY = 0;
    unsigned int mRowMaxY = 0;
    unsigned int mColMinX = 0;
    sf::Texture mTexture;
    std::unordered_map<std::string, std::unique_ptr<sf::Image>> mSourceImageCache;
    std::unordered_map<std::string, SpriteID> mSpriteMap;
    std::vector<sf::IntRect> mRects;
    std::vector<std::unique_ptr<sf::Sprite>> mSprites;
};

} // namespace ECSEngine
