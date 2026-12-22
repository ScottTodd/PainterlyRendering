#include "External/VkTemplate/VulkanContext.hpp"

#include <cstdlib>
#include <exception>
#include <iostream>

// fetch your device via vulkaninfo --summary
// will change it later
#define device_name "NVIDIA GeForce MX150"

int main() {
    try {
        VulkanContext app(1280, 720, "Rotating Vulkan Cube");
        app.run();
    } catch (const std::exception& error) {
        std::cerr << "VulkanPort: " << error.what() << '\n';
        return EXIT_FAILURE;
    }
    return EXIT_SUCCESS;
}
