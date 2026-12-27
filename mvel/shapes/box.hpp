#pragma once
#include <mvel/Vertex.hpp>
#include <mvel/shapes/shape.hpp>

#include <cstdint>
#include <vector>

namespace mvel
{
    inline const std::vector<Vertex> box_vertices = {
        {.pos = {-1.0f, -1.0f, -1.0f}},
        {.pos = { 1.0f, -1.0f, -1.0f}},
        {.pos = { 1.0f,  1.0f, -1.0f}},
        {.pos = {-1.0f,  1.0f, -1.0f}},
        {.pos = {-1.0f, -1.0f,  1.0f}},
        {.pos = { 1.0f, -1.0f,  1.0f}},
        {.pos = { 1.0f,  1.0f,  1.0f}},
        {.pos = {-1.0f,  1.0f,  1.0f}},
    };

    inline const std::vector<uint32_t> box_indices = {
        0, 1,  1, 2,  2, 3,  3, 0,
        4, 5,  5, 6,  6, 7,  7, 4,
        0, 4,  1, 5,  2, 6,  3, 7,
    };

    inline const Shape box
    {
        "mvel_box",
        box_vertices,
        box_indices
    };

    inline uint32_t boxID;
}
