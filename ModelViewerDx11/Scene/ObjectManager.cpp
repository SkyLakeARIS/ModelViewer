#include "ObjectBase.h"
#include "ObjectManager.h"

namespace scene
{
    ObjectManager::ObjectManager(renderer::ResourceManager* const resourceManager)
        : mResourceManager(resourceManager)
    {
    }

    ObjectManager::~ObjectManager()
    {
        for (auto& object : mObjects)
        {
            delete object;
            object = nullptr;
        }
        mObjects.clear();
        std::vector<ObjectBase*>().swap(mObjects);

        for (auto& object : mRecyclePool)
        {
            delete object;
            object = nullptr;
        }
        mRecyclePool.clear();
        std::vector<ObjectBase*>().swap(mRecyclePool);

        mResourceManager = nullptr;
    }

    void ObjectManager::UpdateObjects(const UpdateParam& updateInfo) const
    {
        for(const auto& object : mObjects)
        {
            object->Update(updateInfo);
        }
    }

    void ObjectManager::SubmitCommands(renderer::Renderer& renderer, bool bShadowPass) const
    {
        for (const auto& object : mObjects)
        {
            object->SubmitCommands(renderer, bShadowPass);
        }
    }

    void ObjectManager::AddObject(ObjectBase* const object)
    {
        mObjects.push_back(object);
    }

    void ObjectManager::RemoveObjects()
    {
        mRecyclePool.insert(mRecyclePool.end(), mObjects.begin(), mObjects.end());
        mObjects.clear();
    }
}
