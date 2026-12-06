#pragma once

#include <cstdint>
#include <glm/mat4x4.hpp>
#include "../Entity.hpp"

namespace mvel
{
    struct RenderItem
    {
        Entity entity;
        glm::mat4 modelMatrix;
        uint32_t pipelineID;
        uint32_t modelID;
        // std::span<const MeshItem> meshes;
    };
}
