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

/** Owns one atlas texture. Sprite IDs and atlas rectangles remain stable until
 * this manager is destroyed. RegisterTexture copies the requested source area
 * into the atlas, so source files can be released immediately afterwards. */
class SpriteManager {
public:
    SpriteManager();
    SpriteManager(const SpriteManager&) = delete;
    SpriteManager& operator=(const SpriteManager&) = delete;
    [[nodiscard]] SpriteID RegisterTexture(const std::string& texturePath, const Rect& sourceRect);
    sf::Sprite& GetSprite(SpriteID id);
    sf::Texture& GetTexture() { return mTexture; }
    const sf::IntRect& GetTextureRect(SpriteID id) const;
    [[nodiscard]] bool IsValid(SpriteID id) const { return id < mRects.size(); }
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
