#include "EditorUI.hpp"
#include <mvel/MvelEngine.hpp>
#include <mvel/ecs/components/Name.hpp>
#include <misc/cpp/imgui_stdlib.h>
#include <glm/trigonometric.hpp>
#include <glm/gtc/type_ptr.hpp>

namespace mvel
{
    void EditorUI::hierarchyWin()
    {
        ImGui::SetNextWindowSize(ImVec2(400.0f, 600.0f), ImGuiCond_FirstUseEver);
        ImGui::SetNextWindowPos(ImVec2(520.0f, 10.0f), ImGuiCond_FirstUseEver);

        bool focusInspector = false;
        if (ImGui::Begin("HIERARCHY PANEL"))
        {
            auto& engine = MvelEngine::get();
            auto& coordinator = engine.coordinator;

            const auto& entities = engine.renderSystem->mEntities;

            if (entities.empty())
                ImGui::TextDisabled("No renderable objects");

            for (Entity entity : entities)
            {
                const auto* name = coordinator.HasComponent<NameComponent>(entity)
                    ? &coordinator.GetComponent<NameComponent>(entity)
                    : nullptr;
                const std::string label = (name && !name->name.empty()
                    ? name->name : "Entity " + std::to_string(entity)) + "###entity";

                ImGui::PushID(static_cast<int>(entity));
                if (ImGui::Selectable(label.c_str(), selectedEntity == entity))
                {
                    selectedEntity = entity;
                    focusInspector = true;
                }
                ImGui::PopID();
            }
        }
        ImGui::End();

        if (focusInspector)
        {
            ImGui::SetNextWindowFocus();
            ImGui::SetNextWindowCollapsed(false);
        }
    }

    void EditorUI::inspectorWin()
    {
        if (!selectedEntity)
            return;

        auto& engine = MvelEngine::get();
        const Entity entity = *selectedEntity;
        if (!engine.renderSystem->mEntities.contains(entity))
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

            if (ImGui::CollapsingHeader("Name Component", ImGuiTreeNodeFlags_DefaultOpen))
            {
                if (coordinator.HasComponent<NameComponent>(entity))
                    ImGui::InputText("Name", &coordinator.GetComponent<NameComponent>(entity).name);
                else
                    ImGui::TextDisabled("No name component");
            }

            if (ImGui::CollapsingHeader("Transform Component", ImGuiTreeNodeFlags_DefaultOpen))
            {
                auto& transform = coordinator.GetComponent<Transform>(entity);
                ImGui::DragFloat3("Position", glm::value_ptr(transform.position), 0.1f);

                glm::vec3 rotationDegrees = glm::degrees(transform.rotation);
                if (ImGui::DragFloat3("Rotation", glm::value_ptr(rotationDegrees), 1.0f, 0.0f, 0.0f, "%.1f deg"))
                    transform.rotation = glm::radians(rotationDegrees);

                ImGui::DragFloat3("Scale", glm::value_ptr(transform.scale), 0.01f);
            }

            if (ImGui::CollapsingHeader("Render Component", ImGuiTreeNodeFlags_DefaultOpen))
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
            }
            ImGui::PopID();
        }
        ImGui::End();

        if (!keepOpen)
            selectedEntity.reset();
    }
}
