#define GLFW_INCLUDE_VULKAN
#include <GLFW/glfw3.h>
#include <backends/imgui_impl_glfw.h>
#include <backends/imgui_impl_vulkan.h>
#include <imgui.h>

#include "Settings/ParametersController.hpp"

#include <algorithm>
#include <array>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <iostream>
#include <optional>
#include <set>
#include <stdexcept>
#include <string>
#include <vector>

#ifndef VULKANPORT_SHADER_DIR
#define VULKANPORT_SHADER_DIR "shaders"
#endif

namespace {
constexpr uint32_t WIDTH = 1280;
constexpr uint32_t HEIGHT = 720;
const std::vector<const char*> DEVICE_EXTENSIONS = {VK_KHR_SWAPCHAIN_EXTENSION_NAME};

void check(VkResult result, const char* operation) {
    if (result != VK_SUCCESS) throw std::runtime_error(std::string(operation) + " failed (VkResult " + std::to_string(result) + ")");
}

std::vector<char> readFile(const std::string& path) {
    std::ifstream file(path, std::ios::ate | std::ios::binary);
    if (!file) throw std::runtime_error("Could not open shader: " + path);
    const auto size = static_cast<size_t>(file.tellg());
    std::vector<char> bytes(size);
    file.seekg(0);
    file.read(bytes.data(), static_cast<std::streamsize>(size));
    return bytes;
}

struct QueueFamilies {
    std::optional<uint32_t> graphics;
    std::optional<uint32_t> present;
    bool complete() const { return graphics.has_value() && present.has_value(); }
};

struct SwapSupport {
    VkSurfaceCapabilitiesKHR capabilities{};
    std::vector<VkSurfaceFormatKHR> formats;
    std::vector<VkPresentModeKHR> modes;
};

class TriangleApp {
public:
    void run() {
        initWindow();
        initVulkan();
        loop();
        cleanup();
    }

private:
    GLFWwindow* window = nullptr;
    VkInstance instance = VK_NULL_HANDLE;
    VkSurfaceKHR surface = VK_NULL_HANDLE;
    VkPhysicalDevice physicalDevice = VK_NULL_HANDLE;
    VkDevice device = VK_NULL_HANDLE;
    VkQueue graphicsQueue = VK_NULL_HANDLE;
    VkQueue presentQueue = VK_NULL_HANDLE;
    VkSwapchainKHR swapchain = VK_NULL_HANDLE;
    std::vector<VkImage> images;
    std::vector<VkImageView> imageViews;
    VkFormat imageFormat{};
    VkExtent2D extent{};
    VkRenderPass renderPass = VK_NULL_HANDLE;
    VkPipelineLayout pipelineLayout = VK_NULL_HANDLE;
    VkPipeline pipeline = VK_NULL_HANDLE;
    std::vector<VkFramebuffer> framebuffers;
    VkCommandPool commandPool = VK_NULL_HANDLE;
    std::vector<VkCommandBuffer> commands;
    std::vector<VkSemaphore> imageAvailable;
    std::vector<VkSemaphore> renderFinished;
    std::vector<VkFence> inFlight;
    size_t frame = 0;
    painterly::ParametersController settings;
    bool imguiInitialized = false;

    void initWindow() {
        if (!glfwInit()) throw std::runtime_error("Could not initialize GLFW");
        glfwWindowHint(GLFW_CLIENT_API, GLFW_NO_API);
        glfwWindowHint(GLFW_RESIZABLE, GLFW_FALSE);
        window = glfwCreateWindow(WIDTH, HEIGHT, "VulkanPort - First Triangle", nullptr, nullptr);
        if (!window) throw std::runtime_error("Could not create window");
    }

    void initVulkan() {
        createInstance();
        check(glfwCreateWindowSurface(instance, window, nullptr, &surface), "create window surface");
        pickDevice();
        createDevice();
        createSwapchain();
        createImageViews();
        createRenderPass();
        createPipeline();
        createFramebuffers();
        createCommands();
        createSync();
        initImGui();
    }

