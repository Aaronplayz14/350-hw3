#pragma once

#include <array>
#include <cctype>
#include <string>

#include <SFML/Graphics/RenderWindow.hpp>
#include <SFML/Graphics/VertexArray.hpp>

namespace RollingGame {

inline std::array<unsigned char, 5> Glyph(char character) {
    switch (static_cast<char>(std::toupper(static_cast<unsigned char>(character)))) {
        case 'A': return {2, 5, 7, 5, 5};
        case 'B': return {6, 5, 6, 5, 6};
        case 'C': return {3, 4, 4, 4, 3};
        case 'D': return {6, 5, 5, 5, 6};
        case 'E': return {7, 4, 6, 4, 7};
        case 'F': return {7, 4, 6, 4, 4};
        case 'G': return {3, 4, 5, 5, 3};
        case 'H': return {5, 5, 7, 5, 5};
        case 'I': return {7, 2, 2, 2, 7};
        case 'J': return {1, 1, 1, 5, 2};
        case 'K': return {5, 5, 6, 5, 5};
        case 'L': return {4, 4, 4, 4, 7};
        case 'M': return {5, 7, 7, 5, 5};
        case 'N': return {5, 7, 7, 7, 5};
        case 'O': return {2, 5, 5, 5, 2};
        case 'P': return {6, 5, 6, 4, 4};
        case 'Q': return {2, 5, 5, 3, 1};
        case 'R': return {6, 5, 6, 5, 5};
        case 'S': return {3, 4, 2, 1, 6};
        case 'T': return {7, 2, 2, 2, 2};
        case 'U': return {5, 5, 5, 5, 7};
        case 'V': return {5, 5, 5, 5, 2};
        case 'W': return {5, 5, 7, 7, 5};
        case 'X': return {5, 5, 2, 5, 5};
        case 'Y': return {5, 5, 2, 2, 2};
        case 'Z': return {7, 1, 2, 4, 7};
        case '0': return {7, 5, 5, 5, 7};
        case '1': return {2, 6, 2, 2, 7};
        case '2': return {6, 1, 2, 4, 7};
        case '3': return {6, 1, 2, 1, 6};
        case '4': return {5, 5, 7, 1, 1};
        case '5': return {7, 4, 6, 1, 6};
        case '6': return {3, 4, 6, 5, 2};
        case '7': return {7, 1, 2, 2, 2};
        case '8': return {2, 5, 2, 5, 2};
        case '9': return {2, 5, 3, 1, 6};
        case '-': return {0, 0, 7, 0, 0};
        case ':': return {0, 2, 0, 2, 0};
        case '.': return {0, 0, 0, 0, 2};
        case '/': return {1, 1, 2, 4, 4};
        case '+': return {0, 2, 7, 2, 0};
        case '\'': return {2, 2, 0, 0, 0};
        default: return {0, 0, 0, 0, 0};
    }
}

inline void DrawPixelText(sf::RenderWindow& window, const std::string& text,
                          float centerX, float top, float pixelSize, sf::Color color,
                          sf::Color outlineColor = sf::Color::Transparent) {
    sf::VertexArray pixels(sf::PrimitiveType::Triangles);
    sf::VertexArray outline(sf::PrimitiveType::Triangles);
    const float advance = pixelSize * 4.0f;
    const float totalWidth = text.empty() ? 0.0f : advance * static_cast<float>(text.size()) - pixelSize;
    const float startX = centerX - totalWidth * 0.5f;
    const auto appendPixel = [pixelSize](sf::VertexArray& target, float left, float topY,
                                         sf::Color pixelColor) {
        const float right = left + pixelSize;
        const float bottom = topY + pixelSize;
        const std::size_t vertex = target.getVertexCount();
        target.resize(vertex + 6);
        target[vertex + 0] = {{left, topY}, pixelColor};
        target[vertex + 1] = {{right, topY}, pixelColor};
        target[vertex + 2] = {{right, bottom}, pixelColor};
        target[vertex + 3] = {{left, topY}, pixelColor};
        target[vertex + 4] = {{right, bottom}, pixelColor};
        target[vertex + 5] = {{left, bottom}, pixelColor};
    };
    constexpr std::array<std::array<int, 2>, 8> outlineOffsets = {{
        {{-1, -1}}, {{0, -1}}, {{1, -1}}, {{-1, 0}},
        {{1, 0}}, {{-1, 1}}, {{0, 1}}, {{1, 1}}
    }};

    for (std::size_t character = 0; character < text.size(); ++character) {
        const auto glyphRows = Glyph(text[character]);
        for (std::size_t row = 0; row < glyphRows.size(); ++row) {
            for (unsigned int column = 0; column < 3; ++column) {
                if ((glyphRows[row] & (1U << (2U - column))) == 0) continue;
                const float left = startX + advance * static_cast<float>(character) + pixelSize * column;
                const float topY = top + pixelSize * static_cast<float>(row);
                if (outlineColor.a > 0) {
                    for (const auto& offset : outlineOffsets) {
                        appendPixel(outline, left + pixelSize * offset[0],
                                   topY + pixelSize * offset[1], outlineColor);
                    }
                }
            }
        }
    }
    window.draw(outline);
    for (std::size_t character = 0; character < text.size(); ++character) {
        const auto glyphRows = Glyph(text[character]);
        for (std::size_t row = 0; row < glyphRows.size(); ++row) {
            for (unsigned int column = 0; column < 3; ++column) {
                if ((glyphRows[row] & (1U << (2U - column))) == 0) continue;
                const float left = startX + advance * static_cast<float>(character) + pixelSize * column;
                const float topY = top + pixelSize * static_cast<float>(row);
                appendPixel(pixels, left, topY, color);
            }
        }
    }
    window.draw(pixels);
}

} // namespace RollingGame
