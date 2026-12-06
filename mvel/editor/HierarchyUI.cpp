#include "EditorUI.hpp"
#include "imgui.h"
#include <mvel/MvelEngine.hpp>
#include <mvel/ecs/Coordinator.hpp>
#include <mvel/ecs/components/Name.hpp>
#include <mvel/ecs/components/RenderComponent.hpp>
#include <mvel/ecs/components/Transform.hpp>
#include <mvel/loaders/AssimpLoader.hpp>
#include <ImGuiFileDialog.h>
#include <assimp/Importer.hpp>
#include <misc/cpp/imgui_stdlib.h>
#include <glm/trigonometric.hpp>
#include <glm/gtc/type_ptr.hpp>
#include <algorithm>
#include <exception>
#include <filesystem>

namespace mvel
{
    namespace
    {
        std::string modelPathString(const std::filesystem::path& path)
        {
            const auto utf8 = path.generic_u8string();
            return std::string(utf8.begin(), utf8.end());
        }

        template<typename T>
        bool componentHeader(Coordinator& coordinator, Entity entity, const char* label)
        {
            if (!coordinator.HasComponent<T>(entity))
                return false;

            ImGui::PushID(label);
            const bool remove = ImGui::SmallButton("-");
            ImGui::SetItemTooltip("Remove %s", label);
            if (remove)
            {
                coordinator.RemoveComponent<T>(entity);
                ImGui::PopID();
                return false;
            }

            ImGui::SameLine();
            const bool expanded = ImGui::CollapsingHeader(label, ImGuiTreeNodeFlags_DefaultOpen);
            ImGui::PopID();
            return expanded;
        }
    }

    void EditorUI::hierarchyWin(Scene& scene)
    {
        ImGui::SetNextWindowSize(ImVec2(400.0f, 600.0f), ImGuiCond_FirstUseEver);
        ImGui::SetNextWindowPos(ImVec2(520.0f, 10.0f), ImGuiCond_FirstUseEver);

        bool focusInspector = false;
        if (ImGui::Begin("HIERARCHY PANEL"))
        {
            auto& engine = MvelEngine::get();
            auto& coordinator = engine.coordinator;

            const auto& entities = scene.getEntities();

            ImGui::BeginDisabled(entities.size() >= MAX_ENTITIES);
            if (ImGui::Button("+"))
            {
                const Entity entity = scene.createEntity();
                coordinator.AddComponent(entity, NameComponent{.name = "Entity " + std::to_string(entity)});
                coordinator.AddComponent(entity, Transform{});
                selectedEntity = entity;
                focusInspector = true;
            }
            ImGui::EndDisabled();

            ImGui::SameLine();
            ImGui::BeginDisabled(!selectedEntity);
            if (ImGui::Button("-") && selectedEntity)
            {
                scene.destroyEntity(*selectedEntity);
                clearSelection();
                focusInspector = false;
            }
            ImGui::SetItemTooltip("Delete selected entity");
            ImGui::EndDisabled();
            ImGui::Separator();

            if (entities.empty())
                ImGui::TextDisabled("No entities");

            for (Entity entity : entities)
            {
                const auto* name = coordinator.HasComponent<NameComponent>(entity) ? &coordinator.GetComponent<NameComponent>(entity) : nullptr;
                const std::string label = (name && !name->name.empty() ? name->name : "Entity " + std::to_string(entity)) + "###entity";

                ImGui::PushID(static_cast<int>(entity));
                if (ImGui::Selectable(label.c_str(), selectedEntity == entity))
                {
                    selectedEntity = entity;
                    focusInspector = true;
                }
                ImGui::PopID();
            }

            ImGui::Separator();
            if (ImGui::CollapsingHeader("clouds", ImGuiTreeNodeFlags_DefaultOpen))
            {
                auto& renderer = engine.vctx.renderer;
                ImGui::SliderFloat3("cloudOffset", glm::value_ptr(renderer.cloudOffset), -1000.0f, 1000.0f);
                ImGui::InputFloat("cloudScale", &renderer.cloudScale);
                ImGui::SliderFloat("densityThreshold", &renderer.densityThreshold, 0.0f, 1.0f);
                ImGui::SliderFloat("densityMultiplier", &renderer.densityMultiplier, 0.0f, 10.0f);
            }
        }
        ImGui::End();

        if (focusInspector)
        {
            ImGui::SetNextWindowFocus();
            ImGui::SetNextWindowCollapsed(false);
        }
    }