    void createInstance() {
        VkApplicationInfo app{VK_STRUCTURE_TYPE_APPLICATION_INFO};
        app.pApplicationName = "VulkanPort First Triangle";
        app.applicationVersion = VK_MAKE_VERSION(1, 0, 0);
        app.pEngineName = "PainterlyRendering";
        app.engineVersion = VK_MAKE_VERSION(1, 0, 0);
        app.apiVersion = VK_API_VERSION_1_0;
        uint32_t count = 0;
        const char** extensions = glfwGetRequiredInstanceExtensions(&count);
        if (!extensions) throw std::runtime_error("GLFW could not provide Vulkan surface extensions");
        VkInstanceCreateInfo info{VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO};
        info.pApplicationInfo = &app;
        info.enabledExtensionCount = count;
        info.ppEnabledExtensionNames = extensions;
        check(vkCreateInstance(&info, nullptr, &instance), "create Vulkan instance");
    }

    QueueFamilies queueFamilies(VkPhysicalDevice candidate) const {
        QueueFamilies result;
        uint32_t count = 0;
        vkGetPhysicalDeviceQueueFamilyProperties(candidate, &count, nullptr);
        std::vector<VkQueueFamilyProperties> families(count);
        vkGetPhysicalDeviceQueueFamilyProperties(candidate, &count, families.data());
        for (uint32_t i = 0; i < count; ++i) {
            if (families[i].queueFlags & VK_QUEUE_GRAPHICS_BIT) result.graphics = i;
            VkBool32 supported = VK_FALSE;
            vkGetPhysicalDeviceSurfaceSupportKHR(candidate, i, surface, &supported);
            if (supported) result.present = i;
            if (result.complete()) break;
        }
        return result;
    }

    bool hasExtensions(VkPhysicalDevice candidate) const {
        uint32_t count = 0;
        vkEnumerateDeviceExtensionProperties(candidate, nullptr, &count, nullptr);
        std::vector<VkExtensionProperties> available(count);
        vkEnumerateDeviceExtensionProperties(candidate, nullptr, &count, available.data());
        std::set<std::string> missing(DEVICE_EXTENSIONS.begin(), DEVICE_EXTENSIONS.end());
        for (const auto& extension : available) missing.erase(extension.extensionName);
        return missing.empty();
    }

    SwapSupport swapSupport(VkPhysicalDevice candidate) const {
        SwapSupport result;
        vkGetPhysicalDeviceSurfaceCapabilitiesKHR(candidate, surface, &result.capabilities);
        uint32_t count = 0;
        vkGetPhysicalDeviceSurfaceFormatsKHR(candidate, surface, &count, nullptr);
        result.formats.resize(count);
        if (count) vkGetPhysicalDeviceSurfaceFormatsKHR(candidate, surface, &count, result.formats.data());
        vkGetPhysicalDeviceSurfacePresentModesKHR(candidate, surface, &count, nullptr);
        result.modes.resize(count);
        if (count) vkGetPhysicalDeviceSurfacePresentModesKHR(candidate, surface, &count, result.modes.data());
        return result;
    }

    void pickDevice() {
        uint32_t count = 0;
        check(vkEnumeratePhysicalDevices(instance, &count, nullptr), "enumerate Vulkan devices");
        if (!count) throw std::runtime_error("No Vulkan-capable GPU found");
        std::vector<VkPhysicalDevice> devices(count);
        vkEnumeratePhysicalDevices(instance, &count, devices.data());
        for (auto candidate : devices) {
            auto families = queueFamilies(candidate);
            auto support = swapSupport(candidate);
            if (families.complete() && hasExtensions(candidate) && !support.formats.empty() && !support.modes.empty()) {
                physicalDevice = candidate;
                return;
            }
        }
        throw std::runtime_error("No GPU supports graphics, presentation, and the swapchain extension");
    }

    void createDevice() {
        const auto families = queueFamilies(physicalDevice);
        const std::set<uint32_t> unique = {*families.graphics, *families.present};
        const float priority = 1.0f;
        std::vector<VkDeviceQueueCreateInfo> queues;
        for (uint32_t family : unique) {
            VkDeviceQueueCreateInfo queue{VK_STRUCTURE_TYPE_DEVICE_QUEUE_CREATE_INFO};
            queue.queueFamilyIndex = family;
            queue.queueCount = 1;
            queue.pQueuePriorities = &priority;
            queues.push_back(queue);
        }
        VkPhysicalDeviceFeatures features{};
        VkDeviceCreateInfo info{VK_STRUCTURE_TYPE_DEVICE_CREATE_INFO};
        info.queueCreateInfoCount = static_cast<uint32_t>(queues.size());
        info.pQueueCreateInfos = queues.data();
        info.enabledExtensionCount = static_cast<uint32_t>(DEVICE_EXTENSIONS.size());
        info.ppEnabledExtensionNames = DEVICE_EXTENSIONS.data();
        info.pEnabledFeatures = &features;
        check(vkCreateDevice(physicalDevice, &info, nullptr, &device), "create logical device");
        vkGetDeviceQueue(device, *families.graphics, 0, &graphicsQueue);
        vkGetDeviceQueue(device, *families.present, 0, &presentQueue);
    }

