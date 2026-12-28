#pragma once

#include <array>
#include <cstdint>
#include <queue>

#include "Entity.hpp"

namespace mvel
{
    class EntityManager
    {
        public:
            EntityManager();
            Entity createEntity();
            const uint32_t availableCount();
            void DestroyEntity(Entity entity);
            void SetSignature(Entity entity, Signature signature);
            Signature GetSignature(Entity entity);

        private:
            std::queue<Entity> mAvailableEntities{};
            std::array<Signature, MAX_ENTITIES> mSignatures{};
            uint32_t mLivingEntityCount{};
    };
}
