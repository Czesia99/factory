#pragma once
#include <mvel/Vertex.hpp>

#include <cstdint>
#include <vector>

namespace mvel
{
    inline const std::vector<Vertex> boxVertices = {
        {.pos = {-1.0f, -1.0f, -1.0f}},
        {.pos = { 1.0f, -1.0f, -1.0f}},
        {.pos = { 1.0f,  1.0f, -1.0f}},
        {.pos = {-1.0f,  1.0f, -1.0f}},
        {.pos = {-1.0f, -1.0f,  1.0f}},
        {.pos = { 1.0f, -1.0f,  1.0f}},
        {.pos = { 1.0f,  1.0f,  1.0f}},
        {.pos = {-1.0f,  1.0f,  1.0f}},
    };

    inline const std::vector<uint32_t> boxIndices = {
        0, 1,  1, 2,  2, 3,  3, 0,
        4, 5,  5, 6,  6, 7,  7, 4,
        0, 4,  1, 5,  2, 6,  3, 7,
    };
}
