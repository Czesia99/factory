#include "EditorUI.hpp"
#include "imgui.h"
#include <mvel/MvelEngine.hpp>
#include <mvel/loaders/MapLoader.hpp>
#include <glm/gtc/type_ptr.hpp>
#include <ImGuiFileDialog.h>
#include <algorithm>
#include <array>
#include <cctype>
#include <exception>
#include <filesystem>
#include <string>
#include <string_view>

namespace mvel
{
    void EditorUI::settingsWin(Scene *scene)
    {
        ImGui::SetNextWindowSize(ImVec2(400.0f, 600.0f), ImGuiCond_FirstUseEver);
        ImGui::SetNextWindowPos(ImVec2(100.0f, 10.0f), ImGuiCond_FirstUseEver);

        const bool visible = ImGui::Begin("EDITOR PANEL");
        mapSettingsFrame(*scene, visible);
        if (visible)
        {
            cameraSettingsFrame(scene);
            lightSettingsFrame(scene);
            skyboxSettingsFrame(scene);
            msaaSettingsFrame();
            ImGui::Checkbox("show gizmos", &displayGizmos);
        }
        ImGui::End();
    }

    void EditorUI::mapSettingsFrame(Scene& scene, bool showControls)
    {
        namespace fs = std::filesystem;
        static ImGuiFileDialog dialog;
        static Scene* dialogScene = nullptr;
        static bool saving = false;
        constexpr const char* dialogKey = "MapFile";

        if (dialog.isOpened() && dialogScene != &scene)
            dialog.close();

        if (showControls)
        {
            const bool openClicked = ImGui::Button("Open Map");
            ImGui::SameLine();
            const bool saveClicked = ImGui::Button("Save Map");
            if ((openClicked || saveClicked) && !dialog.isOpened())
            {
                IGFD::FileDialogConfig config;
                config.path = "../maps";
                config.flags = ImGuiFileDialogFlags_Modal | ImGuiFileDialogFlags_CaseInsensitiveExtentionFiltering;
                config.flags |= saveClicked ? ImGuiFileDialogFlags_ConfirmOverwrite
                                            : ImGuiFileDialogFlags_DisableCreateDirectoryButton;
                saving = saveClicked;
                dialogScene = &scene;
                mapFileError.clear();
                dialog.openDialog(dialogKey, saving ? "Save Map" : "Open Map", ".json", config);
            }
            if (!mapFileError.empty())
                ImGui::TextWrapped("%s", mapFileError.c_str());
            ImGui::Separator();
        }

        if (!dialog.display(dialogKey, ImGuiWindowFlags_NoDocking, ImVec2(500.0f, 350.0f)))
            return;

        if (dialog.isOk())
        {
            try
            {
                const auto filename = saving ? dialog.getFilePathName() : dialog.getFilePathName(IGFD_ResultMode_KeepInputFile);
                fs::path path{std::u8string(filename.begin(), filename.end())};
                const bool isJson = std::ranges::equal(path.extension().string(), std::string_view{".json"},
                    [](unsigned char actual, char expected) { return std::tolower(actual) == expected; });
                if (!isJson)
                {
                    mapFileError = "Map files must have a .json extension.";
                }
                else if (saving)
                {
                    std::string error;
                    if (!saveMapFile(path, scene))
                        mapFileError = "Cannot save map: " + (error.empty() ? std::string("unknown error") : error);
                }
                else
                {
                    MvelEngine::get().queueMapLoad(scene, std::move(path));
                }
            }
            catch (const std::exception& error)
            {
                mapFileError = (saving ? "Cannot save map: " : "Cannot open map: ") + std::string(error.what());
            }
        }
        dialog.close();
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

    void EditorUI::skyboxSettingsFrame(Scene *scene)
    {
        namespace fs = std::filesystem;
        static ImGuiFileDialog dialog;
        static Scene* dialogScene = nullptr;
        static std::optional<std::size_t> target;
        static std::string browserError;
        constexpr const char* dialogKey = "SkyboxResource";
        constexpr std::size_t folderTarget = 6;
        constexpr std::array<const char*, 6> faceLabels{
            "+X (px.png)", "-X (nx.png)",
            "+Y (py.png)", "-Y (ny.png)",
            "+Z (pz.png)", "-Z (nz.png)"
        };

        if (dialogScene != scene)
        {
            if (dialog.isOpened())
                dialog.close();
            target.reset();
            browserError.clear();
            dialogScene = scene;
        }

        auto& skybox = scene->getSkybox();
        auto& resources = MvelEngine::get().vctx.resourceManager;
        std::optional<std::size_t> request;

        if (ImGui::CollapsingHeader("Skybox", ImGuiTreeNodeFlags_DefaultOpen))
        {
            int configuredFaces = 0;
            for (std::size_t face = 0; face < faceLabels.size(); ++face)
                configuredFaces += skybox.getTextureID(face).has_value();

            if (skybox.isLoaded())
                ImGui::TextUnformatted("Skybox loaded");
            else
                ImGui::TextDisabled("No skybox rendered (%d/6 faces set).", configuredFaces);

            if (!skybox.getFolder().empty())
                ImGui::TextWrapped("Source folder: %s", skybox.getFolder().c_str());

            if (ImGui::Button("Select Skybox Folder"))
                request = folderTarget;
            ImGui::TextWrapped("Folder files: px.png, nx.png, py.png, ny.png, pz.png, nz.png.");

            if (!browserError.empty())
                ImGui::TextWrapped("%s", browserError.c_str());

            for (std::size_t face = 0; face < faceLabels.size(); ++face)
            {
                ImGui::PushID(static_cast<int>(face));
                if (ImGui::TreeNode(faceLabels[face]))
                {
                    if (const auto textureID = skybox.getTextureID(face))
                        drawTexturePreview(resources, *textureID);
                    else
                        ImGui::TextDisabled("No texture selected");

                    if (ImGui::Button("Load Texture"))
                        request = face;
                    ImGui::TreePop();
                }
                ImGui::PopID();
            }
        }

        if (request && !dialog.isOpened())
        {
            std::error_code error;
            IGFD::FileDialogConfig config;
            config.path = skybox.getFolder();
            const fs::path folderPath{std::u8string(config.path.begin(), config.path.end())};
            if (folderPath.empty() || !fs::is_directory(folderPath, error))
            {
                if (fs::is_directory("../assets", error))
                    config.path = "../assets";
                else if (fs::is_directory("assets", error))
                    config.path = "assets";
                else
                    config.path = ".";
            }
            config.flags = ImGuiFileDialogFlags_Modal | ImGuiFileDialogFlags_CaseInsensitiveExtentionFiltering
                | ImGuiFileDialogFlags_DisableCreateDirectoryButton;
            target = request;
            browserError.clear();
            const bool folder = *target == folderTarget;
            dialog.openDialog(dialogKey, folder ? "Select Skybox Folder" : "Select Skybox Face Texture",
                folder ? nullptr : "Images{.png,.jpg,.jpeg,.bmp,.tga,.psd,.gif,.hdr,.pic,.pnm,.ppm,.pgm}", config);
        }

        if (!dialog.display(dialogKey, ImGuiWindowFlags_NoDocking, ImVec2(500.0f, 350.0f)))
            return;

        if (dialog.isOk() && target)
        {
            try
            {
                if (*target == folderTarget)
                    skybox.setSkybox(dialog.getCurrentPath());
                else
                    skybox.setFaceTexture(*target, dialog.getFilePathName(IGFD_ResultMode_KeepInputFile));
            }
            catch (const std::exception& error)
            {
                browserError = "Cannot load skybox: " + std::string(error.what());
            }
        }
        dialog.close();
        target.reset();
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
