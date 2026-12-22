#pragma once

#include <vulkan/vulkan.h>
#include <vector>
#include <string>
#include <optional>
#include <GLFW/glfw3.h>
#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>

#include "VulkanWindow.hpp"
#include "VulkanInstance.hpp"
#include "VulkanDevice.hpp"
#include "VulkanSwapChain.hpp"
#include "VulkanRenderPass.hpp"
#include "VulkanFrameBuffer.hpp"
#include "VulkanPipeline.hpp"
#include "VulkanCommand.hpp"
#include "VulkanSync.hpp"
#include "Camera.hpp"
#include "Timer.hpp"
#include "Mesh.hpp"
#include "VulkanBuffer.hpp"
#include "../../Settings/ParametersController.hpp"

constexpr uint32_t MAX_FRAMES_IN_FLIGHT = 2;


class VulkanContext {
public:
    VulkanContext(uint32_t width, uint32_t height, const char* title,
        std::optional<std::string> preferredDeviceName = std::nullopt);
    ~VulkanContext();
    void run();

private:
    void init(const std::optional<std::string>& preferredDeviceName);
    void drawFrame();
    void initImGui();
    void drawSettings();
    void cleanup();

    uint32_t width, height;
    const char* title;
    uint32_t currentFrame = 0;

    GLFWwindow* window;

    VulkanWindow* vulkanWindow;
    VulkanInstance* instance;
    VulkanDevice* device;
    VulkanSwapchain* swapchain;
    VulkanRenderPass* renderPass;
    VulkanFramebuffer* framebuffer;
    VulkanPipeline* pipeline;
    VulkanCommand* command;
    VulkanSync* sync;
    Camera* camera;
    Timer* timer;
    Mesh* mesh;

    // 🔥 Added for Uniform Buffers and Descriptor Sets
    std::vector<VulkanBuffer*> uniformBuffers;
    VkDescriptorPool descriptorPool;
    std::vector<VkDescriptorSet> descriptorSets;
    painterly::ParametersController settings;
    bool imguiInitialized = false;
    std::string deviceName;
};
