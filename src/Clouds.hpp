#pragma once

#include <cstdint>
#include <mvel/MaterialOverrides.hpp>
#include <mvel/scene/Scene.hpp>

namespace factory
{
    using namespace mvel;

    class Clouds : public Scene
    {
        public:
            void onEnter() override;
            void onExit() override;
            void onSetup() override;
            void onUpdate(float dt) override;

        private:
            uint32_t akModelID = 0;
    };
}
