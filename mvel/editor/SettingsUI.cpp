#include "EditorUI.hpp"
#include <mvel/MvelEngine.hpp>
#include <glm/gtc/type_ptr.hpp>

namespace mvel
{
    void EditorUI::settingsWin(Scene *scene)
    {
        ImGui::SetNextWindowSize(ImVec2(400.0f, 600.0f), ImGuiCond_FirstUseEver);
        ImGui::SetNextWindowPos(ImVec2(100.0f, 10.0f), ImGuiCond_FirstUseEver);

        if (ImGui::Begin("EDITOR PANEL"))
        {
            cameraSettingsFrame(scene);
            lightSettingsFrame(scene);
            msaaSettingsFrame();
        }
        ImGui::End();
    }

    void EditorUI::cameraSettingsFrame(Scene *scene)
    {
        if (ImGui::CollapsingHeader("Camera", ImGuiTreeNodeFlags_DefaultOpen))
        {
            mvel::Camera& camera = scene->getCamera();

            ImGui::DragFloat3("Position", glm::value_ptr(camera.settings.pos), 0.1f);

            ImGui::Separator();

            ImGui::SliderFloat("FOV", &camera.settings.fov, 10.0f, 120.0f);
            ImGui::SliderFloat("Speed", &camera.settings.speed, 0.1f, 100.0f);
            ImGui::DragFloat("Sensitivity", &camera.settings.sensitivity, 0.01f, 0.01f, 1.0f);

            ImGui::Separator();

            ImGui::DragFloat("Near Plane", &camera.settings.near_plane, 0.05f, 0.01f, 10.0f);
            ImGui::DragFloat("Far Plane", &camera.settings.far_plane, 5.0f, 10.0f, 2000.0f);

            ImGui::Checkbox("Lock Movement", &camera.movement_lock);
        }
    }

    void EditorUI::lightSettingsFrame(Scene *scene)
    {
        if (ImGui::CollapsingHeader("Light", ImGuiTreeNodeFlags_DefaultOpen))
        {
            mvel::DirLight& light = scene->getLight();

            ImGui::DragFloat4("direction", glm::value_ptr(light.direction), 0.1f);
            ImGui::DragFloat4("color", glm::value_ptr(light.color), 0.1f, 0.0f, 255.0f);
            ImGui::DragFloat4("ambient", glm::value_ptr(light.ambient), 0.1f);
        }
    }

    void EditorUI::msaaSettingsFrame()
    {
        if (ImGui::CollapsingHeader("MSAA", ImGuiTreeNodeFlags_DefaultOpen))
        {
            auto& msaaSamples = MvelEngine::get().vctx.device.msaaSamples;
            auto &maxSamples = MvelEngine::get().vctx.device.maxMsaaSamples;

            const vk::SampleCountFlagBits sampleCounts[] = {
                vk::SampleCountFlagBits::e1,
                vk::SampleCountFlagBits::e2,
                vk::SampleCountFlagBits::e4,
                vk::SampleCountFlagBits::e8,
                vk::SampleCountFlagBits::e16,
                vk::SampleCountFlagBits::e32,
                vk::SampleCountFlagBits::e64
            };

            std::string currentLabel = (msaaSamples == vk::SampleCountFlagBits::e1) ? "None" : vk::to_string(msaaSamples);

            if (ImGui::BeginCombo("MSAA##sample_count", currentLabel.c_str()))
            {
                for (auto count : sampleCounts)
                {
                    if (count <= maxSamples)
                    {
                        std::string label = (count == vk::SampleCountFlagBits::e1) ? "None" : vk::to_string(count);
                        bool isSelected = (msaaSamples == count);

                        if (ImGui::Selectable(label.c_str(), isSelected))
                        {
                            MvelEngine::get().vctx.device.msaaSamples = count;
                            MvelEngine::get().vctx.pipelineManager.msaaChanged = true;
                        }

                        if (isSelected)
                        {
                            ImGui::SetItemDefaultFocus();
                        }
                    }
                }
                ImGui::EndCombo();
            }

            ImGui::Separator();
        }
    }
}
