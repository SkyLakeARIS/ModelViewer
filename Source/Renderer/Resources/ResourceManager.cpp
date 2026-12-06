#include "Buffer.h"
#include "PipelineBuilder.h"
#include "ResourceManager.h"
#include "Sampler.h"
#include "Texture.h"
#include "../FrameContext.h"
#include "../VkHelper.h"
#include "../../Util/Macro.h"
#include "../../Util/Util.h"
#include "../Primitive/MeshGenerator.h"
#include "../Shader/DescriptorLayout.h"
#include "../Shader/Shader.h"
#include "../Shader/ShaderModule.h"
#include "../Shader/ShaderType.h"

namespace renderer
{
    ResourceManager::ResourceManager(VkDevice device, VmaAllocator vmaAllocator, FrameContext* frameContext)
        : mDevice(device)
        , mVmaAllocator(vmaAllocator)
        , mFrameContext(frameContext)
        , mDefaultTextureHash(0)
        , mVertexBuffer(nullptr)
        , mIndexBuffer(nullptr)
    {
        ASSERT(frameContext, "frameContext는 nullptr가 아니어야 합니다.");
    }

    ResourceManager::~ResourceManager()
    {
        CollectOldResources();
        RemovePendingResources();
        RemoveTexture(mDefaultTextureHash);

        for (const auto& samplerIt : mSamplers)
        {
            delete samplerIt.second;
        }

        for (const auto& shaderIt : mShaders)
        {
            delete shaderIt;
        }
        mShaders.clear();

        for (const auto& shaderModuleIt : mShaderModules)
        {
            delete shaderModuleIt.second;
        }
        mShaderModules.clear();

        for(auto& texIt : mTextures)
        {
            ASSERT(texIt.second.RefCount == 0, "깔끔하게 제거되지 않은 Texture 발견. hash(%u)", texIt.first);
            delete texIt.second.Texture;
            texIt.second.Texture = nullptr;
        }
        mTextures.clear();

        for (auto& pipelineIt : mPipelines)
        {
            ASSERT(pipelineIt.second.RefCount == 0, "깔끔하게 제거되지 않은 Pipeline 발견. hash(%u)", pipelineIt.first);
            vkDestroyPipeline(mDevice, pipelineIt.second.Pipeline, nullptr);
        }
        mPipelines.clear();

        delete mVertexBuffer;
        delete mIndexBuffer;

        mVmaAllocator = nullptr;
        mDevice = nullptr;
    }

    bool ResourceManager::CreateDefaultResources()
    {
        mPendingBuffers.resize(VkHelper::GetMaxFrameInFlightCount());

        // MEMO: default texture 구성(1*1 - magenta)
        int8_t virtualFilePath[util::MAX_PATH_LENGTH] = {};
        (void)sprintf_s(reinterpret_cast<char*>(virtualFilePath), util::MAX_PATH_LENGTH, "%sDefaultTexture.tex", reinterpret_cast<const char*>(MeshGenerator::VIRTUAL_ROOT_PATH));

        const HashID defaultTexHash = util::GetDjb2Hash(virtualFilePath);
        constexpr uint8_t DEFAULT_TEXTURE_IMAGE[4] = { 255, 0, 255, 255};


        const auto& textureIt = mTextures.find(defaultTexHash);
        ASSERT(textureIt == mTextures.end(), "기본 텍스처가 이미 존재합니다. 기본 리소스 초기화가 두 번 호출된 것 같습니다.");

        Texture* texture = new Texture(mDevice, mVmaAllocator);
        if (texture->Create(DEFAULT_TEXTURE_IMAGE, 1, 1, 4, 1) == false)
        {
            delete texture;
            texture = nullptr;
            ASSERT(false, "default texture 생성 실패.");
            return false;
        }
        TextureRef textureRef{};
        textureRef.Texture = texture;
        textureRef.RefCount = 1;
        mTextures.insert({ defaultTexHash, std::move(textureRef) });
        mDefaultTextureHash = defaultTexHash;

        return true;
    }

