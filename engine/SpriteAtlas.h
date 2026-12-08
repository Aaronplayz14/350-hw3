#pragma once

#include <fstream>
#include <iterator>
#include <regex>
#include <stdexcept>
#include <string>
#include <unordered_map>

#include "SpriteManager.h"

namespace ECSEngine {

/** Reads SpriteSheetGen frame metadata and exposes both source frame names
 * and stable semantic aliases as SpriteIDs in a scene's SpriteManager. */
class SpriteAtlas {
public:
    SpriteAtlas(SpriteManager& sprites, const std::string& imagePath,
                const std::string& metadataPath, const std::string& catalogPath) {
        const std::string metadata = ReadFile(metadataPath);
        const std::regex framePattern(
            R"REGEX("([^"]+)"\s*:\s*\{\s*"frame"\s*:\s*\{\s*"x"\s*:\s*(\d+)\s*,\s*"y"\s*:\s*(\d+)\s*,\s*"w"\s*:\s*(\d+)\s*,\s*"h"\s*:\s*(\d+))REGEX");
        for (std::sregex_iterator it(metadata.begin(), metadata.end(), framePattern), end;
             it != end; ++it) {
            const std::smatch& match = *it;
            const std::string frameName = match[1].str();
            const Rect source(std::stof(match[2].str()), std::stof(match[3].str()),
                              std::stof(match[4].str()), std::stof(match[5].str()));
            mSpriteIDs.emplace(frameName, sprites.RegisterTexture(imagePath, source));
        }
        if (mSpriteIDs.empty())
            throw std::runtime_error("SpriteAtlas found no frames in: " + metadataPath);

        const std::string catalog = ReadFile(catalogPath);
        const std::regex aliasPattern(R"REGEX("([^"]+)"\s*:\s*"([^"]+)")REGEX");
        for (std::sregex_iterator it(catalog.begin(), catalog.end(), aliasPattern), end;
             it != end; ++it) {
            const std::string alias = (*it)[1].str();
            const std::string frameName = (*it)[2].str();
            const auto frame = mSpriteIDs.find(frameName);
            if (frame == mSpriteIDs.end())
                throw std::runtime_error("SpriteAtlas alias '" + alias +
                                         "' refers to missing frame '" + frameName + "'");
            mSpriteIDs.emplace(alias, frame->second);
        }
    }

    [[nodiscard]] SpriteID Get(const std::string& name) const {
        const auto found = mSpriteIDs.find(name);
        if (found == mSpriteIDs.end())
            throw std::out_of_range("SpriteAtlas has no sprite named '" + name + "'");
        return found->second;
    }

    [[nodiscard]] bool Contains(const std::string& name) const {
        return mSpriteIDs.find(name) != mSpriteIDs.end();
    }

    [[nodiscard]] std::size_t GetSpriteCount() const { return mSpriteIDs.size(); }

private:
    static std::string ReadFile(const std::string& path) {
        std::ifstream file(path);
        if (!file)
            throw std::runtime_error("SpriteAtlas could not open: " + path);
        return std::string(std::istreambuf_iterator<char>(file),
                           std::istreambuf_iterator<char>());
    }

    std::unordered_map<std::string, SpriteID> mSpriteIDs;
};

}  // namespace ECSEngine
