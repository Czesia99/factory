#include <mvel/scene/Scene.hpp>
#include <mvel/loaders/AssimpLoader.hpp>
#include <mvel/MvelEngine.hpp>
#include <mvel/ecs/components/RenderComponent.hpp>
#include <mvel/ecs/components/Transform.hpp>
#include <mvel/tools/Utils.hpp>
#include <mvel/vkapi/Pipeline.hpp>
#include <mvel/vkapi/ResourceManager.hpp>
#include <GLFW/glfw3.h>
#include <glm/vec3.hpp>
#include <algorithm>
#include <cstdint>

namespace mvel
{
    Entity Scene::createEntity()
    {
        auto& coordinator = MvelEngine::get().coordinator;
        Entity e = coordinator.CreateEntity();
        entities.push_back(e);
        return e;
    }

    void Scene::destroyEntity(Entity entity)
    {
        const auto it = std::ranges::find(entities, entity);
        if (it == entities.end())
            return;

        MvelEngine::get().coordinator.DestroyEntity(entity);
        entities.erase(it);
    }

    void Scene::destroyEntities()
    {
        auto& coordinator = MvelEngine::get().coordinator;
        for (Entity e : entities)
            coordinator.DestroyEntity(e);
        entities.clear();
    }

    void Scene::onSetup()
    {
        uint32_t flotex = ResourceManager::get().createTextureImage("../assets/textures/flo.jpg");
        uint32_t defaultPipeline = PipelineManager::get().getPipelineID("default");

        glfwSetInputMode(MvelEngine::get().window, GLFW_CURSOR, GLFW_CURSOR_DISABLED);
    }

    void Scene::onEnter()
    {
        Entity chipsbag = createEntity();
        auto& c = MvelEngine::get().coordinator;
        auto& resources = MvelEngine::get().vctx.resourceManager;

        const uint32_t modelID = loadAssimpModel("../assets/models/chipsbag/chips2.obj");

        const uint32_t pipelineID = PipelineManager::get().getPipelineID("default");

        resources.setModelMaterialsPipeline(modelID, pipelineID);

        c.AddComponent(
            chipsbag,
            RenderComponent{
                .pipelineID = pipelineID,
                .modelID = modelID
            }
        );

    }

    void Scene::onUpdate(float dt)
    {
        elapsed += dt;

        auto& input = MvelEngine::get().inputManager;
        if (input.isPressed(GLFW_KEY_LEFT_ALT)) MvelEngine::get().editor.swapMode();

        if (MvelEngine::get().editor.display) { return; }

        if (input.isHeld(GLFW_KEY_W)) camera.processKeyboardMovement(FORWARD, dt);
        if (input.isHeld(GLFW_KEY_S)) camera.processKeyboardMovement(BACKWARD, dt);
        if (input.isHeld(GLFW_KEY_A)) camera.processKeyboardMovement(LEFT, dt);
        if (input.isHeld(GLFW_KEY_D)) camera.processKeyboardMovement(RIGHT, dt);
        if (input.isHeld(GLFW_KEY_SPACE)) camera.processKeyboardMovement(UP, dt);
        if (input.isHeld(GLFW_KEY_LEFT_CONTROL)) camera.processKeyboardMovement(DOWN, dt);

        if (input.isPressed(GLFW_KEY_TAB))  MvelEngine::get().drawScene("testscene");
        if (input.isPressed(GLFW_KEY_ESCAPE)) glfwSetWindowShouldClose(MvelEngine::get().window, true);

        camera.processMouseMovement(input.getMouseDeltaX(), input.getMouseDeltaY());
    }
}
