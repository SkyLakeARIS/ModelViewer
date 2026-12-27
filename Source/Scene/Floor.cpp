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

    void Floor::SubmitCommands(std::vector<renderer::RenderPacket>& outRenderPackets)
    {
        for (const auto& subMesh : mMesh.SubMeshes)
        {
            const renderer::PushConstantBlock pushConstantBlock{ XMMatrixIdentity(), subMesh.Material.PhongFactors };
            renderer::RenderPacket packet(mID, subMesh.SubMeshHash, pushConstantBlock, 0.0f, subMesh.VertexRange, subMesh.IndexRange, renderer::eShader::Color, renderer::eRenderPass::Main, subMesh.bTransparency);
            outRenderPackets.push_back(packet);
        }
    }

    void Floor::Update(const UpdateParam& updateInfo)
    {
    }
}
