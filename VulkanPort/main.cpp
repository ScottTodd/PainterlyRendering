#include "External/VkTemplate/VulkanContext.hpp"
#include "ObjModel.hpp"

#include <cstdlib>
#include <exception>
#include <iostream>
#include <string_view>
#include <utility>

int main(int argc, char** argv) {
    if (argc != 1 && (argc != 3 || std::string_view(argv[1]) != "--model")) {
        std::cerr << "Usage: VulkanPort [--model PATH.obj]\n";
        return EXIT_FAILURE;
    }
    try {
        std::optional<MeshData> preview;
        std::string title = "Rotating Vulkan Cube";
        if (argc == 3) {
            const std::filesystem::path path(argv[2]);
            auto source = painterly::loadObjModel(path);
            preview.emplace();
            preview->vertices.reserve(source.vertices.size());
            for (const auto& vertex : source.vertices) {
                preview->vertices.push_back({
                    {vertex.position[0], vertex.position[1], vertex.position[2]},
                    {0.35f, 0.7f, 0.95f},
                    {vertex.normal[0], vertex.normal[1], vertex.normal[2]},
                    {vertex.uv[0], vertex.uv[1]},
                });
            }
            preview->indices = std::move(source.indices);
            preview->hasUVs = source.hasUVs;
            title = "Vulkan OBJ Preview - " + path.filename().string();
            std::cout << "Loaded " << path << ": " << source.sourcePositionCount
                      << " source positions, " << source.vertices.size() << " unified vertices, "
                      << preview->indices.size() / 3 << " triangles, "
                      << preview->indices.size() << " indices.\n";
        }
        VulkanContext app(1280, 720, title.c_str(), std::nullopt, preview ? &*preview : nullptr);
        preview.reset();
        app.run();
    } catch (const std::exception& error) {
        std::cerr << "VulkanPort: " << error.what() << '\n';
        return EXIT_FAILURE;
    }
    return EXIT_SUCCESS;
}
