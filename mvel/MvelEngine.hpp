#pragma once

#include <GLFW/glfw3.h>
#include <cstdint>
#include <filesystem>
#include <memory>
#include <optional>
#include <string>
#include <unordered_map>
#include "InputManager.hpp"
#include "vkapi/VulkanContext.hpp"
#include <mvel/scene/Scene.hpp>
#include <mvel/editor/EditorUI.hpp>
#include <mvel/ecs/Coordinator.hpp>
#include <mvel/ecs/systems/RenderSystem.hpp>
#include <mvel/ecs/systems/BoxColliderSystem.hpp>

namespace mvel
{
    constexpr uint32_t WIDTH = 1920;
    constexpr uint32_t HEIGHT = 1080;

    class MvelEngine {
        public:
            GLFWwindow *window;
            VulkanContext vctx;
            InputManager inputManager;
            EditorUI editor;
            Coordinator coordinator;
            std::shared_ptr<RenderSystem> renderSystem;
            std::shared_ptr<BoxColliderSystem> boxColliderSystem;


        private:
            std::unordered_map<std::string, Scene*> scenes;
            Scene *activeScene = nullptr;
            Scene *nextActiveScene = nullptr;
            struct MapLoadRequest
            {
                Scene* scene;
                std::filesystem::path path;
            };
            std::optional<MapLoadRequest> pendingMapLoad;

        public:
            static MvelEngine& get() {
                static MvelEngine instance;
                return instance;
            }

            MvelEngine(const MvelEngine&) = delete;
            MvelEngine& operator=(const MvelEngine&) = delete;

            void run();
            void addScene(const std::string& name, Scene* scene);
            void drawScene(const std::string& name);
            void queueMapLoad(Scene& scene, std::filesystem::path path);

        private:
            MvelEngine() { initWindow(); initEngine(); }
            void initWindow();
            void initEngine();
            void initDefaults();
            void mainLoop();
            void waitIdle();
            void cleanup();

            void loadScene(Scene* scene);
            void applyPendingMapLoad();

            static void framebufferResizeCallback(GLFWwindow* window, int width, int height);
            static void keyCallbackWrapper(GLFWwindow* window, int key, int scancode, int action, int mods);
            static void mouseCallbackWrapper(GLFWwindow* window, double x, double y);

    };
}