    bool ResourceManager::CreateShaders()
    {
        struct ShaderStageHash
        {
            eShader Type;
            HashID VertexShaderHash;
            HashID PixelShaderHash;
        };

        struct VertexShaderSourceInfo
        {
            eVertexShader Type;
            const char* SourcePath;
        };

        constexpr VertexShaderSourceInfo VertexShaderSourceList[] =
        {
            {eVertexShader::VsOutline, "Shaders/VsOutline.spv"},
            {eVertexShader::VsBasicWithShadow, "Shaders/VsBasicWithShadow.spv"},
            {eVertexShader::VsSimple, "Shaders/VsSimple.spv"},
            {eVertexShader::VsSkybox, "Shaders/VsSkybox.spv"},
            {eVertexShader::VsTexture, "Shaders/VsTexture.spv"},
            {eVertexShader::VsScreen, "Shaders/VsScreen.spv"},
            {eVertexShader::VsShadow, "Shaders/VsShadow.spv"},
            {eVertexShader::VsDeferred, "Shaders/VsDeferred.spv"},
            {eVertexShader::VsDebugColor, "Shaders/VsDebugColor.spv"},
        };
        static_assert(std::size(VertexShaderSourceList) == static_cast<uint8_t>(eVertexShader::VertexShaderCount), "열거형값과 List의 요소가 서로 일치해야 합니다.");


        struct PixelShaderSourceInfo
        {
            ePixelShader Type;
            const char* SourcePath;
        };

        constexpr PixelShaderSourceInfo PixelShaderSourceList[] =
        {
            {ePixelShader::PsOutline, "Shaders/PsOutline.spv"},
            {ePixelShader::PsBasicWithShadow, "Shaders/PsBasicWithShadow.spv"},
            {ePixelShader::PsBasicWithShadowMRT, "Shaders/PsBasicWithShadowMRT.spv"},
            {ePixelShader::PsShadow, "Shaders/PsShadow.spv"},
            {ePixelShader::PsTexture, "Shaders/PsTexture.spv"},
            {ePixelShader::PsSkybox, "Shaders/PsSkybox.spv"},
            {ePixelShader::PsSkyboxMRT, "Shaders/PsSkyboxMRT.spv"},
            {ePixelShader::PsColor, "Shaders/PsColor.spv"},
            {ePixelShader::PsColorMRT, "Shaders/PsColorMRT.spv"},
            {ePixelShader::PsColorWithShadow, "Shaders/PsColorWithShadow.spv"},
            {ePixelShader::PsDeferred, "Shaders/PsDeferred.spv"},
            {ePixelShader::PsTextureMRT, "Shaders/PsTextureMRT.spv"},
        };
        static_assert(std::size(PixelShaderSourceList) == static_cast<uint8_t>(ePixelShader::PixelShaderCount), "열거형값과 List의 요소가 서로 일치해야 합니다.");

        HashID vsHashes[static_cast<uint8_t>(eVertexShader::VertexShaderCount)];
        for (const VertexShaderSourceInfo shaderInfo : VertexShaderSourceList)
        {
            ShaderModule* shaderModule = new ShaderModule(mDevice);
            HashID shaderHash;
            if (shaderModule->Create(shaderInfo.SourcePath, eShaderStageType::Vertex, shaderHash) == false)
            {
                return false;
            }
            mShaderModules.insert({ shaderHash, shaderModule });
            vsHashes[static_cast<EnumInt>(shaderInfo.Type)] = shaderHash;
        }

        HashID psHashes[static_cast<uint8_t>(ePixelShader::PixelShaderCount)];
        for (const PixelShaderSourceInfo shaderInfo : PixelShaderSourceList)
        {
            ShaderModule* shaderModule = new ShaderModule(mDevice);
            HashID shaderHash;
            if (shaderModule->Create(shaderInfo.SourcePath, eShaderStageType::Pixel, shaderHash) == false)
            {
                return false;
            }
            mShaderModules.insert({ shaderHash, shaderModule });
            psHashes[static_cast<EnumInt>(shaderInfo.Type)] = shaderHash;
        }

        // construct shader mapping table
        const ShaderStageHash ShaderMapTable[] =
        {
            {eShader::Outline, vsHashes[static_cast<uint8_t>(eVertexShader::VsOutline)], psHashes[static_cast<uint8_t>(ePixelShader::PsOutline)]},
            {eShader::Skybox, vsHashes[static_cast<uint8_t>(eVertexShader::VsSkybox)], psHashes[static_cast<uint8_t>(ePixelShader::PsSkybox)]},
            { eShader::Shadow, vsHashes[static_cast<uint8_t>(eVertexShader::VsShadow)], psHashes[static_cast<uint8_t>(ePixelShader::PsShadow)]},
            {eShader::BasicWithShadow,  vsHashes[static_cast<uint8_t>(eVertexShader::VsBasicWithShadow)], psHashes[static_cast<uint8_t>(ePixelShader::PsBasicWithShadow)]},
            {eShader::Texture,  vsHashes[static_cast<uint8_t>(eVertexShader::VsTexture)], psHashes[static_cast<uint8_t>(ePixelShader::PsTexture)]},
            {eShader::Color,  vsHashes[static_cast<uint8_t>(eVertexShader::VsBasicWithShadow)], psHashes[static_cast<uint8_t>(ePixelShader::PsColorWithShadow)]},
            {eShader::DebugHUD,  vsHashes[static_cast<uint8_t>(eVertexShader::VsScreen)], psHashes[static_cast<uint8_t>(ePixelShader::PsTexture)]},
            {eShader::Deferred,  vsHashes[static_cast<uint8_t>(eVertexShader::VsDeferred)], psHashes[static_cast<uint8_t>(ePixelShader::PsDeferred)]},
            {eShader::DebugColor,  vsHashes[static_cast<uint8_t>(eVertexShader::VsDebugColor)], psHashes[static_cast<uint8_t>(ePixelShader::PsColor)]},
        };
        static_assert(std::size(ShaderMapTable) == static_cast<uint8_t>(eShader::ShaderCount), "열거형값과 ShaderMapTable의 요소가 서로 일치해야 합니다.");

        for (const auto& shaderEntryIt : ShaderMapTable)
        {
            const auto& vsModule = mShaderModules.find(shaderEntryIt.VertexShaderHash);
            ASSERT(vsModule != mShaderModules.end(), "Vs Module이 제대로 초기화되지 않았습니다. type(%d)", static_cast<EnumInt>(shaderEntryIt.Type));
            const auto& psModule = mShaderModules.find(shaderEntryIt.PixelShaderHash);
            ASSERT(psModule != mShaderModules.end(), "Ps Module이 제대로 초기화되지 않았습니다. type(%d)", static_cast<EnumInt>(shaderEntryIt.Type));
            Shader* shader = new Shader(mDevice);
            if (shader->Create(shaderEntryIt.Type, vsModule->second, psModule->second) == false)
            {
                return false;
            }
            mShaders.push_back(shader);
        }

        return true;
    }

