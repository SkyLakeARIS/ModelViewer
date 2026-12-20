#pragma once
#include <vector>
#include "../../Util/Define.h"
#include "../Resources/Material.h"
#include "../Resources/VertexType.h"
#include "../Resources/RenderTypes.h"

namespace renderer
{
    // TODO: 적절한 곳으로 이동 필요함. RenderType과 VertexType이 서로 걸리지 않는 위치
    struct PipelineStates
    {
        eShader Shader;
        eVertexFormat VertexFormat;
        ePrimitiveTopology Topology;
        eRasterType RasterType;
        eBlendState BlendState;
        eDepthStencilState DepthStencilState;
        eRenderPass RenderPass;
    };

    struct ImportedTextureData
    {
        int8_t FilePath[util::MAX_PATH_LENGTH];
        eTextureType TextureType;
    };

    struct ImportedMeshDataUpload
    {
        // ImportedMeshData배열을 펼치면
        HashID SubModelHash;
        uint8_t* VertexBuffer;
        uint32_t VertexCount;
        uint32_t VertexFormatSize;
        uint8_t* IndexBuffer;
        uint32_t IndexCount;
        uint32_t IndexFormatSize;
        std::vector<PipelineStates> States;
        ImportedTextureData Textures[static_cast<int32_t>(eTextureType::TextureTypeCount)];
        int8_t SubMeshName[util::MAX_NAME_LENGTH];
        uint32_t ObjectID;
    };

    struct ImportedMeshData
    {
        HashID SubModelHash;
        int8_t MeshName[util::MAX_NAME_LENGTH];
        PhongFactors MaterialParam;
        XMFLOAT3 MinBound;
        XMFLOAT3 MaxBound;
    };

    struct ImportedModelContainer
    {
        HashID ModelHash;
        int8_t MeshName[util::MAX_NAME_LENGTH];
        XMFLOAT3 MinBound;
        XMFLOAT3 MaxBound;
        std::vector<ImportedMeshData> SubMeshes;
        std::vector<ImportedMeshDataUpload> SubMeshesUpload;
    };
}
