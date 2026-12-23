#include "VulkanSync.hpp"
#include <stdexcept>

// Constructor: create semaphores and fences
VulkanSync::VulkanSync(VkDevice device, size_t maxFramesInFlight, size_t swapchainImageCount)
    : device(device), maxFrames(maxFramesInFlight),
      imageAvailableSemaphores(maxFramesInFlight), renderFinishedSemaphores(swapchainImageCount),
      inFlightFences(maxFramesInFlight), imageFences(swapchainImageCount) {
    try {
        createSyncObjects();
    } catch (...) {
        release();
        throw;
    }
}

// Destructor: cleanup sync objects
VulkanSync::~VulkanSync() {
    release();
}

void VulkanSync::release() noexcept {
    for (auto semaphore : imageAvailableSemaphores) vkDestroySemaphore(device, semaphore, nullptr);
    for (auto semaphore : renderFinishedSemaphores) vkDestroySemaphore(device, semaphore, nullptr);
    for (auto fence : inFlightFences) vkDestroyFence(device, fence, nullptr);
}

// Create Vulkan semaphores and fences
void VulkanSync::createSyncObjects() {
    VkSemaphoreCreateInfo semaphoreInfo{};
    semaphoreInfo.sType = VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO;

    VkFenceCreateInfo fenceInfo{};
    fenceInfo.sType = VK_STRUCTURE_TYPE_FENCE_CREATE_INFO;
    fenceInfo.flags = VK_FENCE_CREATE_SIGNALED_BIT; // Start signaled so first frame doesn't wait

    for (size_t i = 0; i < maxFrames; ++i) {
        if (vkCreateSemaphore(device, &semaphoreInfo, nullptr, &imageAvailableSemaphores[i]) != VK_SUCCESS ||
            vkCreateFence(device, &fenceInfo, nullptr, &inFlightFences[i]) != VK_SUCCESS) {
            throw std::runtime_error("Failed to create synchronization objects!");
        }
    }
    for (auto& semaphore : renderFinishedSemaphores) {
        if (vkCreateSemaphore(device, &semaphoreInfo, nullptr, &semaphore) != VK_SUCCESS) {
            throw std::runtime_error("Failed to create a presentation semaphore");
        }
    }
}

// Wait for fence of a given frame
void VulkanSync::waitForFrame(size_t frameIndex) const {
    if (vkWaitForFences(device, 1, &inFlightFences[frameIndex], VK_TRUE, UINT64_MAX) != VK_SUCCESS) {
        throw std::runtime_error("Failed to wait for the frame fence");
    }
}

// Reset fence after usage
void VulkanSync::resetFence(size_t frameIndex) const {
    if (vkResetFences(device, 1, &inFlightFences[frameIndex]) != VK_SUCCESS) {
        throw std::runtime_error("Failed to reset the frame fence");
    }
}

void VulkanSync::waitForImage(size_t imageIndex) const {
    const VkFence fence = imageFences[imageIndex];
    if (fence && vkWaitForFences(device, 1, &fence, VK_TRUE, UINT64_MAX) != VK_SUCCESS) {
        throw std::runtime_error("Failed to wait for the swapchain image fence");
    }
}

void VulkanSync::trackImageSubmission(size_t imageIndex, size_t frameIndex) {
    imageFences[imageIndex] = inFlightFences[frameIndex];
}

// Accessors
VkSemaphore VulkanSync::getImageAvailableSemaphore(size_t frameIndex) const {
    return imageAvailableSemaphores[frameIndex];
}

VkSemaphore VulkanSync::getRenderFinishedSemaphore(size_t imageIndex) const {
    return renderFinishedSemaphores[imageIndex];
}

VkFence VulkanSync::getInFlightFence(size_t frameIndex) const {
    return inFlightFences[frameIndex];
}
