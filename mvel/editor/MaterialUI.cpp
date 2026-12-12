#include "EditorUI.hpp"
#include "imgui.h"
#include "imgui_impl_vulkan.h"
#include <mvel/Material.hpp>
#include <mvel/MvelEngine.hpp>
#include <mvel/ecs/components/RenderComponent.hpp>
#include <ImGuiFileDialog.h>

#include <algorithm>
#include <iterator>
#include <exception>
#include <filesystem>
#include <unordered_set>

namespace mvel
{
    namespace
    {
        struct TextureSlot
        {
            const char* label;
            const char* resourceName;
            VkFormat format;
        };

        constexpr TextureSlot textureSlots[] = {
            {"Diffuse",   "diffuseMap",   VK_FORMAT_R8G8B8A8_SRGB},
            {"Metallic",  "metallic",     VK_FORMAT_R8G8B8A8_UNORM},
            {"Roughness", "roughnessMap", VK_FORMAT_R8G8B8A8_UNORM},
            {"Normal",    "normalMap",    VK_FORMAT_R8G8B8A8_UNORM},
        };

        const char* nameForID(const auto& index, uint32_t id)
        {
            for (const auto& [name, entryID] : index)
            {
                if (entryID == id)
                    return name.empty() ? nullptr : name.c_str();
            }
            return nullptr;
        }
    }

    void EditorUI::drawTexturePreview(const ResourceManager& resources, uint32_t textureID)
    {
        if (const char* path = nameForID(resources.texPathIndex, textureID))
            ImGui::TextWrapped("%s", path);
        else
            ImGui::TextDisabled("No source path (texture %u)", textureID);

        const auto image = resources.textures.find(textureID);
        if (image == resources.textures.end() || image->second.view == VK_NULL_HANDLE)
        {
            ImGui::TextDisabled("Texture unavailable");
            return;
        }

        auto preview = texturePreviews.find(textureID);
        if (preview == texturePreviews.end() && texturePreviews.size() < maxTexturePreviews)
        {
            const auto descriptor = ImGui_ImplVulkan_AddTexture(image->second.view, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL);
            if (descriptor != VK_NULL_HANDLE)
                preview = texturePreviews.emplace(textureID, descriptor).first;
        }
        if (preview == texturePreviews.end())
        {
            ImGui::TextDisabled("Preview unavailable");
            return;
        }

        const auto extent = image->second.extent;
        const float width = static_cast<float>(std::max(1u, extent.width));
        const float height = static_cast<float>(std::max(1u, extent.height));
        constexpr float previewSize = 144.0f;
        const float scale = std::min(std::clamp(ImGui::GetContentRegionAvail().x, 1.0f, previewSize) / width, previewSize / height);
        ImGui::Image(static_cast<ImTextureID>(reinterpret_cast<uintptr_t>(preview->second)),
            ImVec2(std::max(1.0f, width * scale), std::max(1.0f, height * scale)));
    }

    void EditorUI::materialInspectorWin()
    {
        namespace fs = std::filesystem;
        static ImGuiFileDialog dialog;
        constexpr const char* dialogKey = "MaterialTextureFile";

        auto& engine = MvelEngine::get();
        auto& coordinator = engine.coordinator;
        if (!materialInspectorEntity || materialInspectorEntity != selectedEntity
            || !coordinator.HasComponent<RenderComponent>(*materialInspectorEntity))
        {
            materialInspectorEntity.reset();
            textureTarget.reset();
            if (dialog.isOpened())
                dialog.close();
            return;
        }

        auto& resources = engine.vctx.resourceManager;
        const auto& render = coordinator.GetComponent<RenderComponent>(*materialInspectorEntity);
        const auto model = resources.models.find(render.modelID);

        ImGui::SetNextWindowSize(ImVec2(520.0f, 620.0f), ImGuiCond_FirstUseEver);
        bool open = true;
        std::optional<TextureTarget> request;
        if (ImGui::Begin("Material Inspector", &open))
        {
            if (!textureBrowserError.empty())
                ImGui::TextWrapped("%s", textureBrowserError.c_str());

            if (model == resources.models.end() || model->second.empty())
                ImGui::TextDisabled("No materials for this model");
            else
            {
                std::unordered_set<uint32_t> shown;
                for (const auto& mesh : model->second)
                {
                    const auto material = resources.materials.find(mesh.matID);
                    if (material == resources.materials.end() || !shown.insert(mesh.matID).second)
                        continue;

                    const auto& name = material->second.name;
                    const std::string id = std::to_string(mesh.matID);
                    const std::string label = (name.empty() ? "Material " + id : name + " [" + id + "]") + "###material";
                    ImGui::PushID(static_cast<int>(mesh.matID));
                    if (ImGui::CollapsingHeader(label.c_str(), shown.size() == 1 ? ImGuiTreeNodeFlags_DefaultOpen : ImGuiTreeNodeFlags_None))
                    {
                        for (std::size_t i = 0; i < std::size(textureSlots); ++i)
                        {
                            const auto& slot = textureSlots[i];
                            ImGui::PushID(slot.label);
                            ImGui::SeparatorText(slot.label);
                            drawTexturePreview(resources, material->second.getTexture(slot.resourceName));
                            if (ImGui::Button("Load Texture"))
                                request = TextureTarget{mesh.matID, i};
                            ImGui::PopID();
                        }
                    }
                    ImGui::PopID();
                }
            }
        }
        ImGui::End();

        if (!open)
        {
            materialInspectorEntity.reset();
            textureTarget.reset();
            if (dialog.isOpened())
                dialog.close();
            return;
        }

        if (request)
        {
            std::error_code error;
            IGFD::FileDialogConfig config;
            config.path = fs::is_directory("../assets/textures", error) ? "../assets/textures" : "assets/textures";
            config.flags = ImGuiFileDialogFlags_Modal | ImGuiFileDialogFlags_CaseInsensitiveExtentionFiltering
                | ImGuiFileDialogFlags_DisableCreateDirectoryButton;
            textureTarget = request;
            textureBrowserError.clear();
            dialog.openDialog(dialogKey, "Load Texture",
                "Images{.png,.jpg,.jpeg,.bmp,.tga,.psd,.gif,.hdr,.pic,.pnm,.ppm,.pgm}", config);
        }

        if (!dialog.display(dialogKey, ImGuiWindowFlags_NoDocking, ImVec2(500.0f, 350.0f)))
            return;

        if (dialog.isOk() && textureTarget)
        {
            const auto material = resources.materials.find(textureTarget->materialID);
            const auto& slot = textureSlots[textureTarget->slot];
            try
            {
                if (material != resources.materials.end())
                {
                    const auto textureID = resources.createTextureImage(
                        dialog.getFilePathName(IGFD_ResultMode_KeepInputFile),
                        slot.format);

                    material->second.setTexture(slot.resourceName, textureID);
                }
            }
            catch (const std::exception& error)
            {
                textureBrowserError = "Cannot load texture: " + std::string(error.what());
            }
        }
        dialog.close();
        textureTarget.reset();
    }
}
