#pragma once
#include "ObjectManager.h"
#include "../Renderer/Resources/Mesh.h"

namespace renderer
{
    class Renderer;
    class DescriptorSet;
}

namespace scene
{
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

    class ObjectBase
    {
    public:
        ObjectBase();
        virtual ~ObjectBase();

        virtual void Update(const UpdateParam& updateInfo) = 0;
        // TODO: RenderPacket 생성 후 연결
        virtual void SubmitCommands(renderer::Renderer& renderer, bool bShadowPass);

        void SetMesh(renderer::Mesh& mesh);
        void SetDescriptorSets(renderer::eShader shaderType, std::vector<renderer::DescriptorSet*>& descriptorSets);
        void SetPosition(const XMFLOAT3& position);

        const renderer::Mesh& GetMesh() const;
        int32_t  GetSubMeshCount() const;
        XMFLOAT3 GetCenterPoint(int32_t subMeshIndex) const;
        void GetBoundingBox(uint32_t subMeshIndex, XMFLOAT3& outMin, XMFLOAT3& outMax) const;
        uint32_t GetID() const;
        const XMMATRIX& GetWorldMatrix() const;
        eObjectType GetObjectType() const;
        const std::unordered_map<renderer::eShader, std::vector<renderer::DescriptorSet*>>& GetDescriptorSets() const;
    protected:
        ObjectBase(eObjectType type, HashID id);
    private:
        friend void ObjectManager::CreateObject(ObjectBase** const outObject, eObjectType type);
    protected:
        eObjectType mType;
        uint32_t mID;
        renderer::Mesh mMesh;
        // TODO: 정비 후 SubMesh로 이동
        std::unordered_map<renderer::eShader, std::vector<renderer::DescriptorSet*>> mDescriptorSets;
        XMMATRIX mWorldMatrix;
        XMFLOAT3 mPosition;
    };
}