    void createSwapchain() {
        auto support = swapSupport(physicalDevice);
        auto format = support.formats.front();
        for (const auto& available : support.formats) {
            if (available.format == VK_FORMAT_B8G8R8A8_SRGB && available.colorSpace == VK_COLOR_SPACE_SRGB_NONLINEAR_KHR) { format = available; break; }
        }
        auto mode = VK_PRESENT_MODE_FIFO_KHR;
        for (auto available : support.modes) if (available == VK_PRESENT_MODE_MAILBOX_KHR) { mode = available; break; }
        extent = support.capabilities.currentExtent;
        if (extent.width == UINT32_MAX) {
            int width, height;
            glfwGetFramebufferSize(window, &width, &height);
            extent.width = std::clamp(static_cast<uint32_t>(width), support.capabilities.minImageExtent.width, support.capabilities.maxImageExtent.width);
            extent.height = std::clamp(static_cast<uint32_t>(height), support.capabilities.minImageExtent.height, support.capabilities.maxImageExtent.height);
        }
        uint32_t imageCount = support.capabilities.minImageCount + 1;
        if (support.capabilities.maxImageCount && imageCount > support.capabilities.maxImageCount) imageCount = support.capabilities.maxImageCount;
        const auto families = queueFamilies(physicalDevice);
        const uint32_t familyIndices[] = {*families.graphics, *families.present};
        VkSwapchainCreateInfoKHR info{VK_STRUCTURE_TYPE_SWAPCHAIN_CREATE_INFO_KHR};
        info.surface = surface;
        info.minImageCount = imageCount;
        info.imageFormat = format.format;
        info.imageColorSpace = format.colorSpace;
        info.imageExtent = extent;
        info.imageArrayLayers = 1;
        info.imageUsage = VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT;
        if (families.graphics != families.present) {
            info.imageSharingMode = VK_SHARING_MODE_CONCURRENT;
            info.queueFamilyIndexCount = 2;
            info.pQueueFamilyIndices = familyIndices;
        } else info.imageSharingMode = VK_SHARING_MODE_EXCLUSIVE;
        info.preTransform = support.capabilities.currentTransform;
        info.compositeAlpha = VK_COMPOSITE_ALPHA_OPAQUE_BIT_KHR;
        info.presentMode = mode;
        info.clipped = VK_TRUE;
        check(vkCreateSwapchainKHR(device, &info, nullptr, &swapchain), "create swapchain");
        vkGetSwapchainImagesKHR(device, swapchain, &imageCount, nullptr);
        images.resize(imageCount);
        vkGetSwapchainImagesKHR(device, swapchain, &imageCount, images.data());
        imageFormat = format.format;
    }

    void createImageViews() {
        imageViews.resize(images.size());
        for (size_t i = 0; i < images.size(); ++i) {
            VkImageViewCreateInfo info{VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO};
            info.image = images[i];
            info.viewType = VK_IMAGE_VIEW_TYPE_2D;
            info.format = imageFormat;
            info.components = {VK_COMPONENT_SWIZZLE_IDENTITY, VK_COMPONENT_SWIZZLE_IDENTITY, VK_COMPONENT_SWIZZLE_IDENTITY, VK_COMPONENT_SWIZZLE_IDENTITY};
            info.subresourceRange = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 1, 0, 1};
            check(vkCreateImageView(device, &info, nullptr, &imageViews[i]), "create image view");
        }
    }

