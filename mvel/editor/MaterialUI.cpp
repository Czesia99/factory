#include "EditorUI.hpp"
#include "imgui.h"
#include "imgui_impl_vulkan.h"
#include <mvel/Material.hpp>
#include <mvel/MaterialPacking.hpp>
#include <mvel/MvelEngine.hpp>
#include <mvel/ecs/components/RenderComponent.hpp>
#include <mvel/vkapi/Pipeline.hpp>
#include <ImGuiFileDialog.h>

#include <algorithm>
#include <exception>
#include <filesystem>
#include <stdexcept>
#include <type_traits>
#include <unordered_map>

namespace mvel
{
    namespace
    {
        bool isMaterialTexture(const ShaderBinding& resource)
        {
            return resource.set == 1 && resource.count == 1
                && resource.type == vk::DescriptorType::eCombinedImageSampler;
        }

        const char* nameForID(const auto& index, uint32_t id)
        {
            for (const auto& [name, entryID] : index)
            {
                if (entryID == id)
                    return name.empty() ? nullptr : name.c_str();
            }
            return nullptr;
        }

        void validateMaterialForPipeline(const Material& material,
            const PipelineInstance& pipeline, const ResourceManager& resources)
        {
            for (const auto& resource : pipeline.shaderInterface.bindings)
            {
                if (resource.set != 1)
                    continue;

                if (resource.count != 1)
                    throw std::invalid_argument("Unsupported descriptor array: " + resource.name);

                if (isMaterialTexture(resource))
                {
                    const auto texture = resources.textures.find(material.getTexture(resource.name));
                    if (texture == resources.textures.end()
                        || texture->second.view == VK_NULL_HANDLE
                        || texture->second.sampler == VK_NULL_HANDLE)
                    {
                        throw std::invalid_argument("Unavailable material texture: " + resource.name);
                    }
                }
                else if (resource.type == vk::DescriptorType::eUniformBuffer)
                {
                    (void)packMaterialBlock(resource, material);
                }
                else
                {
                    throw std::invalid_argument("Unsupported material resource: " + resource.name);
                }
            }
        }

        template<typename Scalar>
        bool editNumericParameter(Material& material, const ShaderInterface& shader,
            const ShaderField& field, ImGuiDataType dataType)
        {
            const auto* stored = material.findParameter(field.path);
            const auto edit = [&]<typename T>()
            {
                T value(0);
                if (stored)
                {
                    const auto* current = std::get_if<T>(stored);
                    if (!current)
                    {
                        ImGui::TextDisabled("%s (incompatible stored value)", field.path.c_str());
                        return false;
                    }
                    value = *current;
                }

                constexpr float speed = std::is_same_v<Scalar, float> ? 0.01f : 1.0f;
                bool changed;
                if constexpr (std::is_same_v<T, Scalar>)
                    changed = ImGui::DragScalar(field.path.c_str(), dataType, &value, speed);
                else
                    changed = ImGui::DragScalarN(field.path.c_str(), dataType, &value[0], T::length(), speed);

                if (changed)
                    material.set(shader, field.path, value);
                return changed;
            };

            switch (field.vectorSize)
            {
                case 1: return edit.template operator()<Scalar>();
                case 2: return edit.template operator()<glm::vec<2, Scalar, glm::defaultp>>();
                case 3: return edit.template operator()<glm::vec<3, Scalar, glm::defaultp>>();
                case 4: return edit.template operator()<glm::vec<4, Scalar, glm::defaultp>>();
                default:
                    ImGui::TextDisabled("%s (unsupported parameter type)", field.path.c_str());
                    return false;
            }
        }

