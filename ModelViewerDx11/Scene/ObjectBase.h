#pragma once
#include "../Renderer/Resources/Mesh.h"

namespace renderer
{
    class Renderer;
    class DescriptorSet;
}

namespace scene
{
    struct UpdateParam
    {
        const XMFLOAT3* CameraPosition;
        const XMMATRIX* CameraViewMatrix;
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
        const std::unordered_map<renderer::eShader, std::vector<renderer::DescriptorSet*>>& GetDescriptorSets() const;
    protected:
        renderer::Mesh mMesh;
        // TODO: 정비 후 SubMesh로 이동
        std::unordered_map<renderer::eShader, std::vector<renderer::DescriptorSet*>> mDescriptorSets;
        XMMATRIX mWorldMatrix;
        XMFLOAT3 mPosition;
    };
}
