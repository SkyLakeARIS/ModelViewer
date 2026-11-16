#include "ObjectBase.h"
#include "ObjectManager.h"
#include "../Renderer/Renderer.h"
#include "../Renderer/Resources/ResourceManager.h"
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

        for (auto& object : mFreeObjects)
        {
            delete object;
            object = nullptr;
        }
        mFreeObjects.clear();
        std::vector<ObjectBase*>().swap(mFreeObjects);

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

            const renderer::Mesh& mesh = object->GetMesh();
            for(const auto& subMesh : mesh.SubMeshes)
            {
                for(const auto& pipelineIt : subMesh.Pipelines)
                {
                    // FIXME: 캐릭터는 모든 subMesh가 같은 pipeline을 사용하고 있으므로 중복 제거 - RefCount 반영하면 해결되므로 작업 메모
                    mResourceManager->RemovePipeline(pipelineIt.second);
                }
                for(uint32_t tex = 0; tex < static_cast<EnumInt>(renderer::eTextureType::TextureTypeCount); ++tex)
                {
                    if(subMesh.Material.TextureHashes[tex] > 0)
                    {
                        mResourceManager->RemoveTexture(subMesh.Material.TextureHashes[tex]);
                    }
                }
                if (subMesh.VertexRange.Count)
                {
                    mResourceManager->RemoveBufferData(subMesh.SubMeshHash, true);
                }
                if (subMesh.IndexRange.Count)
                {
                    mResourceManager->RemoveBufferData(subMesh.SubMeshHash, false);
                }
            }
        }
        mFreeObjects.insert(mFreeObjects.end(), mObjects.begin(), mObjects.end());
        mObjects.clear();
    }
}
