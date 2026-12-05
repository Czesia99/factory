#pragma once
#include <mvel/shapes/shape.hpp>

namespace mvel
{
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
}
