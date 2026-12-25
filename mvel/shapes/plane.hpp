#pragma once
#include <mvel/Vertex.hpp>
#include <mvel/shapes/shape.hpp>

#include <cstdint>
#include <vector>

namespace mvel
{
    inline const std::vector<Vertex> plane_vertices = {
        // Top (+Y)
        {{-1.0f,  1.0f,  1.0f}, {0.0f, 1.0f, 0.0f}, {0.0f, 1.0f}},
        {{ 1.0f,  1.0f,  1.0f}, {0.0f, 1.0f, 0.0f}, {1.0f, 1.0f}},
        {{ 1.0f,  1.0f, -1.0f}, {0.0f, 1.0f, 0.0f}, {1.0f, 0.0f}},
        {{-1.0f,  1.0f, -1.0f}, {0.0f, 1.0f, 0.0f}, {0.0f, 0.0f}},
    };

    inline const std::vector<uint32_t> plane_indices = {
        0, 1, 2,
        0, 2, 3,
    };

    inline const Shape plane {
        "mvel_plane",
        plane_vertices,
        plane_indices
    };

    inline uint32_t planeID {};
}
