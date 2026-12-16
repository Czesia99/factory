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
        glfwSetInputMode(MvelEngine::get().window, GLFW_CURSOR, GLFW_CURSOR_DISABLED);
    }

    void Clouds::onEnter()
    {
        status("CLOUDSCENE", "enter cloud scene");
        uint32_t pbr = PipelineManager::get().getPipelineID("pbr");
        uint32_t defaultID = PipelineManager::get().getPipelineID("default");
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
        auto& resources = MvelEngine::get().vctx.resourceManager;

        const auto& shaderInterface = PipelineManager::get().getPipeline(defaultID).shaderInterface;

        for (const auto& mesh : resources.models.at(planeModelID))
        {
            auto& material = resources.materials.at(mesh.matID);
            material.pipelineID = defaultID;
            material.set(shaderInterface, "params.tint", glm::vec3(1.0f, 0.15f, 0.15f));
            material.set(shaderInterface,"params.tintStrength", 1.0f);
        }

        Entity plane = createEntity();
        c.AddComponent(plane, NameComponent{.name = "plane"});
        c.AddComponent(plane, Transform{.position = glm::vec3(0.0f, -1.0f, 0.0f), .scale = glm::vec3(10.0f, 0.0f, 10.0f)});
        c.AddComponent(plane, RenderComponent{.pipelineID = defaultID, .modelID = planeModelID});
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
