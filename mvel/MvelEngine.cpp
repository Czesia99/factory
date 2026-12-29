#include "MvelEngine.hpp"
#include <mvel/Light.hpp>
#include <mvel/ecs/components/BoxCollider.hpp>
#include <mvel/ecs/components/Name.hpp>
#include <mvel/ecs/components/RenderComponent.hpp>
#include <mvel/ecs/components/Transform.hpp>
#include <mvel/tools/Utils.hpp>
#include <mvel/vkapi/Renderer.hpp>
#include <iostream>
#include <chrono>
#include <exception>
#include <utility>

#include <mvel/shapes/cube.hpp>
#include <mvel/shapes/plane.hpp>
#include <mvel/shapes/box.hpp>
#include <mvel/loaders/MapLoader.hpp>
#include <mvel/loaders/ShapeLoader.hpp>

#ifdef IMGUI_IMPL_VULKAN_USE_VOLK
#define VOLK_IMPLEMENTATION
#include <volk.h>
#endif

namespace mvel
{
    void MvelEngine::run()
    {
        try {
            initDefaults();
            mainLoop();
        } catch (const std::exception& e) {
            std::cerr << "Fatal: " << e.what() << "\n";
        }
        cleanup();
    }

    void MvelEngine::initWindow()
    {
        #ifdef FACTORY_DISABLE_LIBDECOR
            glfwInitHint(GLFW_WAYLAND_LIBDECOR, GLFW_WAYLAND_DISABLE_LIBDECOR);
        #endif

        glfwInit();

        glfwWindowHint(GLFW_CLIENT_API, GLFW_NO_API);
        glfwWindowHint(GLFW_MAXIMIZED, GLFW_TRUE);
        window = glfwCreateWindow(WIDTH, HEIGHT, "FACTORY", nullptr, nullptr);

        glfwSetWindowUserPointer(window, this);
        glfwSetFramebufferSizeCallback(window, framebufferResizeCallback);
        glfwSetKeyCallback(window, keyCallbackWrapper);
        glfwSetCursorPosCallback(window, mouseCallbackWrapper);
    }

    void MvelEngine::initEngine()
    {
        vctx.init(window);
        editor.init(window, vctx);

        //ECS Setup
        coordinator.Init();

        coordinator.RegisterComponent<NameComponent>();
        coordinator.RegisterComponent<Transform>();
        coordinator.RegisterComponent<RenderComponent>();
        coordinator.RegisterComponent<BoxCollider>();
        // coordinator.RegisterComponent<LightComponent>();

        renderSystem = coordinator.RegisterSystem<RenderSystem>();
        boxColliderSystem = coordinator.RegisterSystem<BoxColliderSystem>();

        Signature render_signature;
        render_signature.set(coordinator.GetComponentType<Transform>());
	    render_signature.set(coordinator.GetComponentType<RenderComponent>());

        Signature boxCollider_signature;
        boxCollider_signature.set(coordinator.GetComponentType<Transform>());
	    boxCollider_signature.set(coordinator.GetComponentType<BoxCollider>());

        coordinator.SetSystemSignature<RenderSystem>(render_signature);
        coordinator.SetSystemSignature<BoxColliderSystem>(boxCollider_signature);
    }

    void MvelEngine::initDefaults()
    {
        vctx.pipelineManager.createPipeline();
        vctx.pipelineManager.createPipeline({
            .name = "pbr",
            .shaderPath = "../mvel/shaders/pbr.spv"
        });

        vctx.pipelineManager.createPipeline({
            .name = "pbr_normal",
            .shaderPath = "../mvel/shaders/pbr_normal.spv"
        });

        vctx.pipelineManager.createPipeline({
            .name = "wireframe",
            .polygonMode = vk::PolygonMode::eLine,
            .cullMode = vk::CullModeFlagBits::eNone
        });

        vctx.pipelineManager.createPipeline({
            .name = "anime",
            .shaderPath = "../mvel/shaders/anime.spv"
        });

        vctx.pipelineManager.createPipeline({
            .name = "clouds",
            .shaderPath = "../mvel/shaders/clouds.spv"
        });

        vctx.pipelineManager.createPipeline({
            .name = "lines",
            .shaderPath = "../mvel/shaders/debug_lines.spv",
            .topology = vk::PrimitiveTopology::eLineList
        });

        vctx.pipelineManager.createPipeline({
            .name = "anime_outline",
            .shaderPath = "../mvel/shaders/anime_outline.spv",
            // .polygonMode = vk::PolygonMode::eLine,
            .cullMode = vk::CullModeFlagBits::eBack,
        });

        vctx.pipelineManager.createPipeline({
            .name = "skybox",
            .shaderPath = "../mvel/shaders/skybox.spv",
            .cullMode = vk::CullModeFlagBits::eNone,
            .depthTest = false,
            .depthWrite = false,
        });

        vctx.resourceManager.createTextureImage("../assets/textures/texture0.jpg");

        auto lines = vctx.pipelineManager.getPipelineID("lines");

        cubeID = loadShapeModel(mvel::cube);
        planeID = loadShapeModel(mvel::plane);
        boxID = loadShapeModel(mvel::box);

        vctx.resourceManager.setModelMaterialsPipeline(boxID, lines);

        addScene("default", new DefaultScene());
    }

