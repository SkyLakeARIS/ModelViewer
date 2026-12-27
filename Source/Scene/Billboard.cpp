#include "Billboard.h"
#include "../Renderer/Renderer.h"


namespace scene
{
    Billboard::Billboard(HashID id)
        : ObjectBase(eObjectType::Billboard, id)
    {
    }

    Billboard::~Billboard()
    {
    }

    void Billboard::SubmitCommands(renderer::Renderer& renderer, bool bShadowPass)
    {
        if(bShadowPass == false)
        {

            const auto& descriptorSetIt = mDescriptorSets.find(renderer::eShader::Texture);
            auto descriptorSet = descriptorSetIt->second.begin();
            for (const auto& subMesh : mMesh.SubMeshes)
            {
                renderer::PushConstantBlock pushConstantBlock{ XMMatrixTranspose(mWorldMatrix), subMesh.Material.PhongFactors };
                renderer.UploadPushConstant(pushConstantBlock, renderer::eShader::Texture);
                const auto& pipelineIt = subMesh.Pipelines.find(renderer::eRenderPass::Main);
                renderer.BindPipeline(pipelineIt->second);
                renderer.BindDescriptorSet(*descriptorSet);
                renderer.DrawIndexed(subMesh.IndexRange.Count, subMesh.VertexRange.StartIndex, subMesh.IndexRange.StartIndex);
                ++descriptorSet;
            }
        }
    }

    void Billboard::SubmitCommands(std::vector<renderer::RenderPacket>& outRenderPackets)
    {
        for (const auto& subMesh : mMesh.SubMeshes)
        {
            const renderer::PushConstantBlock pushConstantBlock{ mWorldMatrix, subMesh.Material.PhongFactors };
            renderer::RenderPacket packet(mID, subMesh.SubMeshHash, pushConstantBlock, 0.0f, subMesh.VertexRange, subMesh.IndexRange, renderer::eShader::Texture, renderer::eRenderPass::Main, subMesh.bTransparency);
            outRenderPackets.push_back(packet);
        }
    }

    void Billboard::Update(const UpdateParam& updateInfo)
    {
        mPosition = *updateInfo.LightPosition;
        // row major
        XMMATRIX matWorld = XMMatrixIdentity();
        (void)memcpy(&matWorld.r[0].m128_f32, &updateInfo.CameraViewMatrix->r[0].m128_f32, sizeof(XMFLOAT3));
        (void)memcpy(&matWorld.r[1].m128_f32, &updateInfo.CameraViewMatrix->r[1].m128_f32, sizeof(XMFLOAT3));
        (void)memcpy(&matWorld.r[2].m128_f32, &updateInfo.CameraViewMatrix->r[2].m128_f32, sizeof(XMFLOAT3));

        XMVECTOR determinant;
        matWorld = XMMatrixInverse(&determinant, matWorld);

        mWorldMatrix = matWorld * XMMatrixTranslation(mPosition.x, mPosition.y, mPosition.z);
    }
}
