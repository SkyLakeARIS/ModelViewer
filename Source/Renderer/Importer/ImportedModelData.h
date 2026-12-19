#pragma once
#include <vector>
#include "../../Util/Define.h"
#include "../Resources/Material.h"
#include "../Resources/VertexType.h"

namespace renderer
{
    struct ImportedTextureData
    {
        int8_t FilePath[util::MAX_PATH_LENGTH];
        eTextureType TextureType;
    };

    struct ImportedMeshData
    {
        int8_t MeshName[util::MAX_NAME_LENGTH];
        uint8_t* VertexBuffer;
        uint32_t VertexCount;
        uint8_t* IndexBuffer;
        uint32_t IndexCount;
        PhongFactors MaterialParam;
        XMFLOAT3 MinBound;
        XMFLOAT3 MaxBound;
        ImportedTextureData Textures[static_cast<int32_t>(eTextureType::TextureTypeCount)];
        PipelineStates States;
    };

    struct ImportedModelContainer
    {
        HashID ModelHash;
        std::vector<ImportedMeshData> SubMeshes;
    };
}
