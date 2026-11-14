#include "Model.h"
#include "../Renderer/Renderer.h"
#include "../Util/Macro.h"

namespace scene
{
    Model::Model()
        : mMesh()
        , mMatRotation(XMMatrixIdentity())
        , mMatScale(XMMatrixIdentity())
        , mbHighlight(false)
        , mbActiveEmissive(false)
    {

        mMatWorld  = XMMatrixIdentity();
    }

    Model::~Model()
    {
    }

    void Model::SubmitCommand()
    {
    }

    void Model::Draw(renderer::Renderer& renderer)
    {
        const auto& descriptorSetIt = mDescriptorSets.find(renderer::eShader::BasicWithShadow);
        auto descriptorSet = descriptorSetIt->second.begin();
        for (const auto& subMesh : mMesh.SubMeshes)
        {
            renderer::PushConstantBlock pushConstantBlock{ mMatWorld, subMesh.Material.PhongFactors };
            renderer.UploadPushConstant(pushConstantBlock, renderer::eShader::BasicWithShadow);
            const auto& pipelineIt = subMesh.Pipelines.find(renderer::eRenderPass::Main);
            renderer.BindPipeline(pipelineIt->second);
            renderer.BindDescriptorSet(*descriptorSet);
            renderer.DrawIndexed(subMesh.IndexRange.Count, subMesh.VertexRange.StartIndex, subMesh.IndexRange.StartIndex);
            ++descriptorSet;
        }
    }

    void Model::DrawShadow(renderer::Renderer& renderer)
    {
        const auto& descriptorSetIt = mDescriptorSets.find(renderer::eShader::Shadow);
        auto descriptorSet = descriptorSetIt->second.begin();
        for (const auto& subMesh : mMesh.SubMeshes)
        {
            renderer::PushConstantBlock pushConstantBlock{ mMatWorld, subMesh.Material.PhongFactors };
            renderer.UploadPushConstant(pushConstantBlock, renderer::eShader::Shadow);
            const auto& pipelineIt = subMesh.Pipelines.find(renderer::eRenderPass::Shadow);
            renderer.BindPipeline(pipelineIt->second);
            renderer.DrawIndexed(subMesh.IndexRange.Count, subMesh.VertexRange.StartIndex, subMesh.IndexRange.StartIndex);
            ++descriptorSet;
        }
    }

    void Model::Update()
    {
        // MEMO: 전치 안 해도 되지만, 나중에 필요해질 테니 까먹지 않도록 미리 구성해둠.
        mMatWorld = XMMatrixTranspose(XMMatrixIdentity());
    }

    void Model::SetMesh(const renderer::Mesh& mesh)
    {
        mMesh = std::move(mesh);
    }

    void Model::SetDescriptorSets(renderer::eShader shaderType, std::vector<renderer::DescriptorSet*>& descriptorSets)
    {
        auto descriptorSetIt = mDescriptorSets.find(shaderType);
        if (descriptorSetIt == mDescriptorSets.end())
        {
            mDescriptorSets.insert({ shaderType, std::move(descriptorSets) });
        }
        else
        {
            descriptorSetIt->second.insert(descriptorSetIt->second.end(), descriptorSets.begin(), descriptorSets.end());
        }
    }

    int32_t Model::GetSubMeshCount() const
    {
        return mMesh.SubMeshes.size();
    }

    XMFLOAT3 Model::GetCenterPoint(int32_t subMeshIndex) const
    {
        ASSERT((subMeshIndex >= 0 && subMeshIndex < mMesh.SubMeshes.size()), "유효하지 않은 SubMeshIndex. pass(%d), validSubMeshCount(%d)", subMeshIndex, mMesh.SubMeshes.size());

        const XMVECTOR minBound = XMLoadFloat3(&mMesh.SubMeshes[subMeshIndex].MinBound);
        const XMVECTOR maxBound = XMLoadFloat3(&mMesh.SubMeshes[subMeshIndex].MaxBound);
        const XMVECTOR mid = (minBound + maxBound) * 0.5f;
        XMFLOAT3 centerPosition;
        XMStoreFloat3(&centerPosition, mid);
        return centerPosition;
    }
}
