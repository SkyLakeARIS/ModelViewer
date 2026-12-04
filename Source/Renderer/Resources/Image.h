#pragma once
#include "../GfxPrerequisites.h"

namespace renderer
{
    class Image
    {
    public:
        Image(const VkDevice& device, VmaAllocator vmaAllocator);
        ~Image();

        void Create(VkImageLayout layout, uint32_t queueFamilyIndex, VkImageUsageFlags usage, VkExtent3D imageExtent, uint32_t imageCount, VkImageType type, VkFormat format, VkImageCreateFlags createFlags, VkMemoryPropertyFlagBits memoryProperty, bool bMakeView, VkImageAspectFlags aspectFlags);

        void Release();

        VkImage GetImage() const;
        VkImageView GetImageView() const;
    private:
        VkDevice mDevice;
        VmaAllocator mVmaAllocator;
        VkImage mImage;
        VmaAllocation mVmaAllocation;
        VkImageView mImageView;
        uint32_t mImageCount;
    };
}
