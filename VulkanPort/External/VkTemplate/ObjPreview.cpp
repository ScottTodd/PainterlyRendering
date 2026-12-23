#include "ObjPreview.hpp"
#include "ObjModel.hpp"

#include <iostream>
#include <utility>

MeshData loadObjPreview(const std::filesystem::path& path) {
    auto source = painterly::loadObjModel(path);
    MeshData preview;
    preview.vertices.reserve(source.vertices.size());
    for (const auto& vertex : source.vertices) {
        preview.vertices.push_back({
            {vertex.position[0], vertex.position[1], vertex.position[2]},
            {0.35f, 0.7f, 0.95f},
            {vertex.normal[0], vertex.normal[1], vertex.normal[2]},
            {vertex.uv[0], vertex.uv[1]},
        });
    }
    preview.indices = std::move(source.indices);
    preview.hasUVs = source.hasUVs;
    std::cout << "Loaded " << path << ": " << source.sourcePositionCount
              << " source positions, " << preview.vertices.size() << " unified vertices, "
              << preview.indices.size() / 3 << " triangles, "
              << preview.indices.size() << " indices.\n";
    return preview;
}
