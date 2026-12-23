#include "VulkanContext.hpp"
#include "Input.hpp"
#include "Utils.hpp"
#include "CubeMesh.hpp"
#include "ObjPreview.hpp"
#include <backends/imgui_impl_glfw.h>
#include <backends/imgui_impl_vulkan.h>
#include <imgui.h>
#include <algorithm>
#include <stdexcept>
#include <iostream>
#include <glm/gtc/matrix_transform.hpp>

struct MVP {
    glm::mat4 model;
    glm::mat4 view;
    glm::mat4 proj;
};

namespace {

glm::mat4 objPreviewTransform(const std::vector<Vertex>& vertices) {
    glm::dvec3 minimum(vertices.front().position);
    glm::dvec3 maximum = minimum;
    for (const auto& vertex : vertices) {
        minimum = glm::min(minimum, glm::dvec3(vertex.position));
        maximum = glm::max(maximum, glm::dvec3(vertex.position));
    }
    const glm::dvec3 center = (minimum + maximum) * 0.5;
    const double radius = glm::length(maximum - center);
    const double scale = 0.9 / std::max(radius, 1e-6);
    const auto framing = glm::translate(glm::dmat4(1.0), -center * scale);
    return glm::mat4(glm::scale(framing, glm::dvec3(scale)));
}

} // namespace

VulkanContext::VulkanContext(uint32_t w, uint32_t h, const char* t,
    std::optional<std::string> preferredDeviceName, const MeshData* startupMesh)
    : width(w), height(h), title(t) {
    try {
        init(preferredDeviceName, startupMesh);
    } catch (...) {
        cleanup();
        throw;
    }
}

VulkanContext::~VulkanContext() {
    cleanup();
}

void VulkanContext::init(const std::optional<std::string>& preferredDeviceName,
                         const MeshData* startupMesh) {
    LOG_INFO("Initializing Vulkan Context...");

    vulkanWindow = new VulkanWindow(width, height, title);
    window = vulkanWindow->getGLFWWindow();
    Input::init(window);

    // Keep validation optional so the demo runs without the SDK validation layer.
    instance = new VulkanInstance(false);
    vulkanWindow->createAndGetSurface(instance->getInstance());

    device = new VulkanDevice(instance->getInstance(), vulkanWindow->getSurface(), preferredDeviceName);
    if (startupMesh) {
        mesh = std::make_unique<Mesh>(device->getDevice(), device->getPhysicalDevice(),
            startupMesh->vertices, startupMesh->indices, startupMesh->hasUVs);
        previewTransform = objPreviewTransform(startupMesh->vertices);
        settings.geometry = "Startup OBJ";
    } else {
        mesh = std::make_unique<CubeMesh>(device->getDevice(), device->getPhysicalDevice());
        settings.geometry = "Cube";
    }
    std::cout << "Uploaded " << mesh->getVertexCount() << " vertices and "
              << mesh->getIndexCount() << " indices (UVs "
              << (mesh->hasUVs() ? "present" : "absent") << ").\n";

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

    if (vkCreateDescriptorPool(device->getDevice(), &poolInfo, nullptr, &descriptorPool) != VK_SUCCESS) {
        descriptorPool = VK_NULL_HANDLE;
        throw std::runtime_error("Failed to create descriptor pool");
    }

    // Create Descriptor Sets
    std::vector<VkDescriptorSetLayout> layouts(MAX_FRAMES_IN_FLIGHT, pipeline->getDescriptorSetLayout());

    VkDescriptorSetAllocateInfo allocInfo{};
    allocInfo.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO;
    allocInfo.descriptorPool = descriptorPool;
    allocInfo.descriptorSetCount = MAX_FRAMES_IN_FLIGHT;
    allocInfo.pSetLayouts = layouts.data();

    descriptorSets.resize(MAX_FRAMES_IN_FLIGHT);
    if (vkAllocateDescriptorSets(device->getDevice(), &allocInfo, descriptorSets.data()) != VK_SUCCESS) {
        throw std::runtime_error("Failed to allocate descriptor sets");
    }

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

    sync = new VulkanSync(device->getDevice(), MAX_FRAMES_IN_FLIGHT,
        swapchain->getImageViews().size());
    camera = new Camera(45.0f, width / (float)height, 0.1f, 100.0f);
    if (startupMesh) frameObjPreview();
    timer = new Timer();
    initImGui();

    LOG_INFO("Vulkan Context Initialized.");
}

void VulkanContext::run() {
    while (!vulkanWindow->shouldClose()) {
        vulkanWindow->pollEvents();
        timer->update();
        ImGui_ImplVulkan_NewFrame();
        ImGui_ImplGlfw_NewFrame();
        ImGui::NewFrame();
        const char* requestedGeometry = drawSettings();
        ImGui::Render();
        if (requestedGeometry) switchGeometry(requestedGeometry);
        drawFrame();
    }

}

void VulkanContext::initImGui() {
    IMGUI_CHECKVERSION();
    ImGui::CreateContext();
    ImGui::StyleColorsDark();
    if (!ImGui_ImplGlfw_InitForVulkan(window, true)) {
        ImGui::DestroyContext();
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
        ImGui_ImplGlfw_Shutdown();
        ImGui::DestroyContext();
        throw std::runtime_error("Failed to initialize ImGui Vulkan backend");
    }
    imguiInitialized = true;
}

void VulkanContext::frameObjPreview() {
    // Make room for the settings panel on the left in OBJ previews.
    camera->setPosition({-0.45f, 0.0f, 3.0f});
    camera->setTarget({-0.45f, 0.0f, 0.0f});
}

