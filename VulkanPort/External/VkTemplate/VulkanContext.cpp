#include "VulkanContext.hpp"
#include "Input.hpp"
#include "Utils.hpp"
#include "CubeMesh.hpp"
#include <backends/imgui_impl_glfw.h>
#include <backends/imgui_impl_vulkan.h>
#include <imgui.h>
#include <stdexcept>
#include <iostream>
#include <glm/gtc/matrix_transform.hpp>

struct MVP {
    glm::mat4 model;
    glm::mat4 view;
    glm::mat4 proj;
};

VulkanContext::VulkanContext(uint32_t w, uint32_t h, const char* t,
    std::optional<std::string> preferredDeviceName)
    : width(w), height(h), title(t) {
    init(preferredDeviceName);
}

VulkanContext::~VulkanContext() {
    cleanup();
}

void VulkanContext::init(const std::optional<std::string>& preferredDeviceName) {
    LOG_INFO("Initializing Vulkan Context...");

    vulkanWindow = new VulkanWindow(width, height, title);
    window = vulkanWindow->getGLFWWindow();
    Input::init(window);

    // Keep validation optional so the demo runs without the SDK validation layer.
    instance = new VulkanInstance(false);
    vulkanWindow->createAndGetSurface(instance->getInstance());

    device = new VulkanDevice(instance->getInstance(), vulkanWindow->getSurface(), preferredDeviceName);
    VkPhysicalDeviceProperties physicalDeviceProperties{};
    vkGetPhysicalDeviceProperties(device->getPhysicalDevice(), &physicalDeviceProperties);
    deviceName = physicalDeviceProperties.deviceName;
    swapchain = new VulkanSwapchain(device->getPhysicalDevice(), device->getDevice(), vulkanWindow->getSurface(), width, height);
    renderPass = new VulkanRenderPass(device->getDevice(), swapchain->getImageFormat());
    framebuffer = new VulkanFramebuffer(device->getDevice(), renderPass->get(), swapchain->getImageViews(), swapchain->getExtent());

    pipeline = new VulkanPipeline(
        device->getDevice(),
        swapchain->getExtent(),
        renderPass->get(),
        std::string(VULKAN_CUBE_SHADER_DIR) + "/vert.spv",
        std::string(VULKAN_CUBE_SHADER_DIR) + "/frag.spv"
    );

    // Create Uniform Buffers
    VkDeviceSize bufferSize = sizeof(MVP);
    uniformBuffers.resize(MAX_FRAMES_IN_FLIGHT);
    for (size_t i = 0; i < MAX_FRAMES_IN_FLIGHT; ++i) {
        uniformBuffers[i] = new VulkanBuffer(
            device->getDevice(),
            device->getPhysicalDevice(),
            bufferSize,
            VK_BUFFER_USAGE_UNIFORM_BUFFER_BIT,
            VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT
        );
    }

    // Create Descriptor Pool
    VkDescriptorPoolSize poolSize{};
    poolSize.type = VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER;
    poolSize.descriptorCount = static_cast<uint32_t>(MAX_FRAMES_IN_FLIGHT);

    VkDescriptorPoolCreateInfo poolInfo{};
    poolInfo.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO;
    poolInfo.poolSizeCount = 1;
    poolInfo.pPoolSizes = &poolSize;
    poolInfo.maxSets = MAX_FRAMES_IN_FLIGHT;

    VK_CHECK(vkCreateDescriptorPool(device->getDevice(), &poolInfo, nullptr, &descriptorPool));

    // Create Descriptor Sets
    std::vector<VkDescriptorSetLayout> layouts(MAX_FRAMES_IN_FLIGHT, pipeline->getDescriptorSetLayout());

    VkDescriptorSetAllocateInfo allocInfo{};
    allocInfo.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO;
    allocInfo.descriptorPool = descriptorPool;
    allocInfo.descriptorSetCount = MAX_FRAMES_IN_FLIGHT;
    allocInfo.pSetLayouts = layouts.data();

    descriptorSets.resize(MAX_FRAMES_IN_FLIGHT);
    VK_CHECK(vkAllocateDescriptorSets(device->getDevice(), &allocInfo, descriptorSets.data()));

    for (size_t i = 0; i < MAX_FRAMES_IN_FLIGHT; ++i) {
        VkDescriptorBufferInfo bufferInfo{};
        bufferInfo.buffer = uniformBuffers[i]->getBuffer();
        bufferInfo.offset = 0;
        bufferInfo.range = bufferSize;

        VkWriteDescriptorSet descriptorWrite{};
        descriptorWrite.sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET;
        descriptorWrite.dstSet = descriptorSets[i];
        descriptorWrite.dstBinding = 0;
        descriptorWrite.dstArrayElement = 0;
        descriptorWrite.descriptorType = VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER;
        descriptorWrite.descriptorCount = 1;
        descriptorWrite.pBufferInfo = &bufferInfo;

        vkUpdateDescriptorSets(device->getDevice(), 1, &descriptorWrite, 0, nullptr);
    }

    command = new VulkanCommand(
        device->getDevice(),
        device->getGraphicsQueueFamilyIndex(),
        renderPass->get(),
        swapchain->getExtent(),
        framebuffer->getFramebuffers(),
        pipeline->get()
    );

    sync = new VulkanSync(device->getDevice(), MAX_FRAMES_IN_FLIGHT);
    initImGui();
    camera = new Camera(45.0f, width / (float)height, 0.1f, 100.0f);
    timer = new Timer();
    mesh = new CubeMesh(device->getDevice(), device->getPhysicalDevice());

    LOG_INFO("Vulkan Context Initialized.");
}

