#pragma once

#include <cstdint>
#include <string>

namespace mvel
{
    struct Material
    {
        uint32_t  diffuseID;
        uint32_t  metallicID;
        uint32_t  roughnessID;
        uint32_t  normalID;
        std::string name;
    };
}
