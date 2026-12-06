#pragma once

#include <cstdint>
#include <vector>
#include <string>
#include <mvel/Vertex.hpp>

namespace mvel
{
    struct Shape
    {
        std::string name;
        std::vector<Vertex> vertices;
        std::vector<uint32_t> indices;
    };
}
