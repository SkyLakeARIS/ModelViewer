#include "ObjectBase.h"
#include "ObjectManager.h"
#include "../Renderer/Renderer.h"
#include "../Renderer/VkHelper.h"
#include "../Renderer/Resources/ResourceManager.h"
#include "../Renderer/Shader/DescriptorAllocator.h"

namespace scene
{
    ObjectManager::ObjectManager(renderer::Renderer* const renderer)
        : mRenderer(renderer)
    {
        mPendingObjects.resize(renderer::VkHelper::GetMaxFrameInFlightCount());
        for (auto& pendingList : mPendingObjects)
        {
            pendingList.reserve(8);
        }
    }

    ObjectManager::~ObjectManager()
    {
        removeObjects();

        for (auto& object : mObjects)
        {
            delete object;
            object = nullptr;
        }
        mObjects.clear();
        std::vector<ObjectBase*>().swap(mObjects);

        for (auto& object : mFreeObjects)
        {
            delete object;
            object = nullptr;
        }
        mFreeObjects.clear();
        std::vector<ObjectBase*>().swap(mFreeObjects);

        for (auto& pendingList : mPendingObjects)
        {
            for (auto& object : pendingList)
            {
                delete object;
                object = nullptr;
            }
            pendingList.clear();
            std::vector<ObjectBase*>().swap(pendingList);
        }
        mPendingObjects.clear();
        std::vector <std::vector<ObjectBase*>>().swap(mPendingObjects);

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

    void ObjectManager::AddPendingObjects()
    {
        const uint32_t nowInFlightIndex = mRenderer->GetNowInFlightIndex();
        for (const auto& object : mObjects)
        {
            mPendingObjects[nowInFlightIndex].push_back(object);
        }
        mObjects.clear();
    }

    void ObjectManager::RemoveObjects()
    {
        renderer::ResourceManager* const resourceManager = mRenderer->GetResourceManager();
        renderer::DescriptorAllocator* const descriptorAllocator = mRenderer->GetDescriptorAllocator();
        const uint32_t nowInFlightIndex = mRenderer->GetNowInFlightIndex();
        for (const auto& pendingObjects : mPendingObjects[nowInFlightIndex])
        {
            const auto& descriptorSets = pendingObjects->GetDescriptorSets();
            for (const auto& descriptorSetIt : descriptorSets)
            {
                for (const auto& descriptorSet : descriptorSetIt.second)
                {
                    descriptorAllocator->ReleaseSet(descriptorSet);
                }
            }

            const renderer::Mesh& mesh = pendingObjects->GetMesh();
            for (const auto& subMesh : mesh.SubMeshes)
            {
                for (const auto& pipelineIt : subMesh.Pipelines)
                {
                    resourceManager->RemovePipeline(pipelineIt.second);
                }
                for (uint32_t tex = 0; tex < static_cast<EnumInt>(renderer::eTextureType::TextureTypeCount); ++tex)
                {
                    if (subMesh.Material.TextureHashes[tex] > 0)
                    {
                        resourceManager->RemoveTexture(subMesh.Material.TextureHashes[tex]);
                    }
                }
                if (subMesh.VertexRange.Count)
                {
                    resourceManager->RemoveBufferData(subMesh.SubMeshHash, true);
                }
                if (subMesh.IndexRange.Count)
                {
                    resourceManager->RemoveBufferData(subMesh.SubMeshHash, false);
                }
            }
        }
        mFreeObjects.insert(mFreeObjects.end(), mPendingObjects[nowInFlightIndex].begin(), mPendingObjects[nowInFlightIndex].end());
        mPendingObjects[nowInFlightIndex].clear();
    }

    void ObjectManager::removeObjects()
    {
        AddPendingObjects();
        renderer::ResourceManager* const resourceManager = mRenderer->GetResourceManager();
        renderer::DescriptorAllocator* const descriptorAllocator = mRenderer->GetDescriptorAllocator();
        for(auto& pendingObjects : mPendingObjects)
        {
            for(const auto& object : pendingObjects)
            {
                const auto& descriptorSets = object->GetDescriptorSets();
                for(const auto& descriptorSetIt : descriptorSets)
                {
                    for(const auto& descriptorSet : descriptorSetIt.second)
                    {
                        descriptorAllocator->ReleaseSet(descriptorSet);
                    }
                }

                const renderer::Mesh& mesh = object->GetMesh();
                for(const auto& subMesh : mesh.SubMeshes)
                {
                    for(const auto& pipelineIt : subMesh.Pipelines)
                    {
                        resourceManager->RemovePipeline(pipelineIt.second);
                    }
                    for(uint32_t tex = 0; tex < static_cast<EnumInt>(renderer::eTextureType::TextureTypeCount); ++tex)
                    {
                        if(subMesh.Material.TextureHashes[tex] > 0)
                        {
                            resourceManager->RemoveTexture(subMesh.Material.TextureHashes[tex]);
                        }
                    }
                    if (subMesh.VertexRange.Count)
                    {
                        resourceManager->RemoveBufferData(subMesh.SubMeshHash, true);
                    }
                    if (subMesh.IndexRange.Count)
                    {
                        resourceManager->RemoveBufferData(subMesh.SubMeshHash, false);
                    }
                }
            }
        }
    }
}