    void createRenderPass() {
        VkAttachmentDescription color{};
        color.format = imageFormat;
        color.samples = VK_SAMPLE_COUNT_1_BIT;
        color.loadOp = VK_ATTACHMENT_LOAD_OP_CLEAR;
        color.storeOp = VK_ATTACHMENT_STORE_OP_STORE;
        color.stencilLoadOp = VK_ATTACHMENT_LOAD_OP_DONT_CARE;
        color.stencilStoreOp = VK_ATTACHMENT_STORE_OP_DONT_CARE;
        color.initialLayout = VK_IMAGE_LAYOUT_UNDEFINED;
        color.finalLayout = VK_IMAGE_LAYOUT_PRESENT_SRC_KHR;
        VkAttachmentReference reference{0, VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL};
        VkSubpassDescription subpass{};
        subpass.pipelineBindPoint = VK_PIPELINE_BIND_POINT_GRAPHICS;
        subpass.colorAttachmentCount = 1;
        subpass.pColorAttachments = &reference;
        VkSubpassDependency dependency{};
        dependency.srcSubpass = VK_SUBPASS_EXTERNAL;
        dependency.dstSubpass = 0;
        dependency.srcStageMask = VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT;
        dependency.dstStageMask = VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT;
        dependency.dstAccessMask = VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT;
        VkRenderPassCreateInfo info{VK_STRUCTURE_TYPE_RENDER_PASS_CREATE_INFO};
        info.attachmentCount = 1;
        info.pAttachments = &color;
        info.subpassCount = 1;
        info.pSubpasses = &subpass;
        info.dependencyCount = 1;
        info.pDependencies = &dependency;
        check(vkCreateRenderPass(device, &info, nullptr, &renderPass), "create render pass");
    }

    VkShaderModule shaderModule(const std::string& path) {
        auto code = readFile(path);
        VkShaderModuleCreateInfo info{VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO};
        info.codeSize = code.size();
        info.pCode = reinterpret_cast<const uint32_t*>(code.data());
        VkShaderModule module;
        check(vkCreateShaderModule(device, &info, nullptr, &module), "create shader module");
        return module;
    }

    void createPipeline() {
        auto vert = shaderModule(std::string(VULKANPORT_SHADER_DIR) + "/triangle.vert.spv");
        auto frag = shaderModule(std::string(VULKANPORT_SHADER_DIR) + "/triangle.frag.spv");
        VkPipelineShaderStageCreateInfo stages[2]{};
        stages[0].sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO;
        stages[0].stage = VK_SHADER_STAGE_VERTEX_BIT;
        stages[0].module = vert;
        stages[0].pName = "main";
        stages[1].sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO;
        stages[1].stage = VK_SHADER_STAGE_FRAGMENT_BIT;
        stages[1].module = frag;
        stages[1].pName = "main";
        VkPipelineVertexInputStateCreateInfo vertex{VK_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_STATE_CREATE_INFO};
        VkPipelineInputAssemblyStateCreateInfo assembly{VK_STRUCTURE_TYPE_PIPELINE_INPUT_ASSEMBLY_STATE_CREATE_INFO};
        assembly.topology = VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST;
        VkViewport viewport{0.0f, 0.0f, static_cast<float>(extent.width), static_cast<float>(extent.height), 0.0f, 1.0f};
        VkRect2D scissor{{0, 0}, extent};
        VkPipelineViewportStateCreateInfo viewportState{VK_STRUCTURE_TYPE_PIPELINE_VIEWPORT_STATE_CREATE_INFO};
        viewportState.viewportCount = 1;
        viewportState.pViewports = &viewport;
        viewportState.scissorCount = 1;
        viewportState.pScissors = &scissor;
        VkPipelineRasterizationStateCreateInfo raster{VK_STRUCTURE_TYPE_PIPELINE_RASTERIZATION_STATE_CREATE_INFO};
        raster.polygonMode = VK_POLYGON_MODE_FILL;
        raster.lineWidth = 1.0f;
        raster.cullMode = VK_CULL_MODE_NONE;
        raster.frontFace = VK_FRONT_FACE_COUNTER_CLOCKWISE;
        VkPipelineMultisampleStateCreateInfo multisample{VK_STRUCTURE_TYPE_PIPELINE_MULTISAMPLE_STATE_CREATE_INFO};
        multisample.rasterizationSamples = VK_SAMPLE_COUNT_1_BIT;
        VkPipelineColorBlendAttachmentState blend{};
        blend.colorWriteMask = VK_COLOR_COMPONENT_R_BIT | VK_COLOR_COMPONENT_G_BIT | VK_COLOR_COMPONENT_B_BIT | VK_COLOR_COMPONENT_A_BIT;
        VkPipelineColorBlendStateCreateInfo blendState{VK_STRUCTURE_TYPE_PIPELINE_COLOR_BLEND_STATE_CREATE_INFO};
        blendState.attachmentCount = 1;
        blendState.pAttachments = &blend;
        VkPipelineLayoutCreateInfo layout{VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO};
        check(vkCreatePipelineLayout(device, &layout, nullptr, &pipelineLayout), "create pipeline layout");
        VkGraphicsPipelineCreateInfo info{VK_STRUCTURE_TYPE_GRAPHICS_PIPELINE_CREATE_INFO};
        info.stageCount = 2;
        info.pStages = stages;
        info.pVertexInputState = &vertex;
        info.pInputAssemblyState = &assembly;
        info.pViewportState = &viewportState;
        info.pRasterizationState = &raster;
        info.pMultisampleState = &multisample;
        info.pColorBlendState = &blendState;
        info.layout = pipelineLayout;
        info.renderPass = renderPass;
        info.subpass = 0;
        const auto result = vkCreateGraphicsPipelines(device, VK_NULL_HANDLE, 1, &info, nullptr, &pipeline);
        vkDestroyShaderModule(device, frag, nullptr);
        vkDestroyShaderModule(device, vert, nullptr);
        check(result, "create graphics pipeline");
    }

