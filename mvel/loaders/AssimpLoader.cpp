#include <mvel/loaders/AssimpLoader.hpp>
#include <mvel/Material.hpp>
#include <mvel/MeshItem.hpp>
#include <mvel/MvelEngine.hpp>
#include <mvel/Vertex.hpp>
#include <mvel/tools/Utils.hpp>
#include <mvel/vkapi/ResourceManager.hpp>
#include <mvel/vkapi/Pipeline.hpp>

#include <assimp/Importer.hpp>
#include <assimp/material.h>
#include <assimp/matrix4x4.h>
#include <assimp/mesh.h>
#include <assimp/postprocess.h>
#include <assimp/scene.h>
#include <assimp/texture.h>
#include <assimp/types.h>
#include <glm/glm.hpp>
#include <vulkan/vulkan_core.h>

#include <algorithm>
#include <cstddef>
#include <exception>
#include <filesystem>
#include <iostream>
#include <optional>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

namespace mvel
{
    static glm::mat4 aiToGlmMat4(const aiMatrix4x4& from) {
        glm::mat4 to;
        to[0][0] = from.a1; to[1][0] = from.a2; to[2][0] = from.a3; to[3][0] = from.a4;
        to[0][1] = from.b1; to[1][1] = from.b2; to[2][1] = from.b3; to[3][1] = from.b4;
        to[0][2] = from.c1; to[1][2] = from.c2; to[2][2] = from.c3; to[3][2] = from.c4;
        to[0][3] = from.d1; to[1][3] = from.d2; to[2][3] = from.d3; to[3][3] = from.d4;
        return to;
    }

    static std::string findTexturePath(aiMaterial* material,
                                       const std::vector<aiTextureType>& types,
                                       const std::string& materialName,
                                       const std::string& base_dir,
                                       const std::vector<std::string>& keywords)
    {
        aiString texPath;

        // 1. Vérification dans Assimp
        for (auto type : types) {
            if (material->GetTexture(type, 0, &texPath) == AI_SUCCESS) {
                return texPath.C_Str();
            }
        }

        // 2. Fallback dossier disque si Assimp ne trouve rien
        if (!materialName.empty() && std::filesystem::exists(base_dir))
        {
            std::string matNameLower = toLower(materialName);

            for (const auto& entry : std::filesystem::directory_iterator(base_dir))
            {
                if (!entry.is_regular_file()) continue;

                std::string fileName = entry.path().filename().string();
                std::string fileNameLower = toLower(fileName);

                // Si le fichier contient le nom du matériau
                if (fileNameLower.find(matNameLower) != std::string::npos) {
                    for (const auto& kw : keywords) {
                        if (fileNameLower.find(kw) != std::string::npos) {
                            return fileName;
                        }
                    }
                }
            }
        }

        return "";
    }

    // Helper : Charge une texture unique sur le GPU
    static uint32_t loadSingleTexture(const std::string& texPath, const aiScene* scene, const std::string& modelPath,
                                      const std::string& base_dir, VkFormat format)
    {
        if (texPath.empty()) return 0;

        auto &rm = MvelEngine::get().vctx.resourceManager;
        // Vérification texture embarquée
        const auto [embeddedTex, embeddedIndex] = scene->GetEmbeddedTextureAndIndex(texPath.c_str());

        if (embeddedTex) {
            size_t size = (embeddedTex->mHeight == 0) ? embeddedTex->mWidth : embeddedTex->mWidth * embeddedTex->mHeight * 4;
            return rm.createTextureImageFromMemory(embeddedTex->pcData, size,
                                                   {modelPath, "*" + std::to_string(embeddedIndex)}, format);
        } else {
            // Some models (e.g. Sponza) use Windows separators in relative texture paths.
            std::string texturePath = texPath;
            std::replace(texturePath.begin(), texturePath.end(), '\\', '/');
            const std::filesystem::path directory{std::u8string(base_dir.begin(), base_dir.end())};
            const std::filesystem::path source{std::u8string(texturePath.begin(), texturePath.end())};
            const auto utf8 = (directory / source).lexically_normal().generic_u8string();
            const std::string fullPath(utf8.begin(), utf8.end());
            try {
                uint32_t id = rm.createTextureImage(fullPath, format);
                std::cout << "  [Mat] Loaded: " << texPath << " (ID: " << id << ")" << std::endl;
                return id;
            } catch (const std::exception& e) {
                std::cerr << "  [Mat] ERROR loading texture (" << fullPath << "): " << e.what() << std::endl;
            }
        }
        return 0;
    }

