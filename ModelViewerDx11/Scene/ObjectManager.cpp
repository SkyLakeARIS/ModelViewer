#include "Billboard.h"
#include "Floor.h"
#include "Model.h"
#include "ObjectBase.h"
#include "ObjectManager.h"
#include "Sky.h"
#include "../Renderer/Renderer.h"
#include "../Renderer/VkHelper.h"
#include "../Renderer/Resources/ResourceManager.h"
#include "../Renderer/Shader/DescriptorAllocator.h"
#include "../Util/Macro.h"

#if defined(min) || defined(max)
#undef min
#undef max
#endif

namespace scene
{
    uint32_t ObjectManager::sObjectIdCounter = 1;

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

    void ObjectManager::CreateObject(ObjectBase** const outObject, eObjectType type)
    {
        switch (type)
        {
        case eObjectType::Model:
        {
            (*outObject) = new Model();
            // TODO: 이후 고도화 과정에서 passkey로 전환하기
            break;
        }
        case eObjectType::Sky:
        {
            (*outObject) = new Sky();
            break;
        }
        case eObjectType::Billboard:
        {
            (*outObject) = new Billboard();
            break;
        }
        case eObjectType::Floor:
        {
            (*outObject) = new Floor();
            break;
        }
        default:
        {
            ASSERT(false, "처리되지 않았거나 올바르지 않은 objectType입니다. type(%d)", static_cast<EnumInt>(type));
            return;
        }
        }
        (*outObject)->mType = type;
        (*outObject)->mID = sObjectIdCounter++;
    }

    void ObjectManager::AddObject(ObjectBase* const object)
    {
        mObjects.push_back(object);
    }

    void ObjectManager::RemoveObject(uint32_t id)
    {
        const uint32_t nowInFlightIndex = mRenderer->GetNowInFlightIndex();
        for (auto& object : mObjects)
        {
            if(object->GetID() == id)
            {
                mPendingObjects[nowInFlightIndex].push_back(object);
                object = mObjects.back();
                mObjects.pop_back();
                break;
            }
        }
    }

    void ObjectManager::RemovePendingObjects()
    {
        renderer::ResourceManager* const resourceManager = mRenderer->GetResourceManager();
        renderer::DescriptorAllocator* const descriptorAllocator = mRenderer->GetDescriptorAllocator();
        const uint32_t nowInFlightIndex = mRenderer->GetNowInFlightIndex();
        for (auto& object : mPendingObjects[nowInFlightIndex])
        {
            const auto& descriptorSets = object->GetDescriptorSets();
            for (const auto& descriptorSetIt : descriptorSets)
            {
                for (const auto& descriptorSet : descriptorSetIt.second)
                {
                    descriptorAllocator->ReleaseSet(descriptorSet);
                }
            }

            const renderer::Mesh& mesh = object->GetMesh();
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

    void ObjectManager::PickObject(const XMINT2& pickPoint, const XMINT2& resolution, const XMFLOAT3& cameraPosition, const XMMATRIX& viewProjMatrixInv, uint32_t& outObjectId)
    {
        // MEMO: D3D 기준 -fvk-invert-y와 관련됨.
        XMFLOAT2 pickPointNdc(-1.0f + (static_cast<float>(pickPoint.x) * (2.0f / static_cast<float>(resolution.x))), 1.0f -(static_cast<float>(pickPoint.y) * (2.0f / static_cast<float>(resolution.y))));

        XMVECTOR lineEndPointWorld = XMVectorSet(pickPointNdc.x, pickPointNdc.y, 1.0, 1.0f);
        lineEndPointWorld = XMVector4Transform(lineEndPointWorld, viewProjMatrixInv);
        lineEndPointWorld = XMVectorDivide(lineEndPointWorld, XMVectorSplatW(lineEndPointWorld));
        float minDistance = FLT_MAX;
        for (auto& object : mObjects)
        {
            // TODO: 빌보드는 로컬 공간 특성상 피킹 계산에 노이즈가 되므로 이미지 기반(MRT 기반) 완성되면 교체
            if (object->GetObjectType() == eObjectType::Sky || object->GetObjectType() == eObjectType::Billboard)
            {
                continue;
            }
            const XMMATRIX& worldMatrixInverse = XMMatrixInverse(nullptr, object->GetWorldMatrix());

            XMVECTOR lineEndLocal = XMVector4Transform(lineEndPointWorld, worldMatrixInverse);
            lineEndLocal = XMVectorDivide(lineEndLocal, XMVectorSplatW(lineEndLocal));

            XMVECTOR lineStartLocal = XMVectorSet(cameraPosition.x, cameraPosition.y, cameraPosition.z, 1.0f);
            lineStartLocal = XMVector4Transform(lineStartLocal, worldMatrixInverse);
            lineStartLocal = XMVectorDivide(lineStartLocal, XMVectorSplatW(lineStartLocal));

            // MEMO: directionVector
            lineEndLocal = lineEndLocal - lineStartLocal;
            lineEndLocal = XMVector3Normalize(lineEndLocal);

            const uint32_t subMeshCount = object->GetSubMeshCount();
            for (uint32_t subMeshIndex = 0; subMeshIndex < subMeshCount; ++subMeshIndex)
            {
                XMFLOAT3 minBound{};
                XMFLOAT3 maxBound{};
                object->GetBoundingBox(subMeshIndex, minBound, maxBound);
                const XMVECTOR min = XMLoadFloat3(&minBound);
                const XMVECTOR max = XMLoadFloat3(&maxBound);
                BoundingBox aabb;
                BoundingBox::CreateFromPoints(aabb,min, max);
                float distance = 0.0f;
                if(aabb.Intersects(lineStartLocal, lineEndLocal, distance))
                {
                    XMVECTOR collisionPoint = lineStartLocal + lineEndLocal * distance;
                    collisionPoint = XMVector3Transform(collisionPoint, object->GetWorldMatrix());
                    const XMVECTOR lineStartWorld = XMVectorSet(cameraPosition.x, cameraPosition.y, cameraPosition.z, 1.0f);
                    collisionPoint = XMVector3Length(collisionPoint - lineStartWorld);
                    distance = XMVectorGetX(collisionPoint);
                    if(distance < minDistance)
                    {
                        minDistance = distance;
                        outObjectId = object->GetID();
                    }
                }
            }
        }
    }

    void ObjectManager::removeObjects()
    {
        mPendingObjects[0].insert(mPendingObjects[0].end(), mObjects.begin(), mObjects.end());
        mObjects.clear();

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
