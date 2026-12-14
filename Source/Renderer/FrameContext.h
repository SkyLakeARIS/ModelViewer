#pragma once
#include "GfxPrerequisites.h"
#include "../Util/Type.h"
#include "Resources/VertexType.h"

namespace renderer
{
    class Buffer;
    class DescriptorAllocator;
    class Sampler;
    class DescriptorSet;
    class Image;

    struct FrameData
    {
        VkCommandPool Pool;
        VkCommandBuffer Buffer;
        VkSemaphore ImageReadySemaphore;
        VkFence RenderFinishedFence;
    };

    class FrameContext
    {
    public:
        FrameContext(const VkDevice& device, VmaAllocator vmaAllocator);
        ~FrameContext();

        bool Initialize();
        void SetupCommonDescriptorSet(DescriptorSet* const commonDescriptorSet, Sampler* const shadowMapSampler);

        VkResult AcquireSwapchainImage(const VkSwapchainKHR& swapchain, uint32_t& outImageIndex) const;
        void WaitForLastFrame() const;
        void ResetFence() const;

        void CountFrame();

        void AllocateUniformData(HashId64 ownerObjectId, std::vector<BufferRange>& outRanges) const;
        void AddSetListener(DescriptorSet* const descriptorSet);
        void ReleaseUniformData(HashId64 ownerObjectId) const;
        void UpdateSetBindings() const;
        void UpdateUniformData(const void* const pData, uint32_t count, uint32_t elementSize, uint32_t offset) const;
        void UpdateCommonUniform(const void* const pData, uint32_t count, uint32_t elementSize) const;

        void CollectOldResources();
        void RemovePendingResources();


        DescriptorSet* GetCommonDescriptorSet() const;
        uint32_t GetNowInFlightIndex() const;
        VkSemaphore GetImageReadySemaphoreInFlight() const;
        VkFence GetRenderFinishedSemaphoreInFlight() const;
        VkCommandBuffer GetCommandBufferInFlight() const;
        VkDescriptorSet GetCommandDescriptorSetInFlight() const;
        VkImage GetShadowImageInFlight() const;
        VkImageView GetShadowImageViewInFlight() const;
    public:
        static VkExtent2D GetShadowMapResolution();
    private:
        bool createShadowMapResources();
    private:
        static const uint32_t sShadowMapResolution;
    private:
        VkDevice mDevice;
        VmaAllocator mVmaAllocator;
        uint32_t mMaxFrameInFlightCount;
        std::vector<FrameData> mInFlights;
        std::vector<Buffer*> mUniformBuffers;
        uint32_t mUniformDataSize;
        std::vector<std::vector<std::pair<VkBuffer, VmaAllocation>>> mPendingUniformBuffers;
        uint32_t mNowInFlightIndex;
        DescriptorSet* mCommonDescriptorSet;
        std::vector<Image*> mShadowImages;
    };
}
