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
        std::optional<std::string> preferredDeviceName = std::nullopt,
        const MeshData* startupMesh = nullptr);
    ~VulkanContext();
    void run();

private:
    void init(const std::optional<std::string>& preferredDeviceName, const MeshData* startupMesh);
    void drawFrame();
    void initImGui();
    const char* drawSettings();
    void switchGeometry(const char* geometry);
    void frameObjPreview();
    void cleanup();

    uint32_t width, height;
    const char* title;
    uint32_t currentFrame = 0;

    GLFWwindow* window = nullptr;

    VulkanWindow* vulkanWindow = nullptr;
    VulkanInstance* instance = nullptr;
    VulkanDevice* device = nullptr;
    VulkanSwapchain* swapchain = nullptr;
    VulkanRenderPass* renderPass = nullptr;
    VulkanFramebuffer* framebuffer = nullptr;
    VulkanPipeline* pipeline = nullptr;
    VulkanCommand* command = nullptr;
    VulkanSync* sync = nullptr;
    Camera* camera = nullptr;
    Timer* timer = nullptr;
    std::unique_ptr<Mesh> mesh;
    glm::mat4 previewTransform{1.0f};

    // 🔥 Added for Uniform Buffers and Descriptor Sets
    std::vector<VulkanBuffer*> uniformBuffers;
    VkDescriptorPool descriptorPool = VK_NULL_HANDLE;
    std::vector<VkDescriptorSet> descriptorSets;
    painterly::ParametersController settings;
    std::string geometryError;
    bool imguiInitialized = false;
    std::string deviceName;
};
