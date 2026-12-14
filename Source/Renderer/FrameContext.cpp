#include "FrameContext.h"
#include "../Util/Macro.h"
#include "Shader/DescriptorSet.h"
#include "VkHelper.h"
#include "Resources/Buffer.h"
#include "Resources/Image.h"
#include "Shader/DescriptorAllocator.h"
#include "Shader/DescriptorLayout.h"

namespace renderer
{
    const uint32_t FrameContext::sShadowMapResolution = 2048;

    FrameContext::FrameContext(const VkDevice& device, VmaAllocator vmaAllocator)
        : mDevice(device)
        , mVmaAllocator(vmaAllocator)
        , mMaxFrameInFlightCount(0)
        , mUniformDataSize(256)
        , mNowInFlightIndex(0)
        , mCommonDescriptorSet(nullptr)
    {
    }

    FrameContext::~FrameContext()
    {
        for (const auto& buffers : mUniformBuffers)
        {
            buffers->GetOldBuffers(mPendingUniformBuffers[mNowInFlightIndex]);
        }

        for (const auto& buffers : mPendingUniformBuffers)
        {
            for (const auto& buffer : buffers)
            {
                vmaDestroyBuffer(mVmaAllocator, buffer.first, buffer.second);
            }
            mPendingUniformBuffers[mNowInFlightIndex].clear();
            std::vector<std::pair<VkBuffer, VmaAllocation>>().swap(mPendingUniformBuffers[mNowInFlightIndex]);
        }
        mPendingUniformBuffers[mNowInFlightIndex].clear();
        std::vector<std::vector<std::pair<VkBuffer, VmaAllocation>>>().swap(mPendingUniformBuffers);

        mCommonDescriptorSet = nullptr;

        for(auto& shadowImage : mShadowImages)
        {
            delete shadowImage;
            shadowImage = nullptr;
        }
        mShadowImages.clear();
        std::vector<Image*>().swap(mShadowImages);


        for (const auto& frame : mInFlights)
        {
            vkDestroyCommandPool(mDevice, frame.Pool, nullptr);
            vkDestroySemaphore(mDevice, frame.ImageReadySemaphore, nullptr);
            vkDestroyFence(mDevice, frame.RenderFinishedFence, nullptr);
        }
        mInFlights.clear();
        std::vector<FrameData>().swap(mInFlights);

        for (auto& buffer : mUniformBuffers)
        {
            delete buffer;
            buffer = nullptr;
        }
        mUniformBuffers.clear();
        std::vector<Buffer*>().swap(mUniformBuffers);

        mVmaAllocator = nullptr;
        mDevice = nullptr;
    }

    bool FrameContext::Initialize()
    {
        mMaxFrameInFlightCount = VkHelper::GetMaxFrameInFlightCount();

        VkCommandPoolCreateInfo commandPoolCreateInfo{};
        commandPoolCreateInfo.sType = VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO;
        commandPoolCreateInfo.queueFamilyIndex = VkHelper::GetGraphicsQueueFamilyIndex();
        commandPoolCreateInfo.flags = VK_COMMAND_POOL_CREATE_RESET_COMMAND_BUFFER_BIT;

        VkCommandBufferAllocateInfo commandBufferAllocateInfo{};
        commandBufferAllocateInfo.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO;
        commandBufferAllocateInfo.commandBufferCount = 1;
        commandBufferAllocateInfo.level = VK_COMMAND_BUFFER_LEVEL_PRIMARY;

        VkSemaphoreCreateInfo semaphoreCreateInfo{};
        semaphoreCreateInfo.sType = VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO;

        VkFenceCreateInfo fenceCreateInfo{};
        fenceCreateInfo.sType = VK_STRUCTURE_TYPE_FENCE_CREATE_INFO;
        fenceCreateInfo.flags = VK_FENCE_CREATE_SIGNALED_BIT;

        mInFlights.resize(mMaxFrameInFlightCount);
        for (auto& frame : mInFlights)
        {
            VkResult result = vkCreateCommandPool(mDevice, &commandPoolCreateInfo, nullptr, &frame.Pool);
            if (result != VK_SUCCESS)
            {
                ASSERT(false, "CommandPool 생성 실패 resultCode(%d)", result);
                return false;
            }

            commandBufferAllocateInfo.commandPool = frame.Pool;
            result = vkAllocateCommandBuffers(mDevice, &commandBufferAllocateInfo, &frame.Buffer);
            if (result != VK_SUCCESS)
            {
                ASSERT(false, "CommandBuffer 생성 실패 resultCode(%d)", result);
                return false;
            }

            result = vkCreateSemaphore(mDevice, &semaphoreCreateInfo, nullptr, &frame.ImageReadySemaphore);
            if (result != VK_SUCCESS)
            {
                ASSERT(false, "Semaphore(ImageReady) 생성 실패 resultCode(%d)", result);
                return false;
            }

            result = vkCreateFence(mDevice, &fenceCreateInfo, nullptr, &frame.RenderFinishedFence);
            if (result != VK_SUCCESS)
            {
                ASSERT(false, "Fence 생성 실패 resultCode(%d)", result);
                return false;
            }
        }

        if(createShadowMapResources() == false)
        {
            ASSERT(false, "셰도우 이미지 리소스 생성 실패");
            return false;
        }

        mPendingUniformBuffers.resize(mMaxFrameInFlightCount);
        mUniformBuffers.reserve(mMaxFrameInFlightCount);
        for (uint32_t inFlightIndex = 0; inFlightIndex < mMaxFrameInFlightCount; ++inFlightIndex)
        {
            Buffer* uniformBuffer = new Buffer(mDevice, mVmaAllocator);
            if(uniformBuffer->Create(mUniformDataSize, Buffer::eBufferType::Uniform, VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT, VkHelper::GetGraphicsQueueFamilyIndex()) == false)
            {
                ASSERT(false, "uniform buffer 생성 실패.");
                delete uniformBuffer;
                uniformBuffer = nullptr;
                return false;
            }

            mUniformBuffers.push_back(uniformBuffer);
        }

        return true;
    }

