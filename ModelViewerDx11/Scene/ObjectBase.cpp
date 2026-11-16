#include "ObjectBase.h"
#include "../Util/Macro.h"

namespace scene
{
    ObjectBase::ObjectBase()
        : mMesh()
        , mWorldMatrix(XMMatrixIdentity())
        , mPosition()
    {
    }

    ObjectBase::~ObjectBase()
    {
        for(auto& descriptorIt : mDescriptorSets)
        {
            descriptorIt.second.clear();
            std::vector<renderer::DescriptorSet*>().swap(descriptorIt.second);
        }
        mDescriptorSets.clear();
    }

    void ObjectBase::SubmitCommands(renderer::Renderer& renderer, bool bShadowPass)
    {
    }

    void ObjectBase::SetMesh(renderer::Mesh& mesh)
    {
        mMesh = std::move(mesh);
    }

    void ObjectBase::SetDescriptorSets(renderer::eShader shaderType, std::vector<renderer::DescriptorSet*>& descriptorSets)
    {
        auto descriptorSetIt = mDescriptorSets.find(shaderType);
        if (descriptorSetIt == mDescriptorSets.end())
        {
            mDescriptorSets.insert({ shaderType, std::move(descriptorSets) });
        }
        else
        {
            descriptorSetIt->second.insert(descriptorSetIt->second.end(), descriptorSets.begin(), descriptorSets.end());
        }
    }

    void ObjectBase::SetPosition(const XMFLOAT3& position)
    {
        mPosition = position;
    }

    const renderer::Mesh& ObjectBase::GetMesh() const
    {
        return mMesh;
    }

    int32_t ObjectBase::GetSubMeshCount() const
    {
        return mMesh.SubMeshes.size();
    }

    XMFLOAT3 ObjectBase::GetCenterPoint(int32_t subMeshIndex) const
    {
        ASSERT((subMeshIndex >= 0 && subMeshIndex < mMesh.SubMeshes.size()), "유효하지 않은 SubMeshIndex. pass(%d), validSubMeshCount(%d)", subMeshIndex, mMesh.SubMeshes.size());

        const XMVECTOR minBound = XMLoadFloat3(&mMesh.SubMeshes[subMeshIndex].MinBound);
        const XMVECTOR maxBound = XMLoadFloat3(&mMesh.SubMeshes[subMeshIndex].MaxBound);
        const XMVECTOR mid = (minBound + maxBound) * 0.5f;
        XMFLOAT3 centerPosition;
        XMStoreFloat3(&centerPosition, mid);
        return centerPosition;
    }

    const std::unordered_map<renderer::eShader, std::vector<renderer::DescriptorSet*>>& ObjectBase::GetDescriptorSets() const
    {
        return mDescriptorSets;
    }
}
