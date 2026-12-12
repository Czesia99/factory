#include <mvel/scene/Skybox.hpp>
#include <mvel/shapes/cube.hpp>
#include <mvel/Material.hpp>
#include <mvel/MvelEngine.hpp>
#include <algorithm>
#include <filesystem>
#include <string>

namespace mvel
{
    void Skybox::ensureMesh()
    {
        if (skyboxMeshID) {
            return;
        }

        auto vertices = cube_vertices;
        for (auto& vertex : vertices) {
            if (vertex.normal.z < 0.0f) {
                vertex.texCoord.x = 1.0f - vertex.texCoord.x;
            }
        }

        auto &rm = MvelEngine::get().vctx.resourceManager;
        skyboxMeshID = rm.createMesh(vertices, cube_indices);
    }

    void Skybox::setSkybox(const std::string &path)
    {
        auto &rm = MvelEngine::get().vctx.resourceManager;
        const std::filesystem::path folderPath{std::u8string(path.begin(), path.end())};
        std::array<uint32_t, 6> textureIDs;
        for (std::size_t face = 0; face < faceFiles.size(); ++face) {
            const auto texturePath = (folderPath / faceFiles[face]).generic_u8string();
            textureIDs[face] = rm.createTextureImage(std::string(texturePath.begin(), texturePath.end()));
        }

        ensureMesh();
        for (std::size_t face = 0; face < faceFiles.size(); ++face) {
            const auto textureID = textureIDs[face];
            if (!skyboxTextureIDs[face])
            {
                const auto materialID = static_cast<uint32_t>(rm.materials.size());
                rm.materials.emplace(materialID, Material{});
                skyboxMaterialIDs[face] = materialID;
            }
            rm.materials.at(skyboxMaterialIDs[face]).setTexture("skyFace", textureID);

            skyboxTextureIDs[face] = textureID;
        }

        skyboxFolder = path;
        loaded = true;
    }

    void Skybox::setFaceTexture(std::size_t face, const std::string &path)
    {
        auto &configuredTextureID = skyboxTextureIDs.at(face);
        auto &rm = MvelEngine::get().vctx.resourceManager;
        const auto textureID = rm.createTextureImage(path);
        ensureMesh();

        if (!skyboxTextureIDs[face])
        {
            const auto materialID = static_cast<uint32_t>(rm.materials.size());
            rm.materials.emplace(materialID, Material{});
            skyboxMaterialIDs[face] = materialID;
        }

        rm.materials.at(skyboxMaterialIDs[face]).setTexture("skyFace", textureID);
        configuredTextureID = textureID;
        loaded = std::all_of(skyboxTextureIDs.begin(), skyboxTextureIDs.end(),
                             [](const auto &id) { return id.has_value(); });
    }
}
