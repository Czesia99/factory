#pragma once

#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <unordered_map>
#include <utility>
#include <vulkan/vulkan.h>

#include <mvel/ecs/Entity.hpp>
#include <mvel/vkapi/VulkanContext.hpp>

#include <GLFW/glfw3.h>

#include <mvel/scene/Scene.hpp>

namespace mvel
{
    struct RenderComponent;

    class EditorUI
    {
        public:
            void init(GLFWwindow *window, VulkanContext &vctx);
            void update(Scene *scene);
            void clearSelection() { selectedEntity.reset(); }
            void setMapFileError(std::string error) { mapFileError = std::move(error); }
            void swapMode();
            void cleanup();
        private:
            //hierarchy win
            void hierarchyWin(Scene& scene);
            void inspectorWin(const Scene& scene);
            void modelBrowser(RenderComponent& render);
            void materialInspectorWin();
            void drawTexturePreview(const ResourceManager& resources, uint32_t textureID);

            //settings win
            void settingsWin(Scene *scene);
            void mapSettingsFrame(Scene& scene, bool showControls);
            void cameraSettingsFrame(Scene *scene);
            void lightSettingsFrame(Scene *scene);
            void skyboxSettingsFrame(Scene *scene);
            void msaaSettingsFrame();
        public:
            bool display = false;
            bool displayGizmos = true;
        private:
            std::optional<Entity> selectedEntity;
            bool materialInspectorOpen = false;
            std::optional<Entity> materialInspectorEntity;
            std::string modelBrowserError;
            std::string materialInspectorError;
            std::string mapFileError;
            struct TextureTarget
            {
                uint32_t modelID;
                std::size_t slot;
                uint32_t materialID;
                uint32_t pipelineID;
                std::string resourceName;
                VkFormat format;
            };
            std::optional<TextureTarget> textureTarget;
            static constexpr uint32_t maxTexturePreviews = 512;
            std::unordered_map<uint32_t, VkDescriptorSet> texturePreviews;
            VkDescriptorPool imguiPool = VK_NULL_HANDLE;
            VkPipelineCache  pipelineCache = VK_NULL_HANDLE;

            GLFWwindow* _window = nullptr;
            VkDevice _logicalDevice = VK_NULL_HANDLE;
    };
}