    void EditorUI::inspectorWin(const Scene& scene)
    {
        if (!selectedEntity)
            return;

        auto& engine = MvelEngine::get();
        const Entity entity = *selectedEntity;
        const auto& entities = scene.getEntities();
        if (std::ranges::find(entities, entity) == entities.end())
        {
            selectedEntity.reset();
            return;
        }

        ImGui::SetNextWindowSize(ImVec2(400.0f, 600.0f), ImGuiCond_FirstUseEver);
        ImGui::SetNextWindowPos(ImVec2(940.0f, 10.0f), ImGuiCond_FirstUseEver);
        bool keepOpen = true;

        if (ImGui::Begin("Inspector", &keepOpen))
        {
            auto& coordinator = engine.coordinator;
            ImGui::PushID(static_cast<int>(entity));

            if (componentHeader<NameComponent>(coordinator, entity, "Name Component"))
                ImGui::InputText("Name", &coordinator.GetComponent<NameComponent>(entity).name);

            if (componentHeader<Transform>(coordinator, entity, "Transform Component"))
            {
                auto& transform = coordinator.GetComponent<Transform>(entity);
                ImGui::DragFloat3("Position", glm::value_ptr(transform.position), 0.1f);

                glm::vec3 rotationDegrees = glm::degrees(transform.rotation);
                if (ImGui::DragFloat3("Rotation", glm::value_ptr(rotationDegrees), 1.0f, 0.0f, 0.0f, "%.1f"))
                    transform.rotation = glm::radians(rotationDegrees);

                ImGui::DragFloat3("Scale", glm::value_ptr(transform.scale), 0.01f);
            }

            if (componentHeader<RenderComponent>(coordinator, entity, "Render Component"))
            {
                auto& render = coordinator.GetComponent<RenderComponent>(entity);
                const auto& pipelines = engine.vctx.pipelineManager.getPipelines();
                const auto currentPipeline = pipelines.find(render.pipelineID);
                const char* pipelineLabel = currentPipeline != pipelines.end() ? currentPipeline->second.name.c_str() : "Unavailable";

                if (ImGui::BeginCombo("Pipeline", pipelineLabel))
                {
                    for (const auto& [id, pipeline] : pipelines)
                    {
                        if (pipeline.name == "skybox") continue;

                        ImGui::PushID(static_cast<int>(id));
                        const bool selected = render.pipelineID == id;

                        if (ImGui::Selectable(pipeline.name.c_str(), selected))
                            render.pipelineID = id;
                        if (selected)
                            ImGui::SetItemDefaultFocus();
                        ImGui::PopID();
                    }
                    ImGui::EndCombo();
                }

                const auto& resources = engine.vctx.resourceManager;
                const char* modelLabel = "Unavailable";

                for (const auto& [path, id] : resources.modelPathIndex)
                {
                    if (id == render.modelID && resources.models.contains(id))
                    {
                        modelLabel = path.c_str();
                        break;
                    }
                }

                if (ImGui::BeginCombo("Model", modelLabel))
                {
                    for (const auto& [path, id] : resources.modelPathIndex)
                    {
                        if (!resources.models.contains(id))
                            continue;

                        const bool selected = render.modelID == id;
                        if (ImGui::Selectable(path.c_str(), selected))
                            render.modelID = id;
                        if (selected)
                            ImGui::SetItemDefaultFocus();
                    }
                    ImGui::EndCombo();
                }
                modelBrowser(render);
                ImGui::SameLine();
                ImGui::BeginDisabled(!resources.models.contains(render.modelID));
                if (ImGui::Button("Inspect Material"))
                {
                    materialInspectorEntity = entity;
                    textureBrowserError.clear();
                    ImGui::SetWindowFocus("Material Inspector");
                }
                ImGui::EndDisabled();
                if (!modelBrowserError.empty())
                    ImGui::TextWrapped("%s", modelBrowserError.c_str());
            }
            ImGui::Separator();
            if (ImGui::Button("Add Component"))
                ImGui::OpenPopup("Component Menu");

            if (ImGui::BeginPopup("Component Menu"))
            {
                const bool hasName = coordinator.HasComponent<NameComponent>(entity);
                const bool hasTransform = coordinator.HasComponent<Transform>(entity);
                const bool hasRender = coordinator.HasComponent<RenderComponent>(entity);

                if (!hasName && ImGui::MenuItem("Name Component"))
                    coordinator.AddComponent(entity, NameComponent{.name = "Entity " + std::to_string(entity)});

                if (!hasTransform && ImGui::MenuItem("Transform Component"))
                    coordinator.AddComponent(entity, Transform{});

                if (!hasRender && ImGui::BeginMenu("Render Component"))
                {
                    const auto& resources = engine.vctx.resourceManager;
                    bool hasLoadedModel = false;
                    for (const auto& [path, id] : resources.modelPathIndex)
                    {
                        if (!resources.models.contains(id))
                            continue;

                        hasLoadedModel = true;
                        if (ImGui::MenuItem(path.c_str()))
                        {
                            const auto pipelineID = engine.vctx.pipelineManager.getPipelineID("default");
                            coordinator.AddComponent(entity, RenderComponent{.pipelineID = pipelineID, .modelID = id});
                        }
                    }
                    if (!hasLoadedModel)
                        ImGui::TextDisabled("No loaded models");

                    ImGui::EndMenu();
                }

                if (hasName && hasTransform && hasRender)
                    ImGui::TextDisabled("No components to add");

                ImGui::EndPopup();
            }
            ImGui::PopID();
        }
        ImGui::End();

        if (!keepOpen)
            selectedEntity.reset();
    }

