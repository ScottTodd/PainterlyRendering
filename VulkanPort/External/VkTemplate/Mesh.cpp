#include "Mesh.hpp"
#include <algorithm>
#include <cstddef>
#include <limits>
#include <stdexcept>
#include <type_traits>

static_assert(std::is_standard_layout_v<Vertex>);

// Vertex input binding for Vulkan pipeline
VkVertexInputBindingDescription Vertex::getBindingDescription() {
    VkVertexInputBindingDescription binding{};
    binding.binding = 0;
    binding.stride = sizeof(Vertex);
    binding.inputRate = VK_VERTEX_INPUT_RATE_VERTEX;
    return binding;
}

// Describe layout of Vertex attributes (e.g., position)
std::vector<VkVertexInputAttributeDescription> Vertex::getAttributeDescriptions() {
    return {
        {0, 0, VK_FORMAT_R32G32B32_SFLOAT, offsetof(Vertex, position)},
        {1, 0, VK_FORMAT_R32G32B32_SFLOAT, offsetof(Vertex, color)},
        {2, 0, VK_FORMAT_R32G32B32_SFLOAT, offsetof(Vertex, normal)},
        {3, 0, VK_FORMAT_R32G32_SFLOAT, offsetof(Vertex, uv)},
    };
}


// Constructor: Upload vertex and index data to GPU buffers
Mesh::Mesh(VkDevice device,
    VkPhysicalDevice physicalDevice,
    const std::vector<Vertex>& vertices,
    const std::vector<uint32_t>& indices, bool hasUVs)
    : vertexCount(vertices.size()), uvPresent(hasUVs) {
    if (vertices.empty() || indices.empty() || indices.size() % 3 != 0 ||
        indices.size() > std::numeric_limits<uint32_t>::max() ||
        std::any_of(indices.begin(), indices.end(),
            [&](uint32_t index) { return index >= vertices.size(); })) {
        throw std::invalid_argument("Invalid indexed triangle mesh");
    }
    indexCount = static_cast<uint32_t>(indices.size());

    VkDeviceSize vertexSize = sizeof(Vertex) * vertices.size();
    vertexBuffer = std::make_unique<VulkanBuffer>(
        device, physicalDevice,
        vertexSize,
        VK_BUFFER_USAGE_VERTEX_BUFFER_BIT,
        VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT
    );
    vertexBuffer->copyData(vertices.data(), vertexSize);

    VkDeviceSize indexSize = sizeof(uint32_t) * indices.size();
    indexBuffer = std::make_unique<VulkanBuffer>(
        device, physicalDevice,
        indexSize,
        VK_BUFFER_USAGE_INDEX_BUFFER_BIT,
        VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT
    );
    indexBuffer->copyData(indices.data(), indexSize);
}

// Bind vertex and index buffers for drawing
void Mesh::bind(VkCommandBuffer commandBuffer) const {
    VkBuffer vertexBuf = vertexBuffer->getBuffer();
    VkDeviceSize offset = 0;
    vkCmdBindVertexBuffers(commandBuffer, 0, 1, &vertexBuf, &offset);
    vkCmdBindIndexBuffer(commandBuffer, indexBuffer->getBuffer(), 0, VK_INDEX_TYPE_UINT32);
}

// Issue draw command for the mesh
void Mesh::draw(VkCommandBuffer commandBuffer) const {
    vkCmdDrawIndexed(commandBuffer, indexCount, 1, 0, 0, 0);
}
