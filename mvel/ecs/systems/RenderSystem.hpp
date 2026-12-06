#pragma once

#include "RenderItem.hpp"

#include "../SystemManager.hpp"
#include "../Coordinator.hpp"

#include <vector>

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
