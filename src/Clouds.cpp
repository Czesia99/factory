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
#include <cstddef>
#include <cstdint>

#include <mvel/shapes/cube.hpp>
#include <mvel/shapes/plane.hpp>
#include <mvel/shapes/box.hpp>

#include <glm/common.hpp>
#include <glm/vec4.hpp>


namespace factory
{
    void Clouds::onSetup()
    {
        glfwSetInputMode(MvelEngine::get().window, GLFW_CURSOR, GLFW_CURSOR_DISABLED);
        skybox.setSkybox("../assets/skybox01/");
    }

    void Clouds::onEnter()
    {
        status("CLOUDSCENE", "enter cloud scene");
        auto &pm = MvelEngine::get().vctx.pipelineManager;

        uint32_t pbr = pm.getPipelineID("pbr");
        uint32_t lines = pm.getPipelineID("lines");
        uint32_t clouds = pm.getPipelineID("clouds");
        uint32_t wireframe = pm.getPipelineID("wireframe");

        pm.createPipeline({
            .name = "clouds",
            .shaderPath = "../mvel/shaders/clouds.spv",
            .cullMode = vk::CullModeFlagBits::eNone,
            .depthWrite = false,
            .blendEnable = true
        });

        auto &c = MvelEngine::get().coordinator;


        Entity plane = createEntity();
        c.AddComponent(plane, NameComponent{.name = "plane"});
        c.AddComponent(plane, Transform{.position = glm::vec3(0.0f, -1.0f, 0.0f), .scale = glm::vec3(10.0f, 0.0f, 10.0f)});
        c.AddComponent(plane, RenderComponent{.modelID = planeID});

        Entity box = createEntity();
        c.AddComponent(box, NameComponent{.name = "box"});
        c.AddComponent(box, Transform{});
        c.AddComponent(box, RenderComponent{.pipelineID = lines, .modelID = boxID});

        auto akModel = loadAssimpModel("../assets/models/ak47/ak.obj");
        Entity ak = createEntity();
        c.AddComponent(ak, NameComponent{.name = "ak47"});
        c.AddComponent(ak, Transform{glm::vec3(0.0f, 0.0f, 0.0f)});
        c.AddComponent(ak, RenderComponent{.modelID = akModel});

        Entity ak2 = createEntity();
        c.AddComponent(ak2, NameComponent{.name = "ak47-2"});
        c.AddComponent(ak2, Transform{glm::vec3(0.0f, 1.0f, 0.0f)});
        c.AddComponent(ak2, RenderComponent{.pipelineID = wireframe, .modelID = akModel});

        Entity room = createEntity();
        c.AddComponent(room, NameComponent{.name = "room"});
        c.AddComponent(room, Transform{glm::vec3(0.0f, 0.0f, 0.0f)});
        c.AddComponent(room, RenderComponent{.modelID = loadAssimpModel("../assets/models/room2/room/room.fbx")});

        Entity megot = createEntity();
        c.AddComponent(megot, NameComponent{.name = "megot"});
        c.AddComponent(megot, Transform{glm::vec3(0.0f, 0.0f, 0.0f)});
        c.AddComponent(megot, RenderComponent{.modelID = loadAssimpModel("../assets/models/room2/megots/megots.fbx")});

        glm::vec3 boundsMin = cube_vertices.front().pos;
        glm::vec3 boundsMax = cube_vertices.front().pos;

        for (const Vertex& vertex : cube_vertices)
        {
            boundsMin = glm::min(boundsMin, vertex.pos);
            boundsMax = glm::max(boundsMax, vertex.pos);
        }

        glm::vec3 center = (boundsMin + boundsMax) * 0.5f;
        glm::vec3 size = boundsMax - boundsMin;
        glm::vec3 halfExtents = size * 0.5f;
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

        auto& c = MvelEngine::get().coordinator;
        // const auto& transform = c.GetComponent<Transform>(cube);
        // const glm::mat4 model = transform.getModelMatrix();

        // boundsMin = glm::vec3(model * glm::vec4(cube_vertices.front().pos, 1.0f));
        // boundsMax = boundsMin;

        // for (const Vertex& vertex : cube_vertices)
        // {
        //     const glm::vec3 worldPosition = glm::vec3(model * glm::vec4(vertex.pos, 1.0f));

        //     boundsMin = glm::min(boundsMin, worldPosition);
        //     boundsMax = glm::max(boundsMax, worldPosition);
        // }

        auto& renderer = MvelEngine::get().vctx.renderer;

        // renderer.debugBoundsMin = boundsMin;
        // renderer.debugBoundsMax = boundsMax;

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
