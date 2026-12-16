#pragma once

#include <cstdint>
#include <glm/mat4x4.hpp>
#include <mvel/MaterialOverrides.hpp>
#include "../Entity.hpp"

namespace mvel
{
    struct RenderItem
    {
        Entity entity;
        glm::mat4 modelMatrix;
        uint32_t pipelineID;
        uint32_t modelID;
        MaterialOverrides materialOverrides;
        // std::span<const MeshItem> meshes;
    };
}
