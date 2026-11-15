#include "ObjectBase.h"
#include "ObjectManager.h"
#include "../Renderer/Renderer.h"
#include "../Renderer/Shader/DescriptorAllocator.h"

namespace scene
{
    ObjectManager::ObjectManager(renderer::Renderer* const renderer)
        : mResourceManager(renderer->GetResourceManager())
        , mDescriptorAllocator(renderer->GetDescriptorAllocator())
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
        for(const auto& object : mObjects)
        {
            const auto& descriptorSets = object->GetDescriptorSets();
            for(const auto& descriptorSetIt : descriptorSets)
            {
                for(const auto& descriptorSet : descriptorSetIt.second)
                {
                    mDescriptorAllocator->ReleaseSet(descriptorSet);
                }
            }
        }
        mRecyclePool.insert(mRecyclePool.end(), mObjects.begin(), mObjects.end());
        mObjects.clear();
    }
}
