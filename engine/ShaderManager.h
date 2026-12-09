#pragma once

#include <memory>
#include <stdexcept>
#include <string>
#include <unordered_map>

#include <SFML/Graphics/Shader.hpp>

namespace ECSEngine {

class ShaderManager {
public:
    /**
     * @brief Loads a fragment shader and stores it under a scene-local name.
     * Re-registering a name replaces the previous shader and invalidates
     * pointers returned for that name.
     * @param shaderPath Path to the fragment shader file.
     * @param shaderName Non-empty name used by GetShader.
     * @throws std::invalid_argument when shaderName is empty.
     * @throws std::runtime_error when the shader cannot be loaded.
     */
    void RegisterShader(const std::string& shaderPath, const std::string& shaderName) {
        if (shaderName.empty()) throw std::invalid_argument("Shader name cannot be empty");
        auto shader = std::make_unique<sf::Shader>();
        if (!shader->loadFromFile(shaderPath, sf::Shader::Type::Fragment))
            throw std::runtime_error("ShaderManager could not load shader: " + shaderPath);
        mShaders.insert_or_assign(shaderName, std::move(shader));
    }
    /// @brief Returns a borrowed shader pointer, or nullptr when the name is unknown.
    /// The pointer remains valid until the shader is replaced or this manager is destroyed.
    sf::Shader* GetShader(const std::string& shaderName) {
        const auto found = mShaders.find(shaderName);
        return found == mShaders.end() ? nullptr : found->second.get();
    }
    /// @brief Const overload of GetShader; the pointer is borrowed from this manager.
    const sf::Shader* GetShader(const std::string& shaderName) const {
        const auto found = mShaders.find(shaderName);
        return found == mShaders.end() ? nullptr : found->second.get();
    }

private:
    std::unordered_map<std::string, std::unique_ptr<sf::Shader>> mShaders;
};

} // namespace ECSEngine
