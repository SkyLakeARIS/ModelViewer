#include "Floor.h"
#include "../Renderer/Renderer.h"

namespace scene
{
    Floor::Floor(HashID id)
        :ObjectBase(eObjectType::Floor, id)
    {
    }

    void Floor::SubmitCommands(renderer::Renderer& renderer, bool bShadowPass)
    {
        if(bShadowPass == false)
        {
            const XMMATRIX matWorld = XMMatrixIdentity();

            const auto& descriptorSetIt = mDescriptorSets.find(renderer::eShader::Color);
            auto descriptorSet = descriptorSetIt->second.begin();
            for (const auto& subMesh : mMesh.SubMeshes)
            {
                renderer::PushConstantBlock pushConstantBlock{ matWorld, subMesh.Material.PhongFactors };
                renderer.UploadPushConstant(pushConstantBlock, renderer::eShader::Color);
                const auto& pipelineIt = subMesh.Pipelines.find(renderer::eRenderPass::Main);
                renderer.BindPipeline(pipelineIt->second);
                renderer.BindDescriptorSet(*descriptorSet);
                renderer.DrawIndexed(subMesh.IndexRange.Count, subMesh.VertexRange.StartIndex, subMesh.IndexRange.StartIndex);
                ++descriptorSet;
            }
        }
    }

    void Floor::Update(const UpdateParam& updateInfo)
    {
    }
}
