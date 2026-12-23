#include "External/VkTemplate/VulkanContext.hpp"
#include "External/VkTemplate/ObjPreview.hpp"

#include <cstdlib>
#include <exception>
#include <iostream>
#include <string_view>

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
            preview = loadObjPreview(path);
            title = "Vulkan OBJ Preview - " + path.filename().string();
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
