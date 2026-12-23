#pragma once

#include <vulkan/vulkan.h>
#include <vector>

class VulkanSync {
public:
    VulkanSync(VkDevice device, size_t maxFramesInFlight, size_t swapchainImageCount);
    ~VulkanSync();

    VkSemaphore getImageAvailableSemaphore(size_t frameIndex) const;
    VkSemaphore getRenderFinishedSemaphore(size_t imageIndex) const;
    VkFence getInFlightFence(size_t frameIndex) const;

    void waitForFrame(size_t frameIndex) const;
    void resetFence(size_t frameIndex) const;
    void waitForImage(size_t imageIndex) const;
    void trackImageSubmission(size_t imageIndex, size_t frameIndex);

private:
    VkDevice device;
    size_t maxFrames;

    std::vector<VkSemaphore> imageAvailableSemaphores;
    std::vector<VkSemaphore> renderFinishedSemaphores;
    std::vector<VkFence> inFlightFences;
    std::vector<VkFence> imageFences;

    void createSyncObjects();
    void release() noexcept;
};
