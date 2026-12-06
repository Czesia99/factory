#include "Clouds.hpp"
#include <mvel/MvelEngine.hpp>
#include <mvel/ecs/components/Name.hpp>
#include <mvel/ecs/components/RenderComponent.hpp>
#include <mvel/ecs/components/Transform.hpp>
#include <mvel/loaders/AssimpLoader.hpp>
#include <mvel/loaders/ShapeLoader.hpp>
#include <mvel/tools/Utils.hpp>
#include <mvel/vkapi/Pipeline.hpp>
#include <GLFW/glfw3.h>
#include <glm/vec3.hpp>
#include <cstdint>

#include <mvel/shapes/plane.hpp>

namespace factory
{
    void Clouds::onSetup()
    {
        skybox.setSkybox("../assets/skybox01/");
        PipelineManager::get().createPipeline({
            .name = "pbr",
            .shaderPath = "../mvel/shaders/pbr.spv"
        });

        PipelineManager::get().createPipeline({
            .name = "pbr_normal",
            .shaderPath = "../mvel/shaders/pbr_normal.spv"
        });

        PipelineManager::get().createPipeline({
            .name = "anime",
            .shaderPath = "../mvel/shaders/anime.spv"
        });

        PipelineManager::get().createPipeline({
            .name = "anime_outline",
            .shaderPath = "../mvel/shaders/anime_outline.spv",
            // .polygonMode = vk::PolygonMode::eLine,
            .cullMode = vk::CullModeFlagBits::eBack,
        });

        glfwSetInputMode(MvelEngine::get().window, GLFW_CURSOR, GLFW_CURSOR_DISABLED);
    }

    void Clouds::onEnter()
    {
        status("CLOUDSCENE", "enter cloud scene");
        uint32_t pbr = PipelineManager::get().getPipelineID("pbr");
        // uint32_t anime = PipelineManager::get().getPipelineID("anime");
        auto &c = MvelEngine::get().coordinator;

        Entity ak = createEntity();
        c.AddComponent(ak, NameComponent{.name = "ak47"});
        c.AddComponent(ak, Transform{glm::vec3(0.0f, 0.0f, 0.0f)});
        c.AddComponent(ak, RenderComponent{.pipelineID = pbr, .modelID = loadAssimpModel("../assets/models/ak47/ak.obj")});

        const Shape planeShape{
            "mvel_plane",
            plane_vertices,
            plane_indices
        };

        uint32_t planeModelID = loadShapeModel(planeShape);

        Entity plane = createEntity();
        c.AddComponent(plane, NameComponent{.name = "plane"});
        c.AddComponent(plane, Transform{.position = glm::vec3(0.0f, -1.0f, 0.0f), .scale = glm::vec3(10.0f, 0.0f, 10.0f)});
        c.AddComponent(plane, RenderComponent{.pipelineID = 0, .modelID = planeModelID});
    }

    void Clouds::onExit()
    {
        status("SCENE", "exit clouds scene");
    }


    void Clouds::onUpdate(float dt)
    {
        // elapsed += dt;
        // for (size_t i = 0; i < objects.size(); i++) {
        //     glm::mat4 model = glm::translate(glm::mat4(1.0f), glm::vec3(i * 1.5f, 0.0f, - 4.0f));
        //     objects[i].transform = glm::rotate(modelMatrix, elapsed * glm::radians(90.0f), glm::vec3(0.0f, 0.0f, 1.0f));
        // }

        auto& input = MvelEngine::get().inputManager;
        if (input.isPressed(GLFW_KEY_GRAVE_ACCENT))  MvelEngine::get().editor.swapMode();

        if (MvelEngine::get().editor.display) { return; }

        if (input.isHeld(GLFW_KEY_W)) camera.processKeyboardMovement(FORWARD, dt);
        if (input.isHeld(GLFW_KEY_S)) camera.processKeyboardMovement(BACKWARD, dt);
        if (input.isHeld(GLFW_KEY_A)) camera.processKeyboardMovement(LEFT, dt);
        if (input.isHeld(GLFW_KEY_D)) camera.processKeyboardMovement(RIGHT, dt);
        if (input.isHeld(GLFW_KEY_SPACE)) camera.processKeyboardMovement(UP, dt);
        if (input.isHeld(GLFW_KEY_LEFT_CONTROL)) camera.processKeyboardMovement(DOWN, dt);

        if (input.isPressed(GLFW_KEY_TAB))  MvelEngine::get().drawScene("default");
        if (input.isPressed(GLFW_KEY_ESCAPE)) glfwSetWindowShouldClose(MvelEngine::get().window, true);

        camera.processMouseMovement(input.getMouseDeltaX(), input.getMouseDeltaY());
    }
}
