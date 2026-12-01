#pragma once

#include <optional>
#include <vulkan/vulkan_raii.hpp>

#include <mvel/ecs/Entity.hpp>
#include <mvel/vkapi/VulkanContext.hpp>

#include "imgui.h"
#include "imgui_impl_glfw.h"
#include "imgui_impl_vulkan.h"

#include <GLFW/glfw3.h>

#include <mvel/Scene.hpp>

namespace mvel
{
    class EditorUI
    {
        public:
            void init(GLFWwindow *window, VulkanContext &vctx);
            void update(Scene *scene);
            void clearSelection() { selectedEntity.reset(); }
            void swapMode();
            void cleanup();
        private:
            //hierarchy win
            void hierarchyWin(Scene& scene);
            void inspectorWin(const Scene& scene);

            //settings win
            void settingsWin(Scene *scene);
            void cameraSettingsFrame(Scene *scene);
            void lightSettingsFrame(Scene *scene);
            void msaaSettingsFrame();
        public:
            bool display = false;
        private:
            std::optional<Entity> selectedEntity;
            VkDescriptorPool imguiPool = VK_NULL_HANDLE;
            VkPipelineCache  pipelineCache = VK_NULL_HANDLE;

            GLFWwindow* _window = nullptr;
            VkDevice _logicalDevice = VK_NULL_HANDLE;
    };
}