    void createFramebuffers() {
        framebuffers.resize(imageViews.size());
        for (size_t i = 0; i < imageViews.size(); ++i) {
            VkFramebufferCreateInfo info{VK_STRUCTURE_TYPE_FRAMEBUFFER_CREATE_INFO};
            info.renderPass = renderPass;
            info.attachmentCount = 1;
            info.pAttachments = &imageViews[i];
            info.width = extent.width;
            info.height = extent.height;
            info.layers = 1;
            check(vkCreateFramebuffer(device, &info, nullptr, &framebuffers[i]), "create framebuffer");
        }
    }

    void createCommands() {
        const auto families = queueFamilies(physicalDevice);
        VkCommandPoolCreateInfo pool{VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO};
        pool.flags = VK_COMMAND_POOL_CREATE_RESET_COMMAND_BUFFER_BIT;
        pool.queueFamilyIndex = *families.graphics;
        check(vkCreateCommandPool(device, &pool, nullptr, &commandPool), "create command pool");
        commands.resize(framebuffers.size());
        VkCommandBufferAllocateInfo allocation{VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO};
        allocation.commandPool = commandPool;
        allocation.level = VK_COMMAND_BUFFER_LEVEL_PRIMARY;
        allocation.commandBufferCount = static_cast<uint32_t>(commands.size());
        check(vkAllocateCommandBuffers(device, &allocation, commands.data()), "allocate command buffers");
    }

    void initImGui() {
        IMGUI_CHECKVERSION();
        ImGui::CreateContext();
        ImGui::StyleColorsDark();
        if (!ImGui_ImplGlfw_InitForVulkan(window, true))
            throw std::runtime_error("initialize ImGui GLFW backend failed");

        const auto families = queueFamilies(physicalDevice);
        ImGui_ImplVulkan_InitInfo info{};
        info.ApiVersion = VK_API_VERSION_1_0;
        info.Instance = instance;
        info.PhysicalDevice = physicalDevice;
        info.Device = device;
        info.QueueFamily = *families.graphics;
        info.Queue = graphicsQueue;
        info.DescriptorPoolSize = 1000;
        info.MinImageCount = static_cast<uint32_t>(images.size());
        info.ImageCount = static_cast<uint32_t>(images.size());
        info.PipelineInfoMain.RenderPass = renderPass;
        info.PipelineInfoMain.Subpass = 0;
        info.PipelineInfoMain.MSAASamples = VK_SAMPLE_COUNT_1_BIT;
        if (!ImGui_ImplVulkan_Init(&info))
            throw std::runtime_error("initialize ImGui Vulkan backend failed");
        imguiInitialized = true;
    }

