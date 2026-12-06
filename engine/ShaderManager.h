#pragma once

#include <memory>
#include <stdexcept>
#include <string>
#include <unordered_map>

#include <SFML/Graphics/Shader.hpp>

namespace ECSEngine {

class ShaderManager {
public:
    void RegisterShader(const std::string& shaderPath, const std::string& shaderName) {
        if (shaderName.empty()) throw std::invalid_argument("Shader name cannot be empty");
        auto shader = std::make_unique<sf::Shader>();
        if (!shader->loadFromFile(shaderPath, sf::Shader::Type::Fragment))
            throw std::runtime_error("ShaderManager could not load shader: " + shaderPath);
        mShaders.insert_or_assign(shaderName, std::move(shader));
    }
    sf::Shader* GetShader(const std::string& shaderName) {
        const auto found = mShaders.find(shaderName);
        return found == mShaders.end() ? nullptr : found->second.get();
    }
    const sf::Shader* GetShader(const std::string& shaderName) const {
        const auto found = mShaders.find(shaderName);
        return found == mShaders.end() ? nullptr : found->second.get();
    }

private:
    std::unordered_map<std::string, std::unique_ptr<sf::Shader>> mShaders;
};

} // namespace ECSEngine
