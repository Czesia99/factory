#pragma once

#include "RenderItem.hpp"

#include <mvel/ecs/SystemManager.hpp>
#include <mvel/ecs/Coordinator.hpp>

#include <vector>

namespace mvel
{
    class RenderSystem : public System
    {
        public:
            void Update(Coordinator& coordinator);
            std::vector<RenderItem>& items() { return renderItems; }

        private:
            std::vector<RenderItem> renderItems;
    };
}