    bool ResourceManager::CreateSamplers()
    {
        for (uint32_t samplerType = 0; samplerType < static_cast<uint32_t>(eSamplerType::SamplerCount); ++samplerType)
        {
            Sampler* sampler = new Sampler(mDevice);
            if (sampler->Create(static_cast<eSamplerType>(samplerType)) == false)
            {
                return false;
            }

            mSamplers.insert({ static_cast<eSamplerType>(samplerType), sampler });
        }
        return true;
    }

    bool ResourceManager::CreateBuffers()
    {
        const uint32_t graphicsQueueIndex = VkHelper::GetGraphicsQueueFamilyIndex();
        mVertexBuffer = new Buffer(mDevice, mVmaAllocator);
        if (mVertexBuffer->Create(8192 * 2, Buffer::eBufferType::Vertex, (VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT), graphicsQueueIndex) == false)
        {
            return false;
        }
        mIndexBuffer = new Buffer(mDevice, mVmaAllocator);
        if (mIndexBuffer->Create(8192 * 2, Buffer::eBufferType::Index, (VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT), graphicsQueueIndex) == false)
        {
            return false;
        }
        return true;
    }

    void ResourceManager::AddBufferData(const void* const pData, uint32_t elementSize, uint32_t count, HashID hash, BufferRange& outRange, bool bVertexData)
    {
        if(bVertexData)
        {
            mVertexBuffer->AddData(pData, count, elementSize, hash, outRange);
        }
        else
        {
            mIndexBuffer->AddData(pData, count, elementSize, hash, outRange);
        }
    }

