#pragma once
#include "../Util/Type.h"
#include "Resources/RenderTypes.h"
#include "Resources/VertexType.h"
#include "Shader/ShaderType.h"

namespace renderer
{
    struct RenderPacket
    {
        RenderPacket(ObjectID objID, HashID subMeshHash, const PushConstantBlock& pcData, float distance, const BufferRange& vertexRange, const BufferRange& IndexRange, eShader shader, eRenderPass renderPass, bool bTransparency):
            ObjectID(objID),
            SubMeshHash(subMeshHash),
            PushConstantData(pcData),
            Distance(distance),
            VertexRange(vertexRange),
            IndexRange(IndexRange),
            Shader(shader),
            RenderPass(renderPass),
            bTransparency(bTransparency)
        {
        }

        ObjectID ObjectID;
        HashID SubMeshHash;
        renderer::PushConstantBlock PushConstantData;
        float Distance;
        renderer::BufferRange VertexRange;
        renderer::BufferRange IndexRange;
        renderer::eShader Shader;
        renderer::eRenderPass RenderPass;
        bool bTransparency;
    };
}
