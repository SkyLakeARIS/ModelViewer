#pragma once
#include "../Renderer/RenderPacket.h"
#include "../Renderer/Resources/Mesh.h"

namespace renderer
{
    class Renderer;
    class DescriptorSet;
}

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
        virtual ~ObjectBase();

        virtual void Update(const UpdateParam& updateInfo) = 0;
        // TODO: RenderPacket 생성 후 연결
        virtual void SubmitCommands(renderer::Renderer& renderer, bool bShadowPass);
        virtual void SubmitCommands(std::vector<renderer::RenderPacket>& outRenderPackets);

        void SetMesh(renderer::Mesh& mesh);
        void SetDescriptorSets(renderer::eShader shaderType, std::vector<renderer::DescriptorSet*>& descriptorSets);

        void ResetObject(ObjectIdKey, ObjectID objectID);
        const renderer::Mesh& GetMesh() const;
        int32_t  GetSubMeshCount() const;
        XMFLOAT3 GetCenterPoint(int32_t subMeshIndex) const;
        void GetBoundingBox(uint32_t subMeshIndex, XMFLOAT3& outMin, XMFLOAT3& outMax) const;
        ObjectID GetID() const;
        const XMMATRIX& GetWorldMatrix() const;
        eObjectType GetObjectType() const;
        const std::unordered_map<renderer::eShader, std::vector<renderer::DescriptorSet*>>& GetDescriptorSets() const;
    protected:
        ObjectBase(eObjectType type, ObjectID id);
    protected:
        eObjectType mType;
        ObjectID mID;
        renderer::Mesh mMesh;
        // TODO: 정비 후 SubMesh로 이동
        std::unordered_map<renderer::eShader, std::vector<renderer::DescriptorSet*>> mDescriptorSets;
        XMMATRIX mWorldMatrix;
        XMFLOAT3 mPosition;
    };
}
