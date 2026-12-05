#pragma once

#include <vulkan/vulkan_raii.hpp>

#define GLM_ENABLE_EXPERIMENTAL
#include <glm/glm.hpp>
#include <glm/gtx/hash.hpp>

#include <cstdint>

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

    struct Shape
    {
        std::string name;
        std::vector<Vertex> vertices;
        std::vector<uint32_t> indices;
    };

    // struct Cube : Shape
    // {
    //     Cube() : Shape{"mvel_cube", cube_vertices, cube_indices}{}
    // };

    // struct Plane : Shape
    // {
    //     Plane() : Shape{"mvel_plane", plane_vertices, plane_indices}{};
    // };

    const std::vector<Vertex> cube_vertices = {
        // Right (+X)
        {{ 1.0f, -1.0f, -1.0f}, {1.0f, 0.0f, 0.0f}, {1.0f, 1.0f}},
        {{ 1.0f, -1.0f,  1.0f}, {1.0f, 0.0f, 0.0f}, {0.0f, 1.0f}},
        {{ 1.0f,  1.0f,  1.0f}, {1.0f, 0.0f, 0.0f}, {0.0f, 0.0f}},
        {{ 1.0f,  1.0f, -1.0f}, {1.0f, 0.0f, 0.0f}, {1.0f, 0.0f}},

        // Left (-X)
        {{-1.0f, -1.0f, -1.0f}, {-1.0f, 0.0f, 0.0f}, {0.0f, 1.0f}},
        {{-1.0f, -1.0f,  1.0f}, {-1.0f, 0.0f, 0.0f}, {1.0f, 1.0f}},
        {{-1.0f,  1.0f,  1.0f}, {-1.0f, 0.0f, 0.0f}, {1.0f, 0.0f}},
        {{-1.0f,  1.0f, -1.0f}, {-1.0f, 0.0f, 0.0f}, {0.0f, 0.0f}},

        // Top (+Y)
        {{-1.0f,  1.0f,  1.0f}, {0.0f, 1.0f, 0.0f}, {0.0f, 1.0f}},
        {{ 1.0f,  1.0f,  1.0f}, {0.0f, 1.0f, 0.0f}, {1.0f, 1.0f}},
        {{ 1.0f,  1.0f, -1.0f}, {0.0f, 1.0f, 0.0f}, {1.0f, 0.0f}},
        {{-1.0f,  1.0f, -1.0f}, {0.0f, 1.0f, 0.0f}, {0.0f, 0.0f}},

        // Bottom (-Y)
        {{-1.0f, -1.0f,  1.0f}, {0.0f, -1.0f, 0.0f}, {0.0f, 0.0f}},
        {{ 1.0f, -1.0f,  1.0f}, {0.0f, -1.0f, 0.0f}, {1.0f, 0.0f}},
        {{ 1.0f, -1.0f, -1.0f}, {0.0f, -1.0f, 0.0f}, {1.0f, 1.0f}},
        {{-1.0f, -1.0f, -1.0f}, {0.0f, -1.0f, 0.0f}, {0.0f, 1.0f}},

        // Front (+Z)
        {{-1.0f, -1.0f,  1.0f}, {0.0f, 0.0f,  1.0f}, {0.0f, 1.0f}},
        {{ 1.0f, -1.0f,  1.0f}, {0.0f, 0.0f,  1.0f}, {1.0f, 1.0f}},
        {{ 1.0f,  1.0f,  1.0f}, {0.0f, 0.0f,  1.0f}, {1.0f, 0.0f}},
        {{-1.0f,  1.0f,  1.0f}, {0.0f, 0.0f,  1.0f}, {0.0f, 0.0f}},

        // Back (-Z)
        {{ 1.0f, -1.0f, -1.0f}, {0.0f, 0.0f, -1.0f}, {1.0f, 1.0f}},
        {{-1.0f, -1.0f, -1.0f}, {0.0f, 0.0f, -1.0f}, {0.0f, 1.0f}},
        {{-1.0f,  1.0f, -1.0f}, {0.0f, 0.0f, -1.0f}, {0.0f, 0.0f}},
        {{ 1.0f,  1.0f, -1.0f}, {0.0f, 0.0f, -1.0f}, {1.0f, 0.0f}},
    };

    const std::vector<Vertex> plane_vertices = {
        // Top (+Y)
        {{-1.0f,  1.0f,  1.0f}, {0.0f, 1.0f, 0.0f}, {0.0f, 1.0f}},
        {{ 1.0f,  1.0f,  1.0f}, {0.0f, 1.0f, 0.0f}, {1.0f, 1.0f}},
        {{ 1.0f,  1.0f, -1.0f}, {0.0f, 1.0f, 0.0f}, {1.0f, 0.0f}},
        {{-1.0f,  1.0f, -1.0f}, {0.0f, 1.0f, 0.0f}, {0.0f, 0.0f}},
    };

    const std::vector<uint32_t> plane_indices = {
        0, 1, 2,
        0, 2, 3,
    };

    const std::vector<uint32_t> cube_indices = {
        // Front
        1,  2,  0,    0,  2,  3,
        // Back
        7,  4,  5,    5,  6,  7,
        // Left
        11, 8,  9,    9,  10, 11,
        // Right
        14, 13, 12,   12, 15, 14,
        // Top
        17, 18, 16,   19, 16, 18,
        // Bottom
        20, 23, 22,   22, 21, 20,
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
