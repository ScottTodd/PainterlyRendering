#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <vector>

namespace painterly {

struct ModelVertex {
    std::array<float, 3> position;
    std::array<float, 3> normal;
    std::array<float, 2> uv{};
};

struct ObjModel {
    std::size_t sourcePositionCount{};
    bool hasUVs{};
    std::vector<ModelVertex> vertices;
    std::vector<std::uint32_t> indices;
};

// Throws std::runtime_error with the source path on failure.
ObjModel loadObjModel(const std::filesystem::path& path);

} // namespace painterly
