#include "EntityManager.hpp"

#include <cassert>

namespace mvel
{
    EntityManager::EntityManager()
    {
        for (Entity entity = 0; entity < MAX_ENTITIES; ++entity)
        {
            mAvailableEntities.push(entity);
        }
    }

    Entity EntityManager::createEntity()
    {
        assert(mLivingEntityCount < MAX_ENTITIES && "Too many entities in existence.");
        Entity id = mAvailableEntities.front();
        mAvailableEntities.pop();
        ++mLivingEntityCount;

        return id;
    }

    const uint32_t EntityManager::availableCount()
    {
        return MAX_ENTITIES - mLivingEntityCount;
    }

    void EntityManager::DestroyEntity(Entity entity)
    {
        assert(entity < MAX_ENTITIES && "Entity out of range.");

        // Invalidate the destroyed entity's signature
        mSignatures[entity].reset();

        // Put the destroyed ID at the back of the queue
        mAvailableEntities.push(entity);
        --mLivingEntityCount;
    }

    void EntityManager::SetSignature(Entity entity, Signature signature)
    {
        assert(entity < MAX_ENTITIES && "Entity out of range.");

        // Put this entity's signature into the array
        mSignatures[entity] = signature;
    }

    Signature EntityManager::GetSignature(Entity entity)
    {
        assert(entity < MAX_ENTITIES && "Entity out of range.");
        return mSignatures[entity];
    }
}
