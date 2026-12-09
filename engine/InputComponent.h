#pragma once

#include <bitset>
#include <unordered_map>

#include "MathUtil.h"
#include "Entity.h"
#include <SFML/Graphics/Sprite.hpp>
#include <SFML/Graphics/Texture.hpp>
#include <SFML/Window/Keyboard.hpp>

namespace ECSEngine {

//-----------------------------------------------------------------------
/**
 * @brief Per-entity keyboard state for the current and previous frame.
 *
 * ECSEngine::ProcessEvents copies keydown into lastKeydown at the start of
 * every frame, then applies the window's key events to keydown. Systems can
 * therefore detect a fresh press by checking keydown[key] && !lastKeydown[key].
 */
//-----------------------------------------------------------------------
struct InputComponent {
    InputComponent(EntityID whichEntity) : entity(whichEntity) {}
    EntityID entity;
    std::bitset<sf::Keyboard::ScancodeCount> keydown;
    std::bitset<sf::Keyboard::ScancodeCount> lastKeydown;
};

}  // namespace ECSEngine