    void drawSettings() {
        ImGui::SetNextWindowPos(ImVec2(16.0f, 16.0f), ImGuiCond_Always);
        ImGui::SetNextWindowSize(ImVec2(500.0f, 680.0f), ImGuiCond_Always);
        ImGui::Begin("Painterly settings");
        constexpr const char* geometries[] = {"sphere", "bunny", "teapot", "quad", "bounce"};
        int geometryIndex = 0;
        for (int i = 0; i < 5; ++i) {
            if (settings.geometry == geometries[i]) geometryIndex = i;
        }
        if (ImGui::Combo("Geometry", &geometryIndex, geometries, 5))
            settings.geometry = geometries[geometryIndex];
        ImGui::SliderFloat("Border", &settings.borderSize, 0.0f, 0.25f);
        ImGui::SliderFloat("Ambient", &settings.ambient, 0.0f, 1.0f);

        for (size_t i = 0; i < settings.layers.size(); ++i) {
            auto& layer = settings.layers[i];
            const std::string label = "Layer " + std::to_string(i + 1);
            if (ImGui::TreeNode(label.c_str())) {
                ImGui::Checkbox("Enabled", &layer.enabled);
                ImGui::SliderInt("Stroke count", &layer.strokeCount, 0, 15000);
                ImGui::SliderFloat("Stroke size", &layer.strokeSize, 0.04f, 0.4f);
                ImGui::Checkbox("Rotate strokes", &layer.enableRotation);
                ImGui::SliderFloat("Curve", &layer.curveFactor, 0.0f, 2.0f);
                ImGui::SliderFloat2("Hue range", layer.hue.data(), 0.0f, 1.0f);
                ImGui::SliderFloat2("Saturation range", layer.saturation.data(), 0.0f, 1.0f);
                ImGui::SliderFloat2("Luminance range", layer.luminance.data(), 0.0f, 1.0f);
                ImGui::SliderFloat("Specular amount", &layer.specularIntensity, 0.0f, 10.0f);
                ImGui::SliderFloat("Specular power", &layer.specularPower, 0.0f, 10.0f);
                ImGui::SliderFloat("Specular minimum", &layer.specularMin, 0.0f, 10.0f);
                ImGui::SliderFloat("Specular fade", &layer.specularFadeIn, 0.0f, 5.0f);
                ImGui::TreePop();
            }
        }

        for (size_t i = 0; i < settings.lights.size(); ++i) {
            auto& light = settings.lights[i];
            const std::string label = "Light " + std::to_string(i + 1);
            if (ImGui::TreeNode(label.c_str())) {
                ImGui::Checkbox("Enabled", &light.enabled);
                ImGui::SliderFloat("Latitude", &light.latitudeDegrees, -90.0f, 90.0f);
                ImGui::SliderFloat("Longitude", &light.longitudeDegrees, -180.0f, 180.0f);
                ImGui::SliderFloat("Hue", &light.hue, 0.0f, 1.0f);
                ImGui::SliderFloat("Saturation", &light.saturation, 0.0f, 1.0f);
                ImGui::SliderFloat("Luminance", &light.luminance, 0.0f, 5.0f);
                ImGui::TreePop();
            }
        }
        ImGui::TextWrapped("Controls currently update the settings model. The triangle demo shader does not use these values yet.");
        ImGui::End();
    }

    void recordFrame(uint32_t imageIndex) {
        const auto command = commands[imageIndex];
        check(vkResetCommandBuffer(command, 0), "reset command buffer");
        VkCommandBufferBeginInfo begin{VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO};
        check(vkBeginCommandBuffer(command, &begin), "begin command buffer");
        VkClearValue clear{};
        clear.color = {{0.035f, 0.045f, 0.07f, 1.0f}};
        VkRenderPassBeginInfo pass{VK_STRUCTURE_TYPE_RENDER_PASS_BEGIN_INFO};
        pass.renderPass = renderPass;
        pass.framebuffer = framebuffers[imageIndex];
        pass.renderArea = {{0, 0}, extent};
        pass.clearValueCount = 1;
        pass.pClearValues = &clear;
        vkCmdBeginRenderPass(command, &pass, VK_SUBPASS_CONTENTS_INLINE);
        vkCmdBindPipeline(command, VK_PIPELINE_BIND_POINT_GRAPHICS, pipeline);
        vkCmdDraw(command, 3, 1, 0, 0);
        ImGui_ImplVulkan_RenderDrawData(ImGui::GetDrawData(), command);
        vkCmdEndRenderPass(command);
        check(vkEndCommandBuffer(command), "record command buffer");
    }

