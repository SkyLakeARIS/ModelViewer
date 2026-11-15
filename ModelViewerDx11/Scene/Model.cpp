#include "Model.h"
#include "../Renderer/Renderer.h"

namespace scene
{

    void Model::SubmitCommands(renderer::Renderer& renderer, bool bShadowPass)
    {
        const renderer::eShader shaderType = bShadowPass ? renderer::eShader::Shadow : renderer::eShader::BasicWithShadow;
        const renderer::eRenderPass renderPass = bShadowPass ? renderer::eRenderPass::Shadow : renderer::eRenderPass::Main;
 
        const auto& descriptorSetIt = mDescriptorSets.find(shaderType);
        auto descriptorSet = descriptorSetIt->second.begin();
        for (const auto& subMesh : mMesh.SubMeshes)
        {
            renderer::PushConstantBlock pushConstantBlock{ mWorldMatrix, subMesh.Material.PhongFactors };
            renderer.UploadPushConstant(pushConstantBlock, shaderType);
            const auto& pipelineIt = subMesh.Pipelines.find(renderPass);
            renderer.BindPipeline(pipelineIt->second);
            if(bShadowPass == false)
            {
                renderer.BindDescriptorSet(*descriptorSet);
                ++descriptorSet;
            }
            renderer.DrawIndexed(subMesh.IndexRange.Count, subMesh.VertexRange.StartIndex, subMesh.IndexRange.StartIndex);
        }
    }

    void Model::Update(const UpdateParam& updateInfo)
    {
        // MEMO: 전치 안 해도 되지만, 나중에 필요해질 테니 까먹지 않도록 미리 구성해둠.
        mWorldMatrix = XMMatrixTranspose(XMMatrixIdentity());
    }

}