    static uint32_t loadMeshMaterial(unsigned int materialIndex, const aiScene* scene, const std::string& modelPath,
                                     const std::string& base_dir, std::vector<std::optional<uint32_t>>& materialIDs)
    {
        auto &rm = MvelEngine::get().vctx.resourceManager;
        const bool hasMaterial = materialIndex < scene->mNumMaterials;
        auto& cachedID = materialIDs[hasMaterial ? materialIndex : scene->mNumMaterials];
        if (cachedID)
            return *cachedID;

        Material mat{};
        mat.pipelineID = PipelineManager::get().getPipelineID("pbr");
        if (!hasMaterial)
        {
            mat.setTexture("diffuseMap", 0);
            mat.setTexture("metallic", 0);
            mat.setTexture("roughnessMap", 0);
            mat.setTexture("normalMap", 0);

            const auto id = static_cast<uint32_t>(rm.materials.size());
            rm.materials.emplace(id, std::move(mat));
            cachedID = id;
            return id;
        }

        aiMaterial* material = scene->mMaterials[materialIndex];

        aiString matName;
        if (material->Get(AI_MATKEY_NAME, matName) == AI_SUCCESS)
            mat.name = matName.C_Str();
        const auto& materialName = mat.name;

        std::cout << "\n[Material Processing] " << materialName << std::endl;

        // 1. Diffuse / BaseColor
        std::string diffPath = findTexturePath(
            material,
            { aiTextureType_DIFFUSE, aiTextureType_BASE_COLOR },
            materialName, base_dir,
            { "basecolor", "diffuse", "albedo", "col" }
        );
        mat.setTexture("diffuseMap", loadSingleTexture(diffPath, scene, modelPath, base_dir, VK_FORMAT_R8G8B8A8_SRGB));

        // 2. Metallic
        std::string metalPath = findTexturePath(
            material,
            { aiTextureType_METALNESS, aiTextureType_SPECULAR },
            materialName, base_dir,
            { "metallic", "metal" }
        );
        mat.setTexture("metallic", loadSingleTexture(metalPath, scene, modelPath, base_dir, VK_FORMAT_R8G8B8A8_UNORM));

        // 3. Roughness
        std::string roughPath = findTexturePath(
            material,
            { aiTextureType_DIFFUSE_ROUGHNESS, static_cast<aiTextureType>(16) }, // 16 = aiTextureType_ROUGHNESS
            materialName, base_dir,
            { "roughness", "rough" }
        );
        mat.setTexture("roughnessMap", loadSingleTexture(roughPath, scene, modelPath, base_dir, VK_FORMAT_R8G8B8A8_UNORM));

        // 4. Normal
        std::string normPath = findTexturePath(
            material,
            { aiTextureType_NORMALS, aiTextureType_HEIGHT },
            materialName, base_dir,
            { "normal", "norm", "nrm" }
        );
        mat.setTexture("normalMap", loadSingleTexture(normPath, scene, modelPath, base_dir, VK_FORMAT_R8G8B8A8_UNORM));

        const auto id = static_cast<uint32_t>(rm.materials.size());
        rm.materials.emplace(id, std::move(mat));
        cachedID = id;
        return id;
    }