void VulkanContext::run() {
    while (!vulkanWindow->shouldClose()) {
        vulkanWindow->pollEvents();
        timer->update();
        ImGui_ImplVulkan_NewFrame();
        ImGui_ImplGlfw_NewFrame();
        ImGui::NewFrame();
        drawSettings();
        ImGui::Render();
        drawFrame();
    }

    vkDeviceWaitIdle(device->getDevice());

    if (imguiInitialized) {
        ImGui_ImplVulkan_Shutdown();
        ImGui_ImplGlfw_Shutdown();
        ImGui::DestroyContext();
        imguiInitialized = false;
    }
}

void VulkanContext::initImGui() {
    IMGUI_CHECKVERSION();
    ImGui::CreateContext();
    ImGui::StyleColorsDark();
    if (!ImGui_ImplGlfw_InitForVulkan(window, true)) {
        throw std::runtime_error("Failed to initialize ImGui GLFW backend");
    }

    ImGui_ImplVulkan_InitInfo info{};
    info.ApiVersion = VK_API_VERSION_1_3;
    info.Instance = instance->getInstance();
    info.PhysicalDevice = device->getPhysicalDevice();
    info.Device = device->getDevice();
    info.QueueFamily = device->getGraphicsQueueFamilyIndex();
    info.Queue = device->getGraphicsQueue();
    info.DescriptorPoolSize = 1000;
    info.MinImageCount = static_cast<uint32_t>(swapchain->getImageViews().size());
    info.ImageCount = static_cast<uint32_t>(swapchain->getImageViews().size());
    info.PipelineInfoMain.RenderPass = renderPass->get();
    info.PipelineInfoMain.Subpass = 0;
    info.PipelineInfoMain.MSAASamples = VK_SAMPLE_COUNT_1_BIT;
    if (!ImGui_ImplVulkan_Init(&info)) {
        throw std::runtime_error("Failed to initialize ImGui Vulkan backend");
    }
    imguiInitialized = true;
}

void VulkanContext::drawSettings() {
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

    ImGui::TextWrapped("These controls update the painterly settings model. The cube shader does not use them yet.");
    ImGui::Separator();
    ImGui::Text("Running on: %s", deviceName.c_str());
    ImGui::End();
}

