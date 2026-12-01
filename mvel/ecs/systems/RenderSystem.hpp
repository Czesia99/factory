#pragma once

#include "RenderItem.hpp"

#include "../SystemManager.hpp"
#include "../Coordinator.hpp"
#include <mvel/ecs/components/RenderComponent.hpp>
#include <mvel/ecs/components/Transform.hpp>

namespace mvel
{
    class RenderSystem : public System
    {
        public:
            void Update(Coordinator& coordinator);
            const std::vector<RenderItem>& items() const { return renderItems; }

        private:
            std::vector<RenderItem> renderItems;
    };
}
