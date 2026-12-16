#include <mvel/loaders/ShapeLoader.hpp>
#include <mvel/Material.hpp>
#include <mvel/MeshItem.hpp>
#include <mvel/MvelEngine.hpp>
#include <mvel/tools/Utils.hpp>
#include <mvel/vkapi/ResourceManager.hpp>
#include <mvel/vkapi/Pipeline.hpp>

#include <string>
#include <utility>
#include <vector>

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

        Material material{};
        material.pipelineID = PipelineManager::get().getPipelineID("default");
        material.name = shape.name + "_material";
        material.setTexture("diffuseMap", 0);
        material.setTexture("metallic", 0);
        material.setTexture("roughnessMap", 0);
        material.setTexture("normalMap", 0);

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
