#include "Sky.h"
#include "../Renderer/Renderer.h"

namespace scene
{
    Sky::Sky(HashID id)
        :ObjectBase(eObjectType::Sky, id)
    {
    }

    void Sky::SubmitCommands(renderer::Renderer& renderer, bool bShadowPass)
    {
        if(bShadowPass == false)
        {
            const auto& descriptorSetIt = mDescriptorSets.find(renderer::eShader::Skybox);
            auto descriptorSet = descriptorSetIt->second.begin();
            for (const auto& subMesh : mMesh.SubMeshes)
            {
                renderer::PushConstantBlock pushConstantBlock{ XMMatrixTranspose(mWorldMatrix), subMesh.Material.PhongFactors };
                renderer.UploadPushConstant(pushConstantBlock, renderer::eShader::Skybox);
                const auto& pipelineIt = subMesh.Pipelines.find(renderer::eRenderPass::Main);
                renderer.BindPipeline(pipelineIt->second);
                renderer.BindDescriptorSet(*descriptorSet);
                renderer.DrawIndexed(subMesh.IndexRange.Count, subMesh.VertexRange.StartIndex, subMesh.IndexRange.StartIndex);
                ++descriptorSet;
            }
        }
    }

    void Sky::SubmitCommands(std::vector<renderer::RenderPacket>& outRenderPackets)
    {
        for (const auto& subMesh : mMesh.SubMeshes)
        {
            const renderer::PushConstantBlock pushConstantBlock{ mWorldMatrix, subMesh.Material.PhongFactors };
            renderer::RenderPacket packet(mID, subMesh.SubMeshHash, pushConstantBlock, 0.0f, subMesh.VertexRange, subMesh.IndexRange, renderer::eShader::Skybox, renderer::eRenderPass::Main, subMesh.bTransparency);
            outRenderPackets.push_back(packet);
        }
    }

    void Sky::Update(const UpdateParam& updateInfo)
    {
        // update
        constexpr float SKY_SCALE_SIZE = 100.0f;
        const XMMATRIX matScale = XMMatrixScaling(SKY_SCALE_SIZE, SKY_SCALE_SIZE, SKY_SCALE_SIZE);
        const XMMATRIX matTranslate = XMMatrixTranslation(updateInfo.CameraPosition->x, updateInfo.CameraPosition->y, updateInfo.CameraPosition->z);

        mWorldMatrix = matScale * matTranslate;
    }
}