        bool drawMaterialParameter(Material& material, const ShaderInterface& shader, const ShaderField& field)
        {
            if (field.matrixRows != 0 || field.matrixColumns != 0)
            {
                ImGui::TextDisabled("%s (matrix upload not supported)", field.path.c_str());
                return false;
            }

            if (field.bitWidth == 32)
            {
                switch (field.scalarType)
                {
                    case ShaderScalarType::Float:
                        return editNumericParameter<float>(material, shader, field, ImGuiDataType_Float);
                    case ShaderScalarType::Int:
                        return editNumericParameter<int32_t>(material, shader, field, ImGuiDataType_S32);
                    case ShaderScalarType::UInt:
                        return editNumericParameter<uint32_t>(material, shader, field, ImGuiDataType_U32);
                    case ShaderScalarType::Unknown:
                        break;
                }
            }
            ImGui::TextDisabled("%s (unsupported parameter type)", field.path.c_str());
            return false;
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
        if (!materialInspectorOpen)
            return;

        namespace fs = std::filesystem;
        static ImGuiFileDialog dialog;
        constexpr const char* dialogKey = "MaterialTextureFile";
        const auto closeTextureDialog = [&]
        {
            textureTarget.reset();
            if (dialog.isOpened())
                dialog.close();
        };

        auto& engine = MvelEngine::get();
        auto& coordinator = engine.coordinator;
        const bool hasRender = selectedEntity && coordinator.HasComponent<RenderComponent>(*selectedEntity);
        if (materialInspectorEntity != selectedEntity || !hasRender)
        {
            materialInspectorEntity = selectedEntity;
            materialInspectorError.clear();
            closeTextureDialog();
        }

        ImGui::SetNextWindowSize(ImVec2(520.0f, 620.0f), ImGuiCond_FirstUseEver);
        const bool visible = ImGui::Begin("Material Inspector", &materialInspectorOpen);
        if (!hasRender)
        {
            if (visible)
                ImGui::TextDisabled("%s", selectedEntity ? "This object has no Render Component" : "Select an object in the Hierarchy");
            ImGui::End();
            return;
        }

        auto& resources = engine.vctx.resourceManager;
        const auto& pipelineManager = engine.vctx.pipelineManager;
        const auto defaultPipelineID = pipelineManager.getPipelineID("default");
        const auto& pipelines = pipelineManager.getPipelines();
        auto& render = coordinator.GetComponent<RenderComponent>(*materialInspectorEntity);
        const auto model = resources.models.find(render.modelID);

        std::optional<TextureTarget> request;
        if (visible)
        {
            if (!materialInspectorError.empty())
                ImGui::TextWrapped("%s", materialInspectorError.c_str());

            if (model == resources.models.end() || model->second.empty())
                ImGui::TextDisabled("No materials for this model");
            else
            {
                const auto& meshes = model->second;
                ImGui::PushID(static_cast<int>(*materialInspectorEntity));
                ImGui::PushID(static_cast<int>(render.modelID));

                const auto validatePipeline = [&](const Material& material, const PipelineInstance& pipeline)
                {
                    validateMaterialForPipeline(material, pipeline, resources);
                    if (pipeline.name == "anime")
                    {
                        const auto outlineID = pipelineManager.getPipelineID("anime_outline");
                        validateMaterialForPipeline(material, pipelineManager.getPipeline(outlineID), resources);
                    }
                };

                const auto objectPipeline = render.pipelineID ? pipelines.find(*render.pipelineID) : pipelines.end();
                const char* objectPipelineLabel = !render.pipelineID ? "Use material pipelines"
                    : objectPipeline == pipelines.end() ? "Unavailable" : objectPipeline->second.name.c_str();
                if (ImGui::BeginCombo("Object Pipeline", objectPipelineLabel))
                {
                    if (ImGui::Selectable("Use material pipelines", !render.pipelineID))
                    {
                        render.pipelineID.reset();
                        closeTextureDialog();
                        materialInspectorError.clear();
                    }

                    for (const auto& [id, pipeline] : pipelines)
                    {
                        if (pipeline.name == "skybox" || pipeline.name == "anime_outline")
                            continue;

                        ImGui::PushID(static_cast<int>(id));
                        const bool selected = render.pipelineID == id;
                        if (ImGui::Selectable(pipeline.name.c_str(), selected) && !selected)
                        {
                            try
                            {
                                for (std::size_t slot = 0; slot < meshes.size(); ++slot)
                                {
                                    const auto matID = render.materialOverrides.resolve(slot, meshes[slot].matID);
                                    validatePipeline(resources.materials.at(matID), pipeline);
                                }
                                render.pipelineID = id;
                                closeTextureDialog();
                                materialInspectorError.clear();
                            }
                            catch (const std::exception& error)
                            {
                                materialInspectorError = "Cannot change object pipeline: " + std::string(error.what());
                            }
                        }
                        if (selected)
                            ImGui::SetItemDefaultFocus();
                        ImGui::PopID();
                    }
                    ImGui::EndCombo();
                }

                auto& overrides = render.materialOverrides.bySlot;
                const auto firstMaterialID = render.materialOverrides.resolve(0, meshes.front().matID);
                const bool alreadyUnified = overrides.size() == meshes.size()
                    && std::ranges::all_of(overrides, [&](const auto& entry) { return entry.second == firstMaterialID; });
                ImGui::BeginDisabled(alreadyUnified);
                if (ImGui::Button("Use One Material for This Object"))
                {
                    try
                    {
                        MaterialOverrides unified;
                        unified.bySlot.reserve(meshes.size());
                        for (std::size_t slot = 0; slot < meshes.size(); ++slot)
                            unified.bySlot.emplace(slot, firstMaterialID);

                        const auto cloneID = resources.cloneMaterial(firstMaterialID);
                        for (auto& entry : unified.bySlot)
                            entry.second = cloneID;
                        overrides.swap(unified.bySlot);
                        materialInspectorError.clear();
                    }
                    catch (const std::exception& error)
                    {
                        materialInspectorError = "Cannot use one material: " + std::string(error.what());
                    }
                }
                ImGui::SetItemTooltip("Copy the first sub-mesh's material and replace all material assignments on this object.");
                ImGui::EndDisabled();

                std::unordered_map<uint32_t, std::size_t> localUsers;
                for (const auto& entry : overrides)
                    ++localUsers[entry.second];

                const auto isUnique = [&](std::size_t slot)
                {
                    const auto it = overrides.find(slot);
                    return it != overrides.end() && localUsers.at(it->second) == 1;
                };

                const auto makeUnique = [&](std::size_t slot)
                {
                    const auto previous = overrides.find(slot);
                    const auto sourceID = render.materialOverrides.resolve(slot, meshes[slot].matID);
                    const auto cloneID = resources.cloneMaterial(sourceID);
                    if (previous != overrides.end())
                    {
                        --localUsers.at(sourceID);
                        previous->second = cloneID;
                    }
                    else
                        overrides.emplace(slot, cloneID);
                    localUsers.emplace(cloneID, 1);
                    return cloneID;
                };

                ImGui::BeginDisabled(localUsers.size() == meshes.size());
                if (ImGui::Button("Make All Materials Unique"))
                {
                    try
                    {
                        for (std::size_t slot = 0; slot < meshes.size(); ++slot)
                        {
                            if (!isUnique(slot))
                                makeUnique(slot);
                        }
                        materialInspectorError.clear();
                    }
                    catch (const std::exception& error)
                    {
                        materialInspectorError = "Cannot make all materials unique: " + std::string(error.what());
                    }
                }
                ImGui::EndDisabled();
                ImGui::Separator();

                for (std::size_t slot = 0; slot < meshes.size(); ++slot)
                {
                    auto matID = render.materialOverrides.resolve(slot, meshes[slot].matID);
                    const auto material = resources.materials.find(matID);
                    if (material == resources.materials.end())
                    {
                        ImGui::TextDisabled("Sub-mesh %zu: material unavailable", slot);
                        continue;
                    }

                    const std::string label = "Sub-mesh " + std::to_string(slot) + ": "
                        + (material->second.name.empty() ? "Material" : material->second.name)
                        + " [" + std::to_string(matID) + "]###material";
                    ImGui::PushID(static_cast<int>(slot));
                    if (ImGui::CollapsingHeader(label.c_str(), slot == 0 ? ImGuiTreeNodeFlags_DefaultOpen : ImGuiTreeNodeFlags_None))
                    {
                        bool local = overrides.contains(slot);
                        if (!isUnique(slot) && ImGui::Button("Make Unique for This Object"))
                        {
                            try
                            {
                                matID = makeUnique(slot);
                                local = true;
                                materialInspectorError.clear();
                            }
                            catch (const std::exception& error)
                            {
                                materialInspectorError = "Cannot make material unique: " + std::string(error.what());
                            }
                        }

                        if (local && localUsers.at(matID) > 1)
                            ImGui::TextDisabled("Local shared material: changes affect the sub-meshes using it on this object.");
                        else if (local)
                            ImGui::TextDisabled("Local material: only this sub-mesh on this object is affected.");
                        else
                            ImGui::TextDisabled("Shared material: changes affect every sub-mesh using it.");

                        auto& editedMaterial = resources.materials.at(matID);
                        const auto currentPipelineID = editedMaterial.pipelineID.value_or(defaultPipelineID);
                        const auto currentPipeline = pipelines.find(currentPipelineID);
                        const char* pipelineLabel = currentPipeline != pipelines.end()
                            ? currentPipeline->second.name.c_str() : "Unavailable";

                        ImGui::BeginDisabled(render.pipelineID.has_value());
                        if (ImGui::BeginCombo("Material Pipeline", pipelineLabel))
                        {
                            for (const auto& [id, pipeline] : pipelines)
                            {
                                if (pipeline.name == "skybox" || pipeline.name == "anime_outline")
                                    continue;

                                ImGui::PushID(static_cast<int>(id));
                                const bool selected = currentPipelineID == id;
                                if (ImGui::Selectable(pipeline.name.c_str(), selected))
                                {
                                    try
                                    {
                                        validatePipeline(editedMaterial, pipeline);
                                        editedMaterial.pipelineID = id;
                                        materialInspectorError.clear();
                                    }
                                    catch (const std::exception& error)
                                    {
                                        materialInspectorError = "Cannot change material pipeline: " + std::string(error.what());
                                    }
                                }
                                if (selected)
                                    ImGui::SetItemDefaultFocus();
                                ImGui::PopID();
                            }
                            ImGui::EndCombo();
                        }
                        ImGui::EndDisabled();
                        if (render.pipelineID)
                            ImGui::TextDisabled("Overridden by Object Pipeline");

                        const auto activePipelineID = render.pipelineID.value_or(editedMaterial.pipelineID.value_or(defaultPipelineID));
                        const auto activePipeline = pipelines.find(activePipelineID);
                        if (activePipeline == pipelines.end())
                            ImGui::TextDisabled("No shader interface available");
                        else
                        {
                            ImGui::PushID(static_cast<int>(activePipelineID));
                            const auto& shader = activePipeline->second.shaderInterface;
                            bool hasResources = false;
                            for (const auto& resource : shader.bindings)
                            {
                                if (resource.set != 1)
                                    continue;

                                hasResources = true;
                                ImGui::PushID(static_cast<int>(resource.binding));
                                ImGui::SeparatorText(resource.name.c_str());

                                if (isMaterialTexture(resource))
                                {
                                    const auto textureID = editedMaterial.findTexture(resource.name);
                                    if (textureID)
                                        drawTexturePreview(resources, *textureID);
                                    else
                                        ImGui::TextDisabled("No texture assigned");

                                    const auto texture = textureID ? resources.textures.find(*textureID) : resources.textures.end();
                                    const bool isColor = resource.name == "diffuseMap" || resource.name == "skyFace";
                                    VkFormat format = isColor ? VK_FORMAT_R8G8B8A8_SRGB : VK_FORMAT_R8G8B8A8_UNORM;
                                    // Texture 0 is the loader fallback, not a format choice for this slot.
                                    if (texture != resources.textures.end() && *textureID != 0)
                                        format = texture->second.format;

                                    const auto requestTexture = [&](VkFormat importFormat)
                                    {
                                        request = TextureTarget{render.modelID, slot, matID, activePipelineID,
                                            resource.name, importFormat};
                                    };

                                    if (ImGui::Button("Load Texture"))
                                        requestTexture(format);
                                    ImGui::SameLine();
                                    if (ImGui::Button("Load As..."))
                                        ImGui::OpenPopup("Texture Format");
                                    if (ImGui::BeginPopup("Texture Format"))
                                    {
                                        if (ImGui::MenuItem("sRGB (color)"))
                                            requestTexture(VK_FORMAT_R8G8B8A8_SRGB);
                                        if (ImGui::MenuItem("Linear (data)"))
                                            requestTexture(VK_FORMAT_R8G8B8A8_UNORM);
                                        ImGui::EndPopup();
                                    }
                                }
                                else if (resource.type == vk::DescriptorType::eUniformBuffer && resource.count == 1)
                                {
                                    try
                                    {
                                        for (const auto& field : resource.fields)
                                        {
                                            if (drawMaterialParameter(editedMaterial, shader, field))
                                                materialInspectorError.clear();
                                        }
                                    }
                                    catch (const std::exception& error)
                                    {
                                        materialInspectorError = "Cannot edit material parameter: " + std::string(error.what());
                                    }
                                }
                                else
                                    ImGui::TextDisabled("Unsupported material resource");

                                ImGui::PopID();
                            }
                            if (!hasResources)
                                ImGui::TextDisabled("This shader has no material resources");
                            ImGui::PopID();
                        }
                    }
                    ImGui::PopID();
                }
                ImGui::PopID();
                ImGui::PopID();
            }
        }
        ImGui::End();

        if (!materialInspectorOpen)
        {
            materialInspectorEntity.reset();
            closeTextureDialog();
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
            materialInspectorError.clear();
            dialog.openDialog(dialogKey, "Load Texture",
                "Images{.png,.jpg,.jpeg,.bmp,.tga,.psd,.gif,.hdr,.pic,.pnm,.ppm,.pgm}", config);
        }

        if (!dialog.display(dialogKey, ImGuiWindowFlags_NoDocking, ImVec2(500.0f, 350.0f)))
            return;

        if (dialog.isOk() && textureTarget)
        {
            try
            {
                const auto& target = *textureTarget;
                const auto material = resources.materials.find(target.materialID);
                const auto pipeline = pipelines.find(target.pipelineID);
                if (render.modelID != target.modelID
                    || model == resources.models.end()
                    || target.slot >= model->second.size()
                    || render.materialOverrides.resolve(target.slot, model->second[target.slot].matID) != target.materialID
                    || material == resources.materials.end() || pipeline == pipelines.end()
                    || render.pipelineID.value_or(material->second.pipelineID.value_or(defaultPipelineID)) != target.pipelineID)
                    throw std::runtime_error("The selected material or pipeline has changed");

                if (!std::ranges::any_of(pipeline->second.shaderInterface.bindings, [&](const auto& resource)
                    { return isMaterialTexture(resource) && resource.name == target.resourceName; }))
                    throw std::runtime_error("The shader no longer uses " + target.resourceName);

                const auto textureID = resources.createTextureImage(
                    dialog.getFilePathName(IGFD_ResultMode_KeepInputFile), target.format);
                material->second.setTexture(target.resourceName, textureID);
            }
            catch (const std::exception& error)
            {
                materialInspectorError = "Cannot load texture: " + std::string(error.what());
            }
        }
        closeTextureDialog();
    }
}