    void createSync() {
        imageAvailable.resize(images.size());
        renderFinished.resize(images.size());
        inFlight.resize(images.size());
        VkSemaphoreCreateInfo semaphore{VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO};
        VkFenceCreateInfo fence{VK_STRUCTURE_TYPE_FENCE_CREATE_INFO};
        fence.flags = VK_FENCE_CREATE_SIGNALED_BIT;
        for (size_t i = 0; i < images.size(); ++i) {
            check(vkCreateSemaphore(device, &semaphore, nullptr, &imageAvailable[i]), "create semaphore");
            check(vkCreateSemaphore(device, &semaphore, nullptr, &renderFinished[i]), "create semaphore");
            check(vkCreateFence(device, &fence, nullptr, &inFlight[i]), "create fence");
        }
    }

    void drawFrame() {
        check(vkWaitForFences(device, 1, &inFlight[frame], VK_TRUE, UINT64_MAX), "wait for frame");
        uint32_t imageIndex;
        check(vkAcquireNextImageKHR(device, swapchain, UINT64_MAX, imageAvailable[frame], VK_NULL_HANDLE, &imageIndex), "acquire swapchain image");
        check(vkResetFences(device, 1, &inFlight[frame]), "reset frame fence");
        recordFrame(imageIndex);
        VkPipelineStageFlags waitStage = VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT;
        VkSubmitInfo submit{VK_STRUCTURE_TYPE_SUBMIT_INFO};
        submit.waitSemaphoreCount = 1;
        submit.pWaitSemaphores = &imageAvailable[frame];
        submit.pWaitDstStageMask = &waitStage;
        submit.commandBufferCount = 1;
        submit.pCommandBuffers = &commands[imageIndex];
        submit.signalSemaphoreCount = 1;
        submit.pSignalSemaphores = &renderFinished[frame];
        check(vkQueueSubmit(graphicsQueue, 1, &submit, inFlight[frame]), "submit draw command");
        VkPresentInfoKHR present{VK_STRUCTURE_TYPE_PRESENT_INFO_KHR};
        present.waitSemaphoreCount = 1;
        present.pWaitSemaphores = &renderFinished[frame];
        present.swapchainCount = 1;
        present.pSwapchains = &swapchain;
        present.pImageIndices = &imageIndex;
        check(vkQueuePresentKHR(presentQueue, &present), "present rendered frame");
        frame = (frame + 1) % inFlight.size();
    }

    void loop() {
        while (!glfwWindowShouldClose(window)) {
            glfwPollEvents();
            ImGui_ImplVulkan_NewFrame();
            ImGui_ImplGlfw_NewFrame();
            ImGui::NewFrame();
            drawSettings();
            ImGui::Render();
            drawFrame();
        }
        vkDeviceWaitIdle(device);
    }

    void cleanup() {
        if (device != VK_NULL_HANDLE) {
            vkDeviceWaitIdle(device);
            if (imguiInitialized) {
                ImGui_ImplVulkan_Shutdown();
                ImGui_ImplGlfw_Shutdown();
                ImGui::DestroyContext();
                imguiInitialized = false;
            }
            for (size_t i = 0; i < inFlight.size(); ++i) {
                vkDestroyFence(device, inFlight[i], nullptr);
                vkDestroySemaphore(device, renderFinished[i], nullptr);
                vkDestroySemaphore(device, imageAvailable[i], nullptr);
            }
            if (commandPool) vkDestroyCommandPool(device, commandPool, nullptr);
            for (auto framebuffer : framebuffers) vkDestroyFramebuffer(device, framebuffer, nullptr);
            if (pipeline) vkDestroyPipeline(device, pipeline, nullptr);
            if (pipelineLayout) vkDestroyPipelineLayout(device, pipelineLayout, nullptr);
            if (renderPass) vkDestroyRenderPass(device, renderPass, nullptr);
            for (auto view : imageViews) vkDestroyImageView(device, view, nullptr);
            if (swapchain) vkDestroySwapchainKHR(device, swapchain, nullptr);
            vkDestroyDevice(device, nullptr);
        }
        if (surface) vkDestroySurfaceKHR(instance, surface, nullptr);
        if (instance) vkDestroyInstance(instance, nullptr);
        if (window) glfwDestroyWindow(window);
        glfwTerminate();
    }
};
}

int main() {
    try {
        TriangleApp app;
        app.run();
    } catch (const std::exception& error) {
        std::cerr << "VulkanPort: " << error.what() << '\n';
        return EXIT_FAILURE;
    }
    return EXIT_SUCCESS;
}
