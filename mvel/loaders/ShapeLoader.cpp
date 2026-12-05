#include <mvel/loaders/ShapeLoader.hpp>
#include <mvel/MvelEngine.hpp>
#include <mvel/tools/Utils.hpp>

#include <assimp/Importer.hpp>
#include <assimp/scene.h>
#include <assimp/postprocess.h>
#include <glm/glm.hpp>
#include <iostream>
#include <optional>
#include <stdexcept>
#include <string>
#include <algorithm>
#include <vector>
#include <filesystem>

namespace mvel
{
    uint32_t loadShapeModel(const Shape &shape)
    {
        auto &rm = MvelEngine::get().vctx.resourceManager;

        auto it = rm.modelPathIndex.find(shape.name);
        if (it != rm.modelPathIndex.end())
        {
            status("RESOURCE MANAGER", "Model found in cache [" + shape.name + "]");
            return it->second;
        }

        const uint32_t meshID = rm.createMesh(shape.vertices, shape.indices);
        Material material{
            .diffuseID = 0,
            .metallicID = 0,
            .roughnessID = 0,
            .normalID = 0,
            .name = shape.name + "_material",
        };
        const uint32_t matID = static_cast<uint32_t>(rm.materials.size());
        rm.materials.emplace(matID, std::move(material));

        std::vector<MeshItem> meshes;
        meshes.push_back({meshID, matID});
        // The last entry is the fallback for meshes with an invalid material index.

        uint32_t id = static_cast<uint32_t>(rm.models.size());
        rm.models[id] = std::move(meshes);
        rm.modelPathIndex[shape.name] = id;
        return id;
    }
}
