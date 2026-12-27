#include "Model.h"

namespace scene
{
    Model::Model(HashID id)
        : ObjectBase(eObjectType::Model, id)
    {
    }

    void Model::SubmitCommands(std::vector<renderer::RenderPacket>& outRenderPackets)
    {
        for (const auto& subMesh : mMesh.SubMeshes)
        {
            const renderer::PushConstantBlock pushConstantBlock{ mWorldMatrix, subMesh.Material.PhongFactors };
            renderer::RenderPacket packet(mID, subMesh.SubMeshHash, pushConstantBlock, 0.0f, subMesh.VertexRange, subMesh.IndexRange, renderer::eShader::BasicWithShadow, renderer::eRenderPass::Main, subMesh.bTransparency);
            outRenderPackets.push_back(packet);
        }

        for (const auto& subMesh : mMesh.SubMeshes)
        {
            const renderer::PushConstantBlock pushConstantBlock{mWorldMatrix, subMesh.Material.PhongFactors };
            renderer::RenderPacket packet(mID, subMesh.SubMeshHash, pushConstantBlock, 0.0f, subMesh.VertexRange, subMesh.IndexRange, renderer::eShader::Shadow, renderer::eRenderPass::Shadow, subMesh.bTransparency);
            outRenderPackets.push_back(packet);
        }
    }

    void Model::Update(const UpdateParam& updateInfo)
    {
        mWorldMatrix = XMMatrixIdentity();
    }

}