    void MvelEngine::mainLoop()
    {
        auto last = std::chrono::high_resolution_clock::now();
        while (!glfwWindowShouldClose(window)) {
            inputManager.update();
            glfwPollEvents();
            auto now = std::chrono::high_resolution_clock::now();
            float dt = std::chrono::duration<float>(now - last).count();
            last = now;

            if (!nextActiveScene && !activeScene)
            {
                status("ENGINE", "no scene provided, loading default scene");
                drawScene("default");
            }

            if (nextActiveScene)
            {
                loadScene(nextActiveScene);
                nextActiveScene = nullptr;
            }

            if (activeScene)
            {
                applyPendingMapLoad();
                activeScene->onUpdate(dt);
                editor.update(activeScene);
                renderSystem->Update(coordinator);

                if (editor.display && editor.displayGizmos)
                {
                    boxColliderSystem->AppendDebugItems(coordinator, renderSystem->items(), boxID);
                }

                const auto& cam = activeScene->getCamera();
                CameraData camData{
                    .view = cam.getViewMatrix(),
                    .proj = cam.getProjectionMatrix(vctx.renderer.aspectRatio()),
                    .pos  = cam.settings.pos
                };

                vctx.renderer.drawFrame(renderSystem->items(), camData, activeScene->getLight(), activeScene->getSkybox(), editor.display);
            }

        }
        vctx.waitIdle();
    }

    void MvelEngine::cleanup()
    {
        editor.cleanup();

        vctx.renderer.cleanupRenderObjects();
        vctx.resourceManager.cleanup();

        for (auto& [name, scene] : scenes)
        {
            if (scene)
            {
                scene->onDestroy();
                delete scene;
            }
        }

        // scenes.clear();
        vctx.clean();

        glfwDestroyWindow(window);
        glfwTerminate();
    }

    void MvelEngine::addScene(const std::string& name, Scene* scene)
    {
        scenes[name] = scene;
    }

    void MvelEngine::drawScene(const std::string& name)
    {
        if (scenes.contains(name))
        {
            status("SCENE MANAGER", "Drawing Scene [" + name + "]");
            nextActiveScene = scenes.at(name);
        }
        else
        {
            status("SCENE MANAGER", "Scene [" + name + "] does not exist");
        }
    }

    void MvelEngine::loadScene(Scene* scene)
    {
        vctx.waitIdle();
        editor.clearSelection();

        if (activeScene)
        {
            activeScene->onExit();
            activeScene->destroyEntities();
            vctx.renderer.cleanupRenderObjects();
        }

        if (!scene->isSetup)
        {
            scene->onSetup();
            scene->isSetup = true;
        }

        scene->onEnter();
        activeScene = scene;
    }

    void MvelEngine::queueMapLoad(Scene& scene, std::filesystem::path path)
    {
        pendingMapLoad = MapLoadRequest{&scene, std::move(path)};
    }

    void MvelEngine::applyPendingMapLoad()
    {
        if (!pendingMapLoad)
            return;

        auto request = std::exchange(pendingMapLoad, std::nullopt);
        if (request->scene != activeScene)
        {
            editor.setMapFileError("Cannot open map: the active scene changed.");
            return;
        }

        vctx.waitIdle();
        std::string error;
        try
        {
            if (loadMapFile(request->path, *activeScene))
            {
                editor.clearSelection();
                return;
            }
        }
        catch (const std::exception& exception)
        {
            error = exception.what();
        }
        editor.setMapFileError("Cannot open map: " + (error.empty() ? std::string("unknown error") : error));
    }

    void MvelEngine::framebufferResizeCallback(GLFWwindow* window, int width, int height)
    {
        auto app = reinterpret_cast<MvelEngine*>(glfwGetWindowUserPointer(window));
        app->vctx.renderer.framebufferResized = true;
    }

    void MvelEngine::keyCallbackWrapper(GLFWwindow* window, int key, int scancode, int action, int mods)
    {
        auto app = reinterpret_cast<MvelEngine*>(glfwGetWindowUserPointer(window));
        app->inputManager.onKey(key, action);
    }

    void MvelEngine::mouseCallbackWrapper(GLFWwindow* window, double x, double y)
    {
        auto app = reinterpret_cast<MvelEngine*>(glfwGetWindowUserPointer(window));
        app->inputManager.onMouseMove(static_cast<float>(x), static_cast<float>(y));
    }
}
