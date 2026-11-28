#pragma once
#include "GfxPrerequisites.h"

namespace renderer
{
    class Uploader final
    {
    public:
        static bool Initialize(VkDevice device, VmaAllocator vmaAllocator, VkCommandBuffer buffer, VkCommandPool pool, VkQueue queue, uint32_t queueFamilyIndex);
        static void Release();

        // memProperties에 따라서 변경.
        static void UploadBuffer(const void* const pData, uint32_t sizeInBytes, uint32_t offset, uint32_t memProperties, VmaAllocation dstVmaAllocation, VkBuffer dstBuffer);

        static void CopyBufferToBuffer(VkBuffer srcBuf, VkBuffer dstBuf, uint32_t copySize);
        static void CopyBufferToImage(VkBuffer srcBuf, VkImage dstImage, const std::vector<VkBufferImageCopy2>& regions);

        static void TransitionImageLayout(VkCommandBuffer commandBuffer, VkImage image, VkImageLayout oldLayout, VkImageLayout newLayout, VkAccessFlags2 srcAccessMask, VkAccessFlags2 dstAccessMask, VkPipelineStageFlags2 srcStageMask, VkPipelineStageFlags2 dstStageMask, VkImageAspectFlags aspectMask);

    private:
        static void uploadBufferStaging(VkBuffer srcBuffer, VkBuffer dstBuffer, uint32_t sizeInBytes, uint32_t srcOffset, uint32_t dstOffset);
        
    private:
        Uploader() = default;
        ~Uploader() = default;
    private:
        static VkDevice sDevice;
        // TODO: 추후 외부 동기화 필요한 개체
        static VmaAllocator sVmaAllocator;
        static VkCommandBuffer sCommandBuffer;
        static VkCommandPool sCommandPool;
        static VkQueue sGraphicsQueue;
        static VkFence sFence;
        static uint32_t sGraphicsQueueFamilyIndex;
    };
}
