#include "Floor.h"

namespace scene
{
    Floor::Floor(HashID id)
        :ObjectBase(eObjectType::Floor, id)
    {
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
