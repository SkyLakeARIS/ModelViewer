#include "ObjectBase.h"
#include "../Util/Macro.h"

namespace scene
{

    void ObjectBase::SubmitCommands(std::vector<renderer::RenderPacket>& outRenderPackets)
    {
    }

    void ObjectBase::SetMesh(renderer::Mesh& mesh)
    {
        mMesh = std::move(mesh);
    }

    void ObjectBase::ResetObject(ObjectIdKey, ObjectID objectID)
    {
        mMesh.SubMeshes.clear();
        mMesh = {};
        mID = objectID;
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

    void ObjectBase::GetBoundingBox(uint32_t subMeshIndex, XMFLOAT3& outMin, XMFLOAT3& outMax) const
    {
        ASSERT(subMeshIndex < mMesh.SubMeshes.size(), "올바르지 않은 SubMesh 접근 입니다. tried(%u), SubMeshCount(%u)", subMeshIndex, mMesh.SubMeshes.size());
        outMin = mMesh.SubMeshes[subMeshIndex].MinBound;
        outMax = mMesh.SubMeshes[subMeshIndex].MaxBound;
    }

    ObjectID ObjectBase::GetID() const
    {
        return mID;
    }

    const XMMATRIX& ObjectBase::GetWorldMatrix() const
    {
        return mWorldMatrix;
    }

    eObjectType ObjectBase::GetObjectType() const
    {
        return mType;
    }

    ObjectBase::ObjectBase(eObjectType type, ObjectID id)
        : mType(type)
        , mID(id)
        , mMesh()
        , mWorldMatrix(XMMatrixIdentity())
        , mPosition()
    {
    }
}
