#pragma once

#include "RenderItem.hpp"
#include <vector>
#include <mvel/ecs/Coordinator.hpp>

namespace mvel
{
    class BoxColliderSystem : public System
    {
        public:
            void AppendDebugItems(Coordinator& coordinator, std::vector<RenderItem>& items, uint32_t boxModelID) const;

    };
}