void VulkanContext::drawFrame() {
    size_t frameIndex = currentFrame;

    sync->waitForFrame(frameIndex);

    uint32_t imageIndex;
    VkResult result = vkAcquireNextImageKHR(
        device->getDevice(),
        swapchain->getSwapchain(),
        UINT64_MAX,
        sync->getImageAvailableSemaphore(frameIndex),
        VK_NULL_HANDLE,
        &imageIndex
    );

    if (result == VK_ERROR_OUT_OF_DATE_KHR) {
        LOG_WARN("Swapchain out of date — skipping frame.");
        return;
    }

    sync->resetFence(frameIndex);
    float elapsedTime = timer->getTimeSinceStart();
    float angle = glm::radians(elapsedTime * 45.0f); // 45 degrees/sec

    // Update uniform buffer (MVP)
    MVP mvp{};
    mvp.model = glm::rotate(glm::mat4(1.0f), angle, glm::vec3(0.0f, 1.0f, 0.0f));
    mvp.view = camera->getViewMatrix();
    mvp.proj = camera->getProjectionMatrix();
    uniformBuffers[frameIndex]->copyData(&mvp, sizeof(MVP));

    command->recordCommandBuffer(
        imageIndex,
        mesh,
        camera,
        pipeline->getLayout(),
        descriptorSets[frameIndex]
    );

    VkSubmitInfo submitInfo{};
    submitInfo.sType = VK_STRUCTURE_TYPE_SUBMIT_INFO;

    VkSemaphore waitSemaphores[] = { sync->getImageAvailableSemaphore(frameIndex) };
    VkPipelineStageFlags waitStages[] = { VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT };
    submitInfo.waitSemaphoreCount = 1;
    submitInfo.pWaitSemaphores = waitSemaphores;
    submitInfo.pWaitDstStageMask = waitStages;

    VkCommandBuffer cmd = command->getCommandBuffer(imageIndex);
    submitInfo.commandBufferCount = 1;
    submitInfo.pCommandBuffers = &cmd;

    VkSemaphore signalSemaphores[] = { sync->getRenderFinishedSemaphore(frameIndex) };
    submitInfo.signalSemaphoreCount = 1;
    submitInfo.pSignalSemaphores = signalSemaphores;

    VK_CHECK(vkQueueSubmit(device->getGraphicsQueue(), 1, &submitInfo, sync->getInFlightFence(frameIndex)));

    VkPresentInfoKHR presentInfo{};
    presentInfo.sType = VK_STRUCTURE_TYPE_PRESENT_INFO_KHR;
    presentInfo.waitSemaphoreCount = 1;
    presentInfo.pWaitSemaphores = signalSemaphores;
    VkSwapchainKHR swapchains[] = { swapchain->getSwapchain() };
    presentInfo.swapchainCount = 1;
    presentInfo.pSwapchains = swapchains;
    presentInfo.pImageIndices = &imageIndex;

    result = vkQueuePresentKHR(device->getPresentQueue(), &presentInfo);
    if (result == VK_ERROR_OUT_OF_DATE_KHR || result == VK_SUBOPTIMAL_KHR) {
        LOG_WARN("Swapchain suboptimal or outdated — recreate needed");
    }

    currentFrame = (currentFrame + 1) % MAX_FRAMES_IN_FLIGHT;
}

void VulkanContext::cleanup() {
    LOG_INFO("Cleaning up...");

    vkDeviceWaitIdle(device->getDevice());

    for (auto buf : uniformBuffers) {
        delete buf;
    }

    vkDestroyDescriptorPool(device->getDevice(), descriptorPool, nullptr);

    delete mesh;
    delete camera;
    delete timer;
    delete sync;
    delete command;
    delete pipeline;
    delete framebuffer;
    delete renderPass;
    delete swapchain;
    delete device;
    

    // 🔽 Manually destroy surface if not handled in VulkanWindow
    vkDestroySurfaceKHR(instance->getInstance(), vulkanWindow->getSurface(), nullptr);

    delete vulkanWindow;
    delete instance;

    glfwTerminate();
}
