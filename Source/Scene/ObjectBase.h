#pragma once
#include "../Renderer/RenderPacket.h"
#include "../Renderer/Resources/Mesh.h"

namespace scene
{
    class ObjectManager;

    enum class eObjectType
    {
        Model,
        Sky,
        Billboard,
        Floor,
        ObjectTypeCount
    };

    struct UpdateParam
    {
        const XMFLOAT3* CameraPosition;
        const XMMATRIX* CameraViewMatrix;
        const XMFLOAT3* LightPosition;
    };

    class ObjectIdKey
    {
    private:
        friend ObjectManager;
        ObjectIdKey() {};
    };

    class ObjectBase
    {
    public:
        virtual ~ObjectBase() = default;

        virtual void Update(const UpdateParam& updateInfo) = 0;
        virtual void SubmitCommands(std::vector<renderer::RenderPacket>& outRenderPackets);

        void SetMesh(renderer::Mesh& mesh);

        void ResetObject(ObjectIdKey, ObjectID objectID);
        const renderer::Mesh& GetMesh() const;
        int32_t  GetSubMeshCount() const;
        XMFLOAT3 GetCenterPoint(int32_t subMeshIndex) const;
        void GetBoundingBox(uint32_t subMeshIndex, XMFLOAT3& outMin, XMFLOAT3& outMax) const;
        ObjectID GetID() const;
        const XMMATRIX& GetWorldMatrix() const;
        eObjectType GetObjectType() const;
    protected:
        ObjectBase(eObjectType type, ObjectID id);
    protected:
        eObjectType mType;
        ObjectID mID;
        renderer::Mesh mMesh;
        XMMATRIX mWorldMatrix;
        XMFLOAT3 mPosition;
    };
}
