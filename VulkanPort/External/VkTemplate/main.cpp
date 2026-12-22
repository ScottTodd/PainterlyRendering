#include "VulkanContext.hpp"
#include <iostream>

int main() {
    try {
        VulkanContext app(1280, 720, "Rotating Vulkan Cube");
        app.run();
    }
    catch (const std::exception& e) {
        std::cerr << "Fatal Error: " << e.what() << std::endl;
        return EXIT_FAILURE;
    }

    return EXIT_SUCCESS;
}
