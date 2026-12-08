#pragma once

#include <fstream>
#include <sstream>
#include <stdexcept>
#include <string>
#include <unordered_map>
#include <utility>
#include <vector>

#include "MathUtil.h"

namespace RollingGame {

struct CourseTileDefinition {
    std::string texture;
    ECSEngine::Rect source;
    ECSEngine::Rect collision;
};

struct CourseTile {
    char symbol;
    ECSEngine::Point2D position;
};

struct CourseMap {
    ECSEngine::Point2D origin;
    ECSEngine::Point2D tileSize;
    ECSEngine::Point2D playerMarker;
    ECSEngine::Point2D goalMarker;
    int columns = 0;
    int rows = 0;
    float bottom = 0.0f;
    std::unordered_map<char, CourseTileDefinition> dictionary;
    std::vector<CourseTile> terrain;
};

inline CourseMap LoadCourseMap(const std::string& path) {
    using ECSEngine::Point2D;

    std::ifstream file(path);
    if (!file) throw std::runtime_error("Could not open course map: " + path);

    std::string label;
    int version = 0;
    if (!(file >> label >> version) || label != "dictionary" || version != 2)
        throw std::runtime_error("Invalid course dictionary header in: " + path);

    CourseMap course{};
    Point2D origin;
    int columns = 0;
    int rows = 0;
    std::string line;
    std::getline(file, line);
    while (std::getline(file, line)) {
        std::istringstream entry(line);
        if (!(entry >> label)) continue;
        if (label == "map") {
            std::string originLabel, tileLabel, sizeLabel;
            if (!(entry >> originLabel >> origin.x >> origin.y
                        >> tileLabel >> course.tileSize.x >> course.tileSize.y
                        >> sizeLabel >> columns >> rows) ||
                originLabel != "origin" || tileLabel != "tile" || sizeLabel != "size" ||
                course.tileSize.x <= 0 || course.tileSize.y <= 0 || columns <= 0 || rows <= 0)
                throw std::runtime_error("Invalid course map header in: " + path);
            break;
        }

        CourseTileDefinition tile;
        if (label.size() != 1 ||
            !(entry >> tile.texture >> tile.source.topLeft.x >> tile.source.topLeft.y
                    >> tile.source.width >> tile.source.height
                    >> tile.collision.topLeft.x >> tile.collision.topLeft.y
                    >> tile.collision.width >> tile.collision.height))
            throw std::runtime_error("Invalid course dictionary entry in: " + path + " (" + line + ")");
        // Older course dictionaries use this spelling for the shared atlas.
        if (tile.texture == "atlus.png") tile.texture = "atlas.png";
        if (!course.dictionary.emplace(label.front(), std::move(tile)).second)
            throw std::runtime_error("Duplicate course dictionary entry in: " + path + " (" + line + ")");
    }
    if (rows == 0) throw std::runtime_error("Missing course map header in: " + path);
    course.origin = origin;
    course.columns = columns;
    course.rows = rows;
    course.bottom = origin.y + rows * course.tileSize.y;

    bool foundPlayer = false;
    bool foundGoal = false;
    for (int row = 0; row < rows; ++row) {
        if (!std::getline(file, line))
            throw std::runtime_error("Missing course map row in: " + path);
        if (!line.empty() && line.back() == '\r') line.pop_back();
        if (line.size() != static_cast<std::size_t>(columns))
            throw std::runtime_error("Invalid course map row width in: " + path);

        for (int column = 0; column < columns; ++column) {
            const char symbol = line[column];
            if (symbol == '.') continue;
            if (!course.dictionary.contains(symbol))
                throw std::runtime_error("Undefined course tile in: " + path + " (" + symbol + ")");

            const Point2D position = origin + Point2D(column * course.tileSize.x, row * course.tileSize.y);
            if (symbol == 'P') {
                if (foundPlayer) throw std::runtime_error("Duplicate player marker in: " + path);
                course.playerMarker = position;
                foundPlayer = true;
            } else if (symbol == 'F') {
                if (foundGoal) throw std::runtime_error("Duplicate goal marker in: " + path);
                course.goalMarker = position;
                foundGoal = true;
            } else {
                course.terrain.push_back({symbol, position});
            }
        }
    }
    if (!foundPlayer || !foundGoal)
        throw std::runtime_error("Missing player or goal marker in: " + path);
    return course;
}

} // namespace RollingGame
