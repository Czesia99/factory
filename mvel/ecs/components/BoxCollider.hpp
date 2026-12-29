#pragma once


#include <glm/vec3.hpp>

namespace mvel
{
    struct BoxCollider
    {
        glm::vec3 center{0.0f};
        glm::vec3 size{1.0f};
        glm::vec3 halfExtents() const
        {
            return size * 0.5f;
        }
    };
}