    void ResourceManager::RemoveBufferData(HashID hash, bool bVertexData)
    {
        if (bVertexData)
        {
            mVertexBuffer->RemoveData(hash);
        }
        else
        {
            mIndexBuffer->RemoveData(hash);
        }
    }

    void ResourceManager::AddTexture(const int8_t* const filePath, HashID& outHash, bool bIsDDS)
    {
        const HashID hash = util::GetDjb2Hash(filePath);

        const auto& textureIt = mTextures.find(hash);
        if (textureIt == mTextures.end())
        {
            Texture* texture = new Texture(mDevice, mVmaAllocator);
            if(texture->Create(filePath) == false)
            {
                delete texture;
                texture = nullptr;
                outHash = mDefaultTextureHash;
                const auto& defaultTextureIt = mTextures.find(mDefaultTextureHash);
                ++defaultTextureIt->second.RefCount;
                return;
            }
            TextureRef textureRef{};
            textureRef.Texture = texture;
            textureRef.RefCount = 1;
            mTextures.insert({ hash, std::move(textureRef) });
        }
        else
        {
            ++textureIt->second.RefCount;
        }
        outHash = hash;
    }

    void ResourceManager::RemoveTexture(HashID hash)
    {
        const auto textureIt = mTextures.find(hash);
        ASSERT(textureIt != mTextures.end(), "존재하지 않는 texture를 제거하려고 합니다. hash(%u)", hash);
        --textureIt->second.RefCount;
        if (textureIt->second.RefCount == 0)
        {
            delete textureIt->second.Texture;
            mTextures.erase(textureIt);
        }
    }

