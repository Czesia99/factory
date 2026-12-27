#pragma once

#include <cstdint>
#include <optional>
#include <glm/mat4x4.hpp>
#include <mvel/MaterialOverrides.hpp>
#include "../Entity.hpp"

namespace mvel
{
    struct RenderItem
    {
        Entity entity;
        glm::mat4 modelMatrix;
        std::optional<uint32_t> pipelineID;
        uint32_t modelID;
        MaterialOverrides materialOverrides;
    };
}
