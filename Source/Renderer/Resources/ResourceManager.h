#pragma once
#include <unordered_map>
#include "../GfxPrerequisites.h"
#include "../../Util/Type.h"

namespace renderer
{
    class FrameContext;
    enum class eRenderPass : uint8_t;
    enum class eDepthStencilState;
    enum eBlendState : uint8_t;
    enum class eRasterType : uint8_t;
    enum class ePrimitiveTopology : uint8_t;
    enum class eVertexFormat : uint8_t;
    class Buffer;
    class Sampler;
    enum class eSamplerType : uint8_t;
    enum class eShader : uint8_t;
    class ShaderModule;
    class Shader;
    class Texture;

    class ResourceManager
    {
    private:
        // TODO: resource 추상화 전까지 사용
        struct PipelineRef
        {
            VkPipeline Pipeline;
            uint32_t RefCount;
        };
        struct TextureRef
        {
            Texture* Texture;
            uint32_t RefCount;
        };
    public:
        ResourceManager(VkDevice device, VmaAllocator vmaAllocator, FrameContext* frameContext);
        ~ResourceManager();

        bool CreateDefaultResources();
        bool CreateShaders();
        bool CreateSamplers();
        bool CreateBuffers();

        void AddBufferData(const void* const pVtxData, uint32_t vtxCount, uint32_t vtxElementSize, const void* const pIdxData, uint32_t idxCount, uint32_t idxElementSize, HashID hash, BufferRange& outVtxRange, BufferRange& outIdxRange);
        void RemoveBufferData(HashID hash, bool bVertexData);
        void AddTexture(const int8_t* const filePath, HashID& outHash, bool bIsDDS);
        void RemoveTexture(HashID hash);
        void AddPipeline(HashID& outPipelineHash, eShader shader, eVertexFormat vertexFormat, ePrimitiveTopology topology, eRasterType rasterType, eBlendState blendState, eDepthStencilState depthStencilState, eRenderPass renderPass);
        void RemovePipeline(HashID hash);

        void CollectOldResources();
        void RemovePendingResources();

        Texture* TryGetTexture(HashID hash);
        Shader* GetShaderByType(eShader type) const;
        Sampler* GetSamplerByType(eSamplerType type) const;
        VkPipeline TryGetPipeline(HashID hash);
        Buffer* GetBuffer(bool bVertexBuffer) const;
    private:
        VkDevice mDevice;
        VmaAllocator mVmaAllocator;
        FrameContext* mFrameContext;
        HashID mDefaultTextureHash;
        // MEMO: 주요 리소스-- Texture, shader, sampler, shaderModule, image, buffer
        // 물체를 생성하는 과정은 Loader가 로드 리소스 생성, 초기화 - 각 매니저에 할당 - 오브젝트 매니저에 추가
        // 제거의 경우는 일단 - 앱에서 제거를 요청할 때.
        std::unordered_map<HashID, TextureRef> mTextures;
        std::unordered_map<HashID, ShaderModule*> mShaderModules;
        std::vector<Shader*> mShaders;
        std::unordered_map<eSamplerType, Sampler*> mSamplers;
        std::unordered_map<HashID, PipelineRef> mPipelines;
        Buffer* mVertexBuffer;
        std::vector<std::vector<std::pair<VkBuffer, VmaAllocation>>> mPendingBuffers;
    };
}
