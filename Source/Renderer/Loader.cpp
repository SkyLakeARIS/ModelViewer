#include "Loader.h"
#include "Renderer.h"
#include "../Util/Macro.h"
#include "../Util/Util.h"
#include "Importer/ImportedModelData.h"
#include "Importer/ModelImporter.h"
#include "Primitive/MeshGenerator.h"
#include "Resources/Mesh.h"
#include "../Scene/Model.h"
#include "Resources/ResourceManager.h"
#include "Resources/Texture.h"
#include "Shader/DescriptorLayout.h"
#include "Shader/DescriptorSet.h"

namespace renderer
{
    Loader::Loader(ModelImporter* const importer, Renderer* const renderer)
        : mImporter(importer)
        , mRenderer(renderer)
    {
        ASSERT(renderer, "renderer가 초기화 되지 않은 것 같습니다.");
    }

    Loader::~Loader()
    {
        mImporter = nullptr;
        mRenderer = nullptr;
    }

    bool Loader::Load(const int8_t* const filePath, ImportedModelContainer& outImportedModelData) const
    {
        HashID modelHash = 0;
        renderer::ImportedModelContainer modelContainer;
        mImporter->LoadFbxModel(filePath, modelHash, modelContainer);

        ASSERT(modelContainer.SubMeshes.size() == modelContainer.SubMeshesUpload.size(), "두 SubMeshData 리스트의 요소 수가 서로 일치해야 합니다. SubMeshHost(%d), SubMeshUpload(%d)", modelContainer.SubMeshes.size(), modelContainer.SubMeshesUpload.size());

        std::vector<HashID> subMeshHashes;
        subMeshHashes.reserve(modelContainer.SubMeshesUpload.size());
        for (auto& subMesh : modelContainer.SubMeshesUpload)
        {
            subMesh.SubModelHash = util::GetDjb2Hash(subMesh.SubMeshName, modelHash);
            subMeshHashes.push_back(subMesh.SubModelHash);

            PipelineStates mainPassStates = {};
            mainPassStates.Shader = eShader::BasicWithShadow;
            mainPassStates.VertexFormat = eVertexFormat::PTN;
            mainPassStates.Topology = ePrimitiveTopology::Triangles;
            mainPassStates.RasterType = eRasterType::Basic;
            mainPassStates.BlendState = eBlendState::Opaque;
            mainPassStates.DepthStencilState = eDepthStencilState::DepthOnMaskAllCompLessEqual;
            mainPassStates.RenderPass = eRenderPass::Main;
            subMesh.States.push_back(mainPassStates);

            PipelineStates shadowPassStates = {};
            shadowPassStates.Shader = eShader::Shadow;
            shadowPassStates.VertexFormat = eVertexFormat::PTN;
            shadowPassStates.Topology = ePrimitiveTopology::Triangles;
            shadowPassStates.RasterType = eRasterType::Basic;
            shadowPassStates.BlendState = eBlendState::Opaque;
            shadowPassStates.DepthStencilState = eDepthStencilState::DepthOnMaskAllCompLessEqual;
            shadowPassStates.RenderPass = eRenderPass::Shadow;
            subMesh.States.push_back(shadowPassStates);

            subMesh.VertexFormatSize = GetVertexStrideSize(mainPassStates.VertexFormat);
            subMesh.IndexFormatSize = sizeof(uint32_t);
        }

        modelContainer.MinBound = { FLT_MAX, FLT_MAX, FLT_MAX };
        modelContainer.MaxBound = { -FLT_MAX, -FLT_MAX, -FLT_MAX };
        auto subMeshHashIt = subMeshHashes.begin();
        for (auto& subMesh : modelContainer.SubMeshes)
        {
            subMesh.SubModelHash = *subMeshHashIt;
            ++subMeshHashIt;
            subMesh.MaterialParam.IsLitOn = static_cast<float>(true);

            modelContainer.MinBound.x = std::min(modelContainer.MinBound.x, subMesh.MinBound.x);
            modelContainer.MinBound.y = std::min(modelContainer.MinBound.y, subMesh.MinBound.y);
            modelContainer.MinBound.z = std::min(modelContainer.MinBound.z, subMesh.MinBound.z);

            modelContainer.MaxBound.x = std::max(modelContainer.MaxBound.x, subMesh.MaxBound.x);
            modelContainer.MaxBound.y = std::max(modelContainer.MaxBound.y, subMesh.MaxBound.y);
            modelContainer.MaxBound.z = std::max(modelContainer.MaxBound.z, subMesh.MaxBound.z);
        }

        subMeshHashes.clear();
        std::vector<HashID>().swap(subMeshHashes);

        outImportedModelData = std::move(modelContainer);
        return true;
    }

