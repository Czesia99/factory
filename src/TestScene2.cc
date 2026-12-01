#include <stdio.h>
#ifndef UHC_TOSTRING_DEFINED
#define UHC_TOSTRING_DEFINED
template<typename T> inline const char* uhc_tostring(const T&) { return "[object]"; }
#endif
#line 1 "src/TestScene2.uhc"
#include "TestScene2.hh"
#include <mvel/MvelEngine.hpp>
#include <mvel/Loader.hpp>
#include <print>

namespace factory {
    void TestScene2::onSetup() {
        int defaultPipeline = PipelineManager::get().getPipelineID("default");

        PipelineConfig pbrconfig;
        pbrconfig.name = "pbr";
        pbrconfig.shaderPath = "../mvel/shaders/pbr.spv";

        int pbrPipeline =  PipelineManager::get().createPipeline(pbrconfig);

        glfwSetInputMode(MvelEngine::get().window, GLFW_CURSOR, GLFW_CURSOR_DISABLED);
    };

    void TestScene2::onEnter() {
        status("TESTSCENE", "enter test scene");
        unsigned int pbr = PipelineManager::get().getPipelineID("pbr");
        auto &c = MvelEngine::get().coordinator;

        Entity ak = createEntity();
        c.AddComponent(ak, NameComponent{.name = "ak47"});
        c.AddComponent(ak, Transform{glm::vec3(0.0f, 0.0f, 0.0f)});
        c.AddComponent(ak, RenderComponent{.pipelineID = pbr, .modelID = loadAssimpModel("../assets/models/ak47/ak.obj")});

        Entity silverwolf = createEntity();
        c.AddComponent(silverwolf, NameComponent{.name = "silverwolf"});
        c.AddComponent(silverwolf, Transform{glm::vec3(0.0f, 0.0f, 0.0f)});
        c.AddComponent(silverwolf, RenderComponent{.pipelineID = 0, .modelID = loadAssimpModel("../assets/models/silverwolf/source/SilverWolfV2.fbx")});
    };

    void TestScene2::onExit() {
        status("TESTSCENE", "exit test scene");
    };


    void TestScene2::onUpdate(float dt) {
        // elapsed += dt
        // for (size_t i = 0 i < objects.size() i++) {
        //     glm::mat4 model = glm::translate(glm::mat4(1.0f), glm::vec3(i * 1.5f, 0.0f, - 4.0f))
        //     objects[i].transform = glm::rotate(modelMatrix, elapsed * glm::radians(90.0f), glm::vec3(0.0f, 0.0f, 1.0f))
        // }

        auto& input = MvelEngine::get().inputManager;
        if (input.isPressed(GLFW_KEY_GRAVE_ACCENT))  MvelEngine::get().editor.swapMode();

        if (MvelEngine::get().editor.display) { return; };

        if (input.isHeld(GLFW_KEY_W)) camera.processKeyboardMovement(FORWARD, dt);
        if (input.isHeld(GLFW_KEY_S)) camera.processKeyboardMovement(BACKWARD, dt);
        if (input.isHeld(GLFW_KEY_A)) camera.processKeyboardMovement(LEFT, dt);
        if (input.isHeld(GLFW_KEY_D)) camera.processKeyboardMovement(RIGHT, dt);
        if (input.isHeld(GLFW_KEY_SPACE)) camera.processKeyboardMovement(UP, dt);
        if (input.isHeld(GLFW_KEY_LEFT_CONTROL)) camera.processKeyboardMovement(DOWN, dt);

        if (input.isPressed(GLFW_KEY_TAB))  MvelEngine::get().drawScene("default");
        if (input.isPressed(GLFW_KEY_ESCAPE)) glfwSetWindowShouldClose(MvelEngine::get().window, true);

        camera.processMouseMovement(input.getMouseDeltaX(), input.getMouseDeltaY());
    };
};
