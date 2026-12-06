#pragma once

#include <vector>
#include <mvel/ecs/Entity.hpp>
#include <mvel/scene/Camera.hpp>
#include <mvel/scene/Skybox.hpp>
#include <mvel/Light.hpp>

namespace mvel
{
    class Scene
    {
        protected:
            Camera camera;
            DirLight dirLight;
            Skybox skybox;
            float elapsed = 0.0f;

        public:
            virtual ~Scene() = default;

            Entity createEntity();
            void destroyEntity(Entity entity);

            const std::vector<Entity>& getEntities() const { return entities; }
            Skybox& getSkybox() { return skybox; }
            const Skybox& getSkybox() const { return skybox; }
            virtual Camera& getCamera() { return camera; }
            virtual DirLight& getLight() { return dirLight; }

            virtual void onSetup();
            virtual void onEnter();
            virtual void onExit() {}
            virtual void onUpdate(float dt);
            virtual void onDestroy() { }

            void destroyEntities();

            bool isSetup = false;
        private:
            std::vector<Entity> entities;
    };

    class DefaultScene : public Scene {};
}
