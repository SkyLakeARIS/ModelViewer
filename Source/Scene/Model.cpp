#include "Model.h"
#include "../Renderer/Renderer.h"

namespace scene
{
    Model::Model(HashID id)
        : ObjectBase(eObjectType::Model, id)
    {
    }

    void Model::SubmitCommands(renderer::Renderer& renderer, bool bShadowPass)
    {
        const renderer::eShader shaderType = bShadowPass ? renderer::eShader::Shadow : renderer::eShader::BasicWithShadow;
        const renderer::eRenderPass renderPass = bShadowPass ? renderer::eRenderPass::Shadow : renderer::eRenderPass::Main;
 
        const auto& descriptorSetIt = mDescriptorSets.find(shaderType);
        std::vector<renderer::DescriptorSet*>::iterator descriptorSet;
        if(descriptorSetIt != mDescriptorSets.end())
        {
            descriptorSet = descriptorSetIt->second.begin();
        }

        for (const auto& subMesh : mMesh.SubMeshes)
        {
            renderer::PushConstantBlock pushConstantBlock{ XMMatrixTranspose(mWorldMatrix), subMesh.Material.PhongFactors };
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
        mWorldMatrix = XMMatrixIdentity();
    }

}
