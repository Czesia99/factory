#pragma once

#include "vkapi/Buffer.h"

#include <cstdint>

namespace mvel
{
    struct Mesh
    {
        Buffer vertexBuffer;
        Buffer indexBuffer;
        uint32_t indexCount = 0;
    };
}