void VulkanContext::switchGeometry(const char* geometry) {
    try {
        std::string selected(geometry);
        const auto path = std::filesystem::path(VULKAN_MODEL_PREVIEW_DIR) / (selected + ".obj");
        const auto previewTitle = "Vulkan OBJ Preview - " + path.filename().string();
        const auto data = loadObjPreview(path);
        auto candidate = std::make_unique<Mesh>(device->getDevice(), device->getPhysicalDevice(),
            data.vertices, data.indices, data.hasUVs);
        const auto framing = objPreviewTransform(data.vertices);

        // All older submissions may reference the current mesh. Finish them
        // before replacing it, and before drawFrame resets the next fence.
        const VkResult result = vkDeviceWaitIdle(device->getDevice());
        if (result != VK_SUCCESS) {
            throw std::runtime_error("device idle wait failed (" + std::to_string(result) + ")");
        }

        mesh.swap(candidate);
        previewTransform = framing;
        if (settings.geometry == "Cube") frameObjPreview();
        settings.geometry.swap(selected);
        glfwSetWindowTitle(window, previewTitle.c_str());
        geometryError.clear();
    } catch (const std::exception& error) {
        geometryError = std::string("Could not display ") + geometry + ": " + error.what();
        LOG_ERROR(geometryError);
        return;
    }
    LOG_INFO("Displaying " << settings.geometry << ": " << mesh->getVertexCount()
        << " vertices, " << mesh->getIndexCount() << " indices");
}

const char* VulkanContext::drawSettings() {
    ImGui::SetNextWindowPos(ImVec2(16.0f, 16.0f), ImGuiCond_Always);
    ImGui::SetNextWindowSize(ImVec2(500.0f, 680.0f), ImGuiCond_Always);
    ImGui::Begin("Painterly settings");

    constexpr const char* geometries[] = {"sphere", "bunny", "teapot", "quad"};
    const char* requestedGeometry = nullptr;
    if (ImGui::BeginCombo("Geometry", settings.geometry.c_str())) {
        for (const char* geometry : geometries) {
            const bool active = settings.geometry == geometry;
            if (ImGui::Selectable(geometry, active) && !active) requestedGeometry = geometry;
            if (active) ImGui::SetItemDefaultFocus();
        }
        ImGui::Selectable("bounce (simulation unavailable)", false, ImGuiSelectableFlags_Disabled);
        ImGui::EndCombo();
    }
    if (!geometryError.empty()) ImGui::TextWrapped("%s", geometryError.c_str());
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

    ImGui::TextWrapped("The preview uses only the Geometry setting.");
    ImGui::Separator();
    ImGui::Text("Running on: %s", deviceName.c_str());
    ImGui::End();
    return requestedGeometry;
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

    if (result != VK_SUCCESS && result != VK_SUBOPTIMAL_KHR) {
        throw std::runtime_error("Failed to acquire swapchain image: " + std::to_string(result));
    }
    sync->waitForImage(imageIndex);
    float elapsedTime = timer->getTimeSinceStart();
    float angle = glm::radians(elapsedTime * 45.0f); // 45 degrees/sec

    // Update uniform buffer (MVP)
    MVP mvp{};
    mvp.model = glm::rotate(glm::mat4(1.0f), angle, glm::vec3(0.0f, 1.0f, 0.0f))
        * previewTransform;
    mvp.view = camera->getViewMatrix();
    mvp.proj = camera->getProjectionMatrix();
    uniformBuffers[frameIndex]->copyData(&mvp, sizeof(MVP));

    command->recordCommandBuffer(
        imageIndex,
        mesh.get(),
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

    VkSemaphore signalSemaphores[] = { sync->getRenderFinishedSemaphore(imageIndex) };
    submitInfo.signalSemaphoreCount = 1;
    submitInfo.pSignalSemaphores = signalSemaphores;

    sync->resetFence(frameIndex);
    result = vkQueueSubmit(device->getGraphicsQueue(), 1, &submitInfo, sync->getInFlightFence(frameIndex));
    if (result != VK_SUCCESS) {
        throw std::runtime_error("Failed to submit indexed draw: " + std::to_string(result));
    }
    sync->trackImageSubmission(imageIndex, frameIndex);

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
    } else if (result != VK_SUCCESS) {
        throw std::runtime_error("Failed to present swapchain image: " + std::to_string(result));
    }

    currentFrame = (currentFrame + 1) % MAX_FRAMES_IN_FLIGHT;
}

void VulkanContext::cleanup() {
    LOG_INFO("Cleaning up...");

    if (device) vkDeviceWaitIdle(device->getDevice());

    if (imguiInitialized) {
        ImGui_ImplVulkan_Shutdown();
        ImGui_ImplGlfw_Shutdown();
        ImGui::DestroyContext();
    }
    delete command;
    mesh.reset();
    if (descriptorPool) vkDestroyDescriptorPool(device->getDevice(), descriptorPool, nullptr);
    for (auto buf : uniformBuffers) {
        delete buf;
    }

    delete camera;
    delete timer;
    delete sync;
    delete pipeline;
    delete framebuffer;
    delete renderPass;
    delete swapchain;
    delete device;
    

    // 🔽 Manually destroy surface if not handled in VulkanWindow
    if (instance && vulkanWindow->getSurface()) {
        vkDestroySurfaceKHR(instance->getInstance(), vulkanWindow->getSurface(), nullptr);
    }

    delete vulkanWindow;
    delete instance;

}
