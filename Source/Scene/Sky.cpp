#include "Sky.h"

namespace scene
{
    Sky::Sky(HashID id)
        :ObjectBase(eObjectType::Sky, id)
    {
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
