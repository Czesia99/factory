#pragma once


#include <glm/vec3.hpp>

namespace mvel
{
    struct BoxCollider
    {
        // glm::vec3 boundsMin;
        // glm::vec3 boundsMax;
        glm::vec3 center;
        glm::vec3 size;
        glm::vec3 halfExtents;
    };
}