    bool Loader::LoadSkybox(ImportedModelContainer& outImportedModelData)
    {
        ImportedModelContainer modelContainer = {};
        MeshGenerator::CreateSphere(10, 10, modelContainer);

        ASSERT(modelContainer.SubMeshes.empty() == false, "skybox의 subMesh가 비어 있습니다. CreateSphere가 실패한 것 같습니다.");

        ImportedMeshDataUpload& subMeshUpload = modelContainer.SubMeshesUpload.front();
        PipelineStates& states = subMeshUpload.States.front();
        states.Shader = eShader::Skybox;
        states.Topology = ePrimitiveTopology::Triangles;
        states.RasterType = eRasterType::Skybox;
        states.BlendState = eBlendState::Opaque;
        states.DepthStencilState = eDepthStencilState::DepthOnMaskAllCompLessEqual;
        states.RenderPass = eRenderPass::Main;

        const int8_t* const filePath = reinterpret_cast<const int8_t*>("Assets/Textures/skybox.dds");
        ImportedTextureData& diffuseTexture = subMeshUpload.Textures[static_cast<EnumInt>(eTextureType::Diffuse)];
        (void)memcpy(diffuseTexture.FilePath, filePath, strlen(reinterpret_cast<const char*>(filePath)) + 1);
        diffuseTexture.TextureType = eTextureType::Diffuse;

        ImportedMeshData& subMesh = modelContainer.SubMeshes.front();
        subMesh.MaterialParam.IsLitOn = static_cast<float>(false);

        outImportedModelData = std::move(modelContainer);
        return true;
    }

    bool Loader::LoadBillboard(ImportedModelContainer& outImportedModelData)
    {
        ImportedModelContainer modelContainer = {};
        MeshGenerator::CreatePlane(modelContainer);

        ASSERT(modelContainer.SubMeshes.empty() == false, "billboard의 subMesh가 비어 있습니다. CreatePlane가 실패한 것 같습니다.");

        ImportedMeshDataUpload& subMeshUpload = modelContainer.SubMeshesUpload.front();
        PipelineStates& states = subMeshUpload.States.front();
        states.Shader = eShader::Texture;
        states.Topology = ePrimitiveTopology::TriangleStrip;
        states.RasterType = eRasterType::Basic;
        states.BlendState = eBlendState::AlphaBlend;
        states.DepthStencilState = eDepthStencilState::DepthOnMaskAllCompLessEqual;
        states.RenderPass = eRenderPass::Main;

        const int8_t* const filePath = reinterpret_cast<const int8_t*>("Assets/Textures/lightIcon.png");
        ImportedTextureData& diffuseTexture = subMeshUpload.Textures[static_cast<EnumInt>(eTextureType::Diffuse)];
        (void)memcpy(diffuseTexture.FilePath, filePath, strlen(reinterpret_cast<const char*>(filePath)) + 1);
        diffuseTexture.TextureType = eTextureType::Diffuse;

        ImportedMeshData& subMesh = modelContainer.SubMeshes.front();
        subMesh.MaterialParam.IsLitOn = static_cast<float>(false);

        outImportedModelData = std::move(modelContainer);
        return true;
    }

    bool Loader::LoadFloor(ImportedModelContainer& outImportedModelData)
    {
        renderer::ImportedModelContainer modelContainer = {};
        renderer::MeshGenerator::CreateGrid(XMFLOAT2(0.0f, 0.0f), 10, 10, 2, modelContainer);

        ASSERT(modelContainer.SubMeshes.empty() == false, "floor의 subMesh가 비어 있습니다. CreateGrid가 실패한 것 같습니다.");

        ImportedMeshDataUpload& subMeshUpload = modelContainer.SubMeshesUpload.front();
        PipelineStates& states = subMeshUpload.States.front();
        states.Shader = eShader::Color;
        states.Topology = ePrimitiveTopology::Triangles;
        states.RasterType = eRasterType::Basic;
        states.BlendState = eBlendState::Opaque;
        states.DepthStencilState = eDepthStencilState::DepthOnMaskAllCompLessEqual;
        states.RenderPass = eRenderPass::Main;

        ImportedMeshData& subMesh = modelContainer.SubMeshes.front();
        subMesh.MaterialParam.Diffuse = XMFLOAT3(0.80f, 0.72f, 0.56f);
        subMesh.MaterialParam.Opacity = 1.0f;
        subMesh.MaterialParam.IsLitOn = static_cast<float>(true);
        subMesh.MaterialParam.Ambient = XMFLOAT3(0.2f, 0.2f, 0.2f);
        subMesh.MaterialParam.Shininess = 8;
        subMesh.MaterialParam.Specular = XMFLOAT3(0.16f, 0.144f, 0.112f);

        outImportedModelData = std::move(modelContainer);
        return true;
    }
}
