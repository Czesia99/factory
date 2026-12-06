#pragma once

#include <mvel/scene/Scene.hpp>

namespace factory
{
    using namespace mvel;

    class Clouds : public Scene
    {
        private:
            Entity cube{};
            glm::vec3 boundsMin{};
            glm::vec3 boundsMax{};
        public:
            void onEnter() override;
            void onExit() override;
            void onSetup() override;
            void onUpdate(float dt) override;
    };
}