    static void processNode(aiNode* node, const aiScene* scene, const glm::mat4& parentTransform,
                            const std::string& modelPath, const std::string& base_dir, std::vector<MeshItem>& outMeshes,
                            std::vector<std::optional<uint32_t>>& materialIDs)
    {
        glm::mat4 nodeTransform = parentTransform * aiToGlmMat4(node->mTransformation);
        glm::mat3 normalMatrix = glm::transpose(glm::inverse(glm::mat3(nodeTransform)));

        std::cout << "[Node] Name: \"" << node->mName.C_Str()
                  << "\" | Meshes: " << node->mNumMeshes
                  << " | Children: " << node->mNumChildren << std::endl;

        for (unsigned int i = 0; i < node->mNumMeshes; i++)
        {
            aiMesh* ai_mesh = scene->mMeshes[node->mMeshes[i]];

            std::cout << "  --- SubMesh [" << i << "] (Name: " << ai_mesh->mName.C_Str() << ") ---" << std::endl;

            std::vector<Vertex> vertices;
            std::vector<uint32_t> indices;

            vertices.reserve(ai_mesh->mNumVertices);

            for (unsigned int j = 0; j < ai_mesh->mNumVertices; j++)
            {
                Vertex vertex{};

                glm::vec4 localPos(ai_mesh->mVertices[j].x, ai_mesh->mVertices[j].y, ai_mesh->mVertices[j].z, 1.0f);
                vertex.pos = glm::vec3(nodeTransform * localPos);

                if (ai_mesh->HasNormals()) {
                    glm::vec3 localNorm(ai_mesh->mNormals[j].x, ai_mesh->mNormals[j].y, ai_mesh->mNormals[j].z);
                    vertex.normal = glm::normalize(normalMatrix * localNorm);
                } else {
                    vertex.normal = glm::vec3(0.0f, 1.0f, 0.0f);
                }

                if (ai_mesh->HasTextureCoords(0)) {
                    vertex.texCoord = { ai_mesh->mTextureCoords[0][j].x, ai_mesh->mTextureCoords[0][j].y };
                } else {
                    vertex.texCoord = glm::vec2(0.0f, 0.0f);
                }

                // --- Tangents & Bitangents (NEW) ---
                if (ai_mesh->HasTangentsAndBitangents()) {
                    glm::vec3 localTangent(ai_mesh->mTangents[j].x, ai_mesh->mTangents[j].y, ai_mesh->mTangents[j].z);
                    glm::vec3 localBitangent(ai_mesh->mBitangents[j].x, ai_mesh->mBitangents[j].y, ai_mesh->mBitangents[j].z);

                    // Transform to world space using the normalMatrix
                    glm::vec3 t = glm::normalize(normalMatrix * localTangent);
                    glm::vec3 b = glm::normalize(normalMatrix * localBitangent);
                    glm::vec3 n = vertex.normal;

                    // Gram-Schmidt orthogonalize (Ensures T is perfectly perpendicular to N)
                    t = glm::normalize(t - n * glm::dot(n, t));

                    // Calculate Handedness / Bitangent sign (W component)
                    // If the cross product of N and T points away from B, we need to flip the bitangent in the shader
                    float w = (glm::dot(glm::cross(n, t), b) < 0.0f) ? -1.0f : 1.0f;

                    vertex.tangent = glm::vec4(localTangent, w);
                } else {
                    // Fallback if mesh has no UVs to generate tangents from
                    vertex.tangent = glm::vec4(1.0f, 0.0f, 0.0f, 1.0f);
                }

                vertices.push_back(vertex);
            }

            for (unsigned int j = 0; j < ai_mesh->mNumFaces; j++) {
                aiFace face = ai_mesh->mFaces[j];
                for (unsigned int k = 0; k < face.mNumIndices; k++) {
                    indices.push_back(face.mIndices[k]);
                }
            }

            auto &rm = MvelEngine::get().vctx.resourceManager;
            const uint32_t matID = loadMeshMaterial(ai_mesh->mMaterialIndex, scene, modelPath, base_dir, materialIDs);
            std::cout << "  [Mesh Material] " << ai_mesh->mName.C_Str() << ": Assimp index "
                      << ai_mesh->mMaterialIndex << " -> matID " << matID << '\n';

            // Upload Mesh
            uint32_t mesh = MvelEngine::get().vctx.resourceManager.createMesh(vertices, indices);
            outMeshes.push_back({mesh, matID});
        }

        for (unsigned int i = 0; i < node->mNumChildren; i++) {
            processNode(node->mChildren[i], scene, nodeTransform, modelPath, base_dir, outMeshes, materialIDs);
        }
    }

    uint32_t loadAssimpModel(const std::string& path)
    {
        auto &rm = MvelEngine::get().vctx.resourceManager;
        const std::filesystem::path inputPath{std::u8string(path.begin(), path.end())};
        const auto normalizedPath = std::filesystem::absolute(inputPath).lexically_normal().generic_u8string();
        const std::string modelPath(normalizedPath.begin(), normalizedPath.end());

        auto it = rm.modelPathIndex.find(modelPath);
        if (it != rm.modelPathIndex.end())
        {
            status("RESOURCE MANAGER", "Model found in cache [" + modelPath + "]");
            return it->second;
        }

        Assimp::Importer importer;

        std::cout << "\n==========================================" << std::endl;
        status("ASSIMP", "Loading model: " + modelPath);

        const aiScene* scene = importer.ReadFile(modelPath,
            aiProcess_Triangulate |
            aiProcess_GenNormals |
            aiProcess_CalcTangentSpace |
            aiProcess_FlipUVs |
            aiProcess_JoinIdenticalVertices);

        if (!scene || scene->mFlags & AI_SCENE_FLAGS_INCOMPLETE || !scene->mRootNode) {
            throw std::runtime_error("Erreur Assimp : " + std::string(importer.GetErrorString()));
        }

        std::string base_dir = getBaseDir(modelPath);

        std::cout << "[ASSIMP] Total Meshes: " << scene->mNumMeshes
                  << " | Materials: " << scene->mNumMaterials
                  << " | Embedded Textures: " << scene->mNumTextures << std::endl;
        std::cout << "==========================================\n" << std::endl;

        std::vector<MeshItem> meshes;

        std::vector<std::optional<uint32_t>> materialIDs(static_cast<std::size_t>(scene->mNumMaterials) + 1);
        processNode(scene->mRootNode, scene, glm::mat4(1.0f), modelPath, base_dir, meshes, materialIDs);

        uint32_t id = static_cast<uint32_t>(rm.models.size());
        rm.models[id] = std::move(meshes);
        rm.modelPathIndex[modelPath] = id;
        return id;
    }
}
