#include "BoxColliderSystem.hpp"
#include "RenderSystem.hpp"


#include <mvel/MvelEngine.hpp>
#include <mvel/ecs/Entity.hpp>
#include <mvel/ecs/SystemManager.hpp>
#include <mvel/ecs/Coordinator.hpp>

#include <mvel/shapes/box.hpp>
#include <mvel/ecs/components/Transform.hpp>
#include <mvel/ecs/components/BoxCollider.hpp>
#include <glm/gtc/matrix_transform.hpp>


namespace mvel
{
    void BoxColliderSystem::AppendDebugItems(Coordinator& coordinator, std::vector<RenderItem>& items, uint32_t boxModelID) const
    {
        const glm::mat4 identity{1.0f};

        for (Entity entity : mEntities)
        {
            const auto& transform = coordinator.GetComponent<Transform>(entity);
            const auto& box = coordinator.GetComponent<BoxCollider>(entity);

            items.push_back({
                .entity = entity,
                .modelMatrix = transform.getModelMatrix()
                * glm::translate(identity, box.center)
                * glm::scale(identity, box.halfExtents()),
                .pipelineID = std::nullopt,
                .modelID = boxModelID,
                .materialOverrides = {},
            });
        }
    }
}