    void ResourceManager::AddPipeline(HashID& outPipelineHash, eShader shader, eVertexFormat vertexFormat, ePrimitiveTopology topology, eRasterType rasterType, eBlendState blendState, eDepthStencilState depthStencilState, eRenderPass renderPass)
    {
        PipelineBuilder pipelineBuilder(mDevice);
        const HashID peekHash = pipelineBuilder.PeekPipelineHash(shader, vertexFormat, topology, rasterType, blendState, depthStencilState, renderPass);
        outPipelineHash = peekHash;

        const auto& pipelineIt = mPipelines.find(peekHash);
        if (pipelineIt != mPipelines.end())
        {
            ++pipelineIt->second.RefCount;
        }
        else
        {
            pipelineBuilder.SetRenderPass(renderPass);
            pipelineBuilder.SetColorBlendState(blendState);
            pipelineBuilder.SetDynamicState(true, true);
            pipelineBuilder.SetDepthStencilState(depthStencilState);
            pipelineBuilder.SetInputAssemblyState(topology);
            pipelineBuilder.SetMultiSamplerState(false);
            pipelineBuilder.SetRasterizationState(rasterType);
            pipelineBuilder.SetVertexInputState(vertexFormat);
            pipelineBuilder.SetShaderStage(*GetShaderByType(shader));
            pipelineBuilder.SetViewportState();
            const eLayoutType layoutType = DescriptorLayout::GetLayoutTypeByShaderType(shader);
            pipelineBuilder.SetPipelineLayout(DescriptorLayout::GetPipelineLayout(layoutType));

            if (renderPass == eRenderPass::Shadow)
            {
                std::vector<VkFormat> formats;
                pipelineBuilder.SetColorAttachInfo(formats, VkHelper::GetShadowImageFormat());
            }
            else
            {
                std::vector<VkFormat> formats(1, VkHelper::GetSwapchainImageFormat());
                pipelineBuilder.SetColorAttachInfo(formats, VkHelper::GetDepthStencilImageFormat());
            }

            VkPipeline pipeline;
            HashID pipelineHash;
            if (pipelineBuilder.Create(pipeline, pipelineHash))
            {
                PipelineRef pipelineRef{};
                pipelineRef.Pipeline = pipeline;
                pipelineRef.RefCount = 1;
                mPipelines.insert({ peekHash, std::move(pipelineRef) });
                ASSERT(pipelineHash == peekHash, "Pipeline hash가 서로 다릅니다. 로직 점검이 필요합니다.");
            }
            else
            {
                outPipelineHash = 0;
            }
        }
    }

    void ResourceManager::RemovePipeline(HashID hash)
    {
        const auto pipelineIt = mPipelines.find(hash);
        ASSERT(pipelineIt != mPipelines.end(), "존재하지 않는 pipeline을 제거하려고 합니다. hash(%u)", hash);
        --pipelineIt->second.RefCount;
        if (pipelineIt->second.RefCount == 0)
        {
            vkDestroyPipeline(mDevice, pipelineIt->second.Pipeline, nullptr);
            mPipelines.erase(pipelineIt);
        }
    }

    void ResourceManager::CollectOldResources()
    {
        const uint32_t nowInFlightIndex = mFrameContext->GetNowInFlightIndex();
        mVertexBuffer->GetOldBuffers(mPendingBuffers[nowInFlightIndex]);
        mIndexBuffer->GetOldBuffers(mPendingBuffers[nowInFlightIndex]);
    }

    void ResourceManager::RemovePendingResources()
    {
        const uint32_t nowInFlightIndex = mFrameContext->GetNowInFlightIndex();
        for(const auto& buffer : mPendingBuffers[nowInFlightIndex])
        {
            vmaDestroyBuffer(mVmaAllocator, buffer.first, buffer.second);
        }
        mPendingBuffers[nowInFlightIndex].clear();
    }

    Texture* ResourceManager::TryGetTexture(HashID hash)
    {
        Texture* tex = nullptr;
        const auto& texIt = mTextures.find(hash);
        if (texIt != mTextures.end())
        {
            tex = texIt->second.Texture;
        }
        return tex;
    }

    Shader* ResourceManager::GetShaderByType(eShader type) const
    {
        return mShaders[static_cast<EnumInt>(type)];
    }

    Sampler* ResourceManager::GetSamplerByType(eSamplerType type) const
    {
        const auto& samplerIt = mSamplers.find(type);
        ASSERT(samplerIt != mSamplers.end(), "Sampler가 생성되지 않았거나 잘못된 type입니다. type(%u)", static_cast<EnumInt>(type));
        return samplerIt->second;
    }

    VkPipeline ResourceManager::TryGetPipeline(HashID hash)
    {
        VkPipeline pipeline = nullptr;

        const auto pipelineIt = mPipelines.find(hash);
        if(pipelineIt != mPipelines.end())
        {
            pipeline = pipelineIt->second.Pipeline;
        }
        return pipeline;
    }

    Buffer* ResourceManager::GetBuffer(bool bVertexBuffer) const
    {
        return bVertexBuffer ? mVertexBuffer : mIndexBuffer;
    }
}
