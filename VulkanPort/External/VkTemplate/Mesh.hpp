#pragma once

#include <vulkan/vulkan.h>
#include <glm/glm.hpp>
#include <memory>
#include <vector>
#include "VulkanBuffer.hpp"

struct Vertex {
    glm::vec3 position;
    glm::vec3 color;
    glm::vec3 normal{0.0f};
    glm::vec2 uv{0.0f};
    static VkVertexInputBindingDescription getBindingDescription();
    static std::vector<VkVertexInputAttributeDescription> getAttributeDescriptions();
};

struct MeshData {
    std::vector<Vertex> vertices;
    std::vector<uint32_t> indices;
    bool hasUVs = false;
};

class Mesh {
public:
    Mesh(VkDevice device,
        VkPhysicalDevice physicalDevice,
        const std::vector<Vertex>& vertices,
        const std::vector<uint32_t>& indices,
        bool hasUVs = false);

    virtual ~Mesh() = default;

    void bind(VkCommandBuffer commandBuffer) const;
    void draw(VkCommandBuffer commandBuffer) const;
    size_t getVertexCount() const { return vertexCount; }
    uint32_t getIndexCount() const { return indexCount; }
    bool hasUVs() const { return uvPresent; }

private:
    std::unique_ptr<VulkanBuffer> vertexBuffer;
    std::unique_ptr<VulkanBuffer> indexBuffer;
    size_t vertexCount;
    uint32_t indexCount = 0;
    bool uvPresent;
};
