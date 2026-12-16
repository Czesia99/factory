#include "TestScene.hpp"
#include <mvel/MvelEngine.hpp>
#include <mvel/ecs/components/Name.hpp>
#include <mvel/ecs/components/RenderComponent.hpp>
#include <mvel/ecs/components/Transform.hpp>
#include <mvel/loaders/AssimpLoader.hpp>
#include <mvel/tools/Utils.hpp>
#include <mvel/vkapi/Pipeline.hpp>
#include <GLFW/glfw3.h>
#include <glm/vec3.hpp>
#include <cstdint>

namespace factory
{
    void TestScene::onSetup()
    {
        // uint32_t flotex = ResourceManager::get().createTextureImage("../assets/textures/flo.jpg");
        // uint32_t cubemesh = ResourceManager::get().createMesh(cube_vertices, cube_indices);

        glfwSetInputMode(MvelEngine::get().window, GLFW_CURSOR, GLFW_CURSOR_DISABLED);
    }

    void TestScene::onEnter()
    {
        status("TESTSCENE", "enter test scene");
        uint32_t pbr = PipelineManager::get().getPipelineID("pbr");
        uint32_t anime = PipelineManager::get().getPipelineID("anime");
        auto &c = MvelEngine::get().coordinator;
        auto& resources = MvelEngine::get().vctx.resourceManager;


        Entity ak = createEntity();
        c.AddComponent(ak, NameComponent{.name = "ak47"});
        c.AddComponent(ak, Transform{glm::vec3(0.0f, 0.0f, 0.0f)});
        c.AddComponent(ak, RenderComponent{.pipelineID = pbr, .modelID = loadAssimpModel("../assets/models/ak47/ak.obj")});

        Entity silverwolf = createEntity();
        const uint32_t silverwolfModelID = loadAssimpModel("../assets/models/silverwolf/source/SilverWolfV2.fbx");
        resources.setModelMaterialsPipeline(silverwolfModelID, anime);
        c.AddComponent(silverwolf, RenderComponent{.pipelineID = anime, .modelID = silverwolfModelID});

        Entity kafka = createEntity();
        const uint32_t kafkaModelID = loadAssimpModel("../assets/models/star-rail-kafka/source/KafkaV0.fbx");

        resources.setModelMaterialsPipeline(kafkaModelID, anime);

        c.AddComponent(kafka, RenderComponent{.pipelineID = anime, .modelID = kafkaModelID});

    }

    void TestScene::onExit()
    {
        status("TESTSCENE", "exit test scene");
    }


    void TestScene::onUpdate(float dt)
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
