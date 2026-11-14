#include "Billboard.h"
#include "../Renderer/Renderer.h"


namespace scene
{
    Billboard::Billboard()
        : mBlendHash(0)
    {}

    Billboard::~Billboard()
    {
    }

    void Billboard::SubmitCommands(renderer::Renderer& renderer, bool bShadowPass)
    {
        if(bShadowPass == false)
        {
            const XMMATRIX matTranslate = XMMatrixTranslation(mPosition.x, mPosition.y, mPosition.z);
            const XMMATRIX matWorld = XMMatrixTranspose(mWorldMatrix * matTranslate);

            const auto& descriptorSetIt = mDescriptorSets.find(renderer::eShader::Texture);
            auto descriptorSet = descriptorSetIt->second.begin();
            for (const auto& subMesh : mMesh.SubMeshes)
            {
                renderer::PushConstantBlock pushConstantBlock{ matWorld, subMesh.Material.PhongFactors };
                renderer.UploadPushConstant(pushConstantBlock, renderer::eShader::Texture);
                const auto& pipelineIt = subMesh.Pipelines.find(renderer::eRenderPass::Main);
                renderer.BindPipeline(pipelineIt->second);
                renderer.BindDescriptorSet(*descriptorSet);
                renderer.DrawIndexed(subMesh.IndexRange.Count, subMesh.VertexRange.StartIndex, subMesh.IndexRange.StartIndex);
                ++descriptorSet;
            }
        }
    }

    void Billboard::Update(const UpdateParam& updateInfo)
    {
        // row major
        (void)memcpy(&mWorldMatrix.r[0].m128_f32, &updateInfo.CameraViewMatrix->r[0].m128_f32, sizeof(XMFLOAT3));
        (void)memcpy(&mWorldMatrix.r[1].m128_f32, &updateInfo.CameraViewMatrix->r[1].m128_f32, sizeof(XMFLOAT3));
        (void)memcpy(&mWorldMatrix.r[2].m128_f32, &updateInfo.CameraViewMatrix->r[2].m128_f32, sizeof(XMFLOAT3));

        XMVECTOR determinant;
        mWorldMatrix = XMMatrixInverse(&determinant, mWorldMatrix);
    }
}