    void FrameContext::SetupCommonDescriptorSet(DescriptorSet* const commonDescriptorSet, Sampler* const shadowMapSampler)
    {
        mCommonDescriptorSet = commonDescriptorSet;

        std::vector<DescriptorWriteInfo> writeInfos;
        DescriptorLayout::GetLayoutWriteInfos(eLayoutType::Common, writeInfos);
        for (uint32_t inFlightIndex = 0; inFlightIndex < mMaxFrameInFlightCount; ++inFlightIndex)
        {
            for (auto& writeInfo : writeInfos)
            {
                if (writeInfo.bTexture)
                {
                    writeInfo.ImageView = mShadowImages[inFlightIndex]->GetImageView();
                }
                else if (writeInfo.Descriptor.Type == VK_DESCRIPTOR_TYPE_SAMPLER)
                {
                    writeInfo.Sampler = shadowMapSampler;
                }
                else if (writeInfo.Descriptor.Type == VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER)
                {
                    writeInfo.Buffer = mUniformBuffers[inFlightIndex];
                    const BufferRange uniformDataRange = mCommonDescriptorSet->GetUniformRange(inFlightIndex);
                    writeInfo.Offset = uniformDataRange.StartIndex;
                    writeInfo.Range = uniformDataRange.Count;
                }
            }
            mCommonDescriptorSet->UpdateDescriptorSet(writeInfos, inFlightIndex);
        }
    }

    VkResult FrameContext::AcquireSwapchainImage(const VkSwapchainKHR& swapchain, uint32_t& outImageIndex) const
    {
        uint32_t nextImageIndex = UINT32_MAX;
        VkAcquireNextImageInfoKHR acqNextImageInfo{};
        acqNextImageInfo.sType = VK_STRUCTURE_TYPE_ACQUIRE_NEXT_IMAGE_INFO_KHR;
        acqNextImageInfo.semaphore = mInFlights[mNowInFlightIndex].ImageReadySemaphore;
        acqNextImageInfo.swapchain = swapchain;
        acqNextImageInfo.timeout = 1'000'000'000; // 1sec
        acqNextImageInfo.deviceMask = 1;

        const VkResult result = vkAcquireNextImage2KHR(mDevice, &acqNextImageInfo, &nextImageIndex);
        outImageIndex = nextImageIndex;

        return result;
    }