    void EditorUI::modelBrowser(RenderComponent& render)
    {
        namespace fs = std::filesystem;
        constexpr const char* dialogKey = "ImportEntityModel";
        auto* dialog = ImGuiFileDialog::Instance();
        if (ImGui::Button("Add Model"))
        {
            static const auto filters = [] {
                std::string extensions;
                Assimp::Importer importer;
                importer.GetExtensionList(extensions);
                std::erase(extensions, '*');
                std::ranges::replace(extensions, ';', ',');
                return "Models{" + extensions + "}";
            }();

            std::error_code error;
            IGFD::FileDialogConfig config;
            config.path = fs::is_directory("../assets/models", error) ? "../assets/models" : "assets/models";
            config.flags = ImGuiFileDialogFlags_Modal | ImGuiFileDialogFlags_CaseInsensitiveExtentionFiltering
                | ImGuiFileDialogFlags_DisableCreateDirectoryButton;
            modelBrowserError.clear();
            dialog->openDialog(dialogKey, "Add Model", filters.c_str(), config);
        }

        if (dialog->display(dialogKey, ImGuiWindowFlags_NoDocking, ImVec2(500.0f, 350.0f)))
        {
            if (dialog->isOk())
            {
                try
                {
                    const auto path = fs::u8path(dialog->getFilePathName(IGFD_ResultMode_KeepInputFile));
                    const auto relative = path.lexically_relative(fs::current_path());
                    render.modelID = loadAssimpModel(modelPathString(relative.empty() ? path : relative));
                }
                catch (const std::exception& error)
                {
                    modelBrowserError = "Cannot load model: " + std::string(error.what());
                }
            }
            dialog->close();
        }

    }
}
