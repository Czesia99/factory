#pragma once

#include <vulkan/vulkan.hpp>

#define GLM_ENABLE_EXPERIMENTAL
#include <glm/glm.hpp>
#include <glm/gtx/hash.hpp>

#include <array>
#include <cstddef>
#include <functional>

namespace mvel
{
    struct Vertex
    {
        glm::vec3 pos;
        glm::vec3 normal;
        glm::vec2 texCoord;
        glm::vec4 tangent;

        static vk::VertexInputBindingDescription getBindingDescription() {
            return { 0, sizeof(Vertex), vk::VertexInputRate::eVertex };
        }

        static std::array<vk::VertexInputAttributeDescription, 4> getAttributeDescriptions() {
            return {
                vk::VertexInputAttributeDescription({0, 0, vk::Format::eR32G32B32Sfloat, offsetof(Vertex, pos)}),
                vk::VertexInputAttributeDescription({1, 0, vk::Format::eR32G32B32Sfloat, offsetof(Vertex, normal)}),
                vk::VertexInputAttributeDescription({2, 0, vk::Format::eR32G32Sfloat, offsetof(Vertex, texCoord)}),
                vk::VertexInputAttributeDescription({3, 0, vk::Format::eR32G32B32A32Sfloat, offsetof(Vertex, tangent)})
            };
        }

        bool operator==(const Vertex& other) const
        {
            return pos == other.pos && normal == other.normal && texCoord == other.texCoord && tangent == other.tangent;
        }
    };
}

template<>
struct std::hash<mvel::Vertex>
{
    size_t operator()(mvel::Vertex const& vertex) const
    {
        size_t h1 = std::hash<glm::vec3>()(vertex.pos);
        size_t h2 = std::hash<glm::vec3>()(vertex.normal);
        size_t h3 = std::hash<glm::vec2>()(vertex.texCoord);

        return ((h1 ^ (h2 << 1)) >> 1) ^ (h3 << 1);
    }
};