    void FrameContext::WaitForLastFrame() const
    {
        // wait 1sec = 1'000'000'000
        const VkResult result = vkWaitForFences(mDevice, 1, &mInFlights[mNowInFlightIndex].RenderFinishedFence, VK_TRUE, 1'000'000'000);
        if (result != VK_SUCCESS)
        {
            ASSERT(false, "Fence Wait LastFrame 실패 resultCode(%d)", result);
        }
    }

    void FrameContext::ResetFence() const
    {
        (void)vkResetFences(mDevice, 1, &mInFlights[mNowInFlightIndex].RenderFinishedFence);
    }

    void FrameContext::CountFrame()
    {
        mNowInFlightIndex = (mNowInFlightIndex + 1) % mMaxFrameInFlightCount;
    }

    void FrameContext::AllocateUniformData(HashId64 ownerObjectId, std::vector<BufferRange>& outRanges) const
    {
        ASSERT(mUniformBuffers.empty() == false, "FrameContext가 초기화되지 않은 것 같습니다.");
        ASSERT(outRanges.empty(), "outRange는 비어있어야 합니다.");
        ASSERT(ownerObjectId > 0, "ownerObjectId는 1 이상의 유효한 값이어야 합니다. ownerObjectId(%llu)", ownerObjectId);
        for (uint32_t inFlightIndex = 0; inFlightIndex < mMaxFrameInFlightCount; ++inFlightIndex)
        {
            BufferRange range{};
            mUniformBuffers[inFlightIndex]->AddUniformData(nullptr, 1, mUniformDataSize, ownerObjectId, range);
            outRanges.push_back(range);
        }
    }

    void FrameContext::AddSetListener(DescriptorSet* const descriptorSet)
    {
        for (uint32_t inFlightIndex = 0; inFlightIndex < mMaxFrameInFlightCount; ++inFlightIndex)
        {
            mUniformBuffers[inFlightIndex]->AddDescriptorSetListener(descriptorSet->GetOwnerObjectID(), new RefreshBufferListener(descriptorSet, inFlightIndex));
        }
    }

    void FrameContext::ReleaseUniformData(HashId64 ownerObjectId) const
    {
        for (uint32_t inFlightIndex = 0; inFlightIndex < mMaxFrameInFlightCount; ++inFlightIndex)
        {
            mUniformBuffers[inFlightIndex]->RemoveData(ownerObjectId, Buffer::eDataType::Uniform);
        }
    }

    void FrameContext::UpdateSetBindings() const
    {
        mCommonDescriptorSet->UpdateSetBindings(mNowInFlightIndex);
    }

    void FrameContext::UpdateUniformData(const void* const pData, uint32_t count, uint32_t elementSize, uint32_t offset) const
    {
        ASSERT(count*elementSize <= mUniformDataSize, "할당 받은 크기보다 큰 데이터가 감지되었습니다. 현재 uniform 데이터 사이즈(%d)", mUniformDataSize);
        mUniformBuffers[mNowInFlightIndex]->WriteData(pData, count, elementSize, offset);
    }

    void FrameContext::UpdateCommonUniform(const void* const pData, uint32_t count, uint32_t elementSize) const
    {
        const BufferRange uniformDataRange = mCommonDescriptorSet->GetUniformRange(mNowInFlightIndex);
        UpdateUniformData(pData, count, elementSize, uniformDataRange.StartIndex);
    }

    void FrameContext::CollectOldResources()
    {
        mUniformBuffers[mNowInFlightIndex]->GetOldBuffers(mPendingUniformBuffers[mNowInFlightIndex]);
    }

    void FrameContext::RemovePendingResources()
    {
        for (const auto& buffer : mPendingUniformBuffers[mNowInFlightIndex])
        {
            vmaDestroyBuffer(mVmaAllocator, buffer.first, buffer.second);
        }
        mPendingUniformBuffers[mNowInFlightIndex].clear();
    }

    DescriptorSet* FrameContext::GetCommonDescriptorSet() const
    {
        return mCommonDescriptorSet;
    }

    uint32_t FrameContext::GetNowInFlightIndex() const
    {
        return mNowInFlightIndex;
    }

    VkSemaphore FrameContext::GetImageReadySemaphoreInFlight() const
    {
        return mInFlights[mNowInFlightIndex].ImageReadySemaphore;
    }

    VkFence FrameContext::GetRenderFinishedSemaphoreInFlight() const
    {
        return mInFlights[mNowInFlightIndex].RenderFinishedFence;
    }

    VkCommandBuffer FrameContext::GetCommandBufferInFlight() const
    {
        return mInFlights[mNowInFlightIndex].Buffer;
    }

    VkDescriptorSet FrameContext::GetCommandDescriptorSetInFlight() const
    {
        return mCommonDescriptorSet->GetDescriptorSet(mNowInFlightIndex);
    }

    VkImage FrameContext::GetShadowImageInFlight() const
    {
        return mShadowImages[mNowInFlightIndex]->GetImage();
    }

    VkImageView FrameContext::GetShadowImageViewInFlight() const
    {
        return mShadowImages[mNowInFlightIndex]->GetImageView();
    }

    VkExtent2D FrameContext::GetShadowMapResolution()
    {
        return { sShadowMapResolution, sShadowMapResolution };
    }

    bool FrameContext::createShadowMapResources()
    {
        mShadowImages.reserve(mMaxFrameInFlightCount);
        const uint32_t graphicsQueueFamilyIndex = VkHelper::GetGraphicsQueueFamilyIndex();
        const VkFormat shadowImageFormat = VkHelper::GetSupportImageFormat({ VK_FORMAT_D32_SFLOAT , VK_FORMAT_D24_UNORM_S8_UINT, VK_FORMAT_D16_UNORM }, VK_IMAGE_TILING_OPTIMAL, VK_FORMAT_FEATURE_DEPTH_STENCIL_ATTACHMENT_BIT | VK_FORMAT_FEATURE_SAMPLED_IMAGE_BIT);
        VkHelper::SetShadowImageFormat(shadowImageFormat);

        constexpr VkExtent3D SHADOW_IMAGE_EXTENT{ sShadowMapResolution, sShadowMapResolution, 1 };
        for (uint32_t frame = 0; frame < mMaxFrameInFlightCount; ++frame)
        {
            Image* shadowImage = new Image(mDevice, mVmaAllocator);

            shadowImage->Create({}, graphicsQueueFamilyIndex, VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT | VK_IMAGE_USAGE_SAMPLED_BIT, SHADOW_IMAGE_EXTENT, 1, VK_IMAGE_TYPE_2D, shadowImageFormat, {}, VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT, true, VK_IMAGE_ASPECT_DEPTH_BIT);

            mShadowImages.push_back(shadowImage);
            if(shadowImage->GetImageView() == nullptr)
            {
                ASSERT(false, "ShadowImageView 생성 실패.");
                return false;
            }
        }
        return true;
    }
}
