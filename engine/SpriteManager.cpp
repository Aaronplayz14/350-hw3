#include "SpriteManager.h"

#include <algorithm>
#include <stdexcept>

namespace ECSEngine {

SpriteManager::SpriteManager() = default;

//-----------------------------------------------------------------------
/**
 * @brief Packs a source image rectangle into the shared atlas.
 *
 * The first registration allocates the 2048x2048 atlas and disables smoothing.
 * Source images are cached by path, duplicate path/rectangle requests reuse an
 * existing SpriteID, and the source pixels are copied so the file can be
 * closed immediately.
 *
 * Implemented with the help of AI.
 *
 * @param texturePath Source image path.
 * @param sourceRect Source pixel rectangle; nonpositive size selects the image.
 * @return Stable sprite id owned by this manager.
 * @throws std::runtime_error for a failed atlas/image allocation or copy.
 * @throws std::out_of_range for a rectangle outside the source image.
 * @throws std::length_error when the sprite or atlas is too large.
 */
//-----------------------------------------------------------------------
SpriteID SpriteManager::RegisterTexture(const std::string& texturePath, const Rect& sourceRect) {
    if (mRects.empty()) {
        if (!mTexture.resize({kAtlasSize, kAtlasSize}))
            throw std::runtime_error("SpriteManager could not allocate its sprite atlas");
        mTexture.setSmooth(false);
    }
    auto sourceIt = mSourceImageCache.find(texturePath);
    if (sourceIt == mSourceImageCache.end()) {
        auto source = std::make_unique<sf::Image>();
        if (texturePath.empty() || !source->loadFromFile(texturePath))
            throw std::runtime_error("SpriteManager could not load texture: " + texturePath);
        sourceIt = mSourceImageCache.emplace(texturePath, std::move(source)).first;
    }
    const sf::Image& source = *sourceIt->second;

    const auto imageSize = source.getSize();
    int x = static_cast<int>(sourceRect.topLeft.x);
    int y = static_cast<int>(sourceRect.topLeft.y);
    int width = static_cast<int>(sourceRect.width);
    int height = static_cast<int>(sourceRect.height);
    if (width <= 0 || height <= 0) {
        x = 0; y = 0;
        width = static_cast<int>(imageSize.x);
        height = static_cast<int>(imageSize.y);
    }
    const std::string spriteKey = texturePath + "|" + std::to_string(x) + "," +
        std::to_string(y) + "," + std::to_string(width) + "," + std::to_string(height);
    const auto registered = mSpriteMap.find(spriteKey);
    if (registered != mSpriteMap.end()) return registered->second;
    if (x < 0 || y < 0 || width <= 0 || height <= 0 ||
        static_cast<unsigned int>(x + width) > imageSize.x ||
        static_cast<unsigned int>(y + height) > imageSize.y)
        throw std::out_of_range("SpriteManager source rectangle is outside texture: " + texturePath);

    if (width > static_cast<int>(kAtlasSize) || height > static_cast<int>(kAtlasSize))
        throw std::length_error("Sprite is larger than the 2048x2048 atlas");
    if (mColMinX + static_cast<unsigned int>(width) > kAtlasSize) {
        mColMinX = 0;
        mRowMinY = mRowMaxY;
    }
    if (mRowMinY + static_cast<unsigned int>(height) > kAtlasSize)
        throw std::length_error("Sprite atlas is full");

    const sf::IntRect sourceArea({x, y}, {width, height});
    sf::Image cropped({static_cast<unsigned int>(width), static_cast<unsigned int>(height)},
                      sf::Color::Transparent);
    if (!cropped.copy(source, {0, 0}, sourceArea))
        throw std::runtime_error("Could not extract sprite from source texture");
    mTexture.update(cropped, {mColMinX, mRowMinY});

    const sf::IntRect atlasRect({static_cast<int>(mColMinX), static_cast<int>(mRowMinY)},
                                {width, height});
    mRects.push_back(atlasRect);
    mSprites.push_back(std::make_unique<sf::Sprite>(mTexture, atlasRect));
    const SpriteID id = mRects.size() - 1;
    mSpriteMap.emplace(spriteKey, id);
    mColMinX += static_cast<unsigned int>(width);
    mRowMaxY = std::max(mRowMaxY, mRowMinY + static_cast<unsigned int>(height));
    return id;
}

/// @brief Returns a mutable manager-owned sprite for an id.
/// @throws std::out_of_range when the id is not registered.
sf::Sprite& SpriteManager::GetSprite(SpriteID id) {
    if (!IsValid(id)) throw std::out_of_range("SpriteManager: invalid SpriteID");
    return *mSprites[id];
}

/// @brief Returns the atlas rectangle for an id.
/// @throws std::out_of_range when the id is not registered.
const sf::IntRect& SpriteManager::GetTextureRect(SpriteID id) const {
    if (!IsValid(id)) throw std::out_of_range("SpriteManager: invalid SpriteID");
    return mRects[id];
}

} // namespace ECSEngine
