#include "Image.h"
#include "../VkHelper.h"
#include "../../Util/Macro.h"

namespace renderer
{
    Image::Image(const VkDevice& device, VmaAllocator vmaAllocator)
        : mDevice(device)
        , mVmaAllocator(vmaAllocator)
        , mImage(nullptr)
        , mVmaAllocation(nullptr)
        , mImageCount(0)
    {
    }

    Image::~Image()
    {
        vmaDestroyImage(mVmaAllocator, mImage, mVmaAllocation);
        mImage = nullptr;
        mVmaAllocation = nullptr;
        mVmaAllocator = nullptr;
        mDevice = nullptr;
    }

    void Image::Create(VkImageLayout layout, uint32_t queueFamilyIndex, VkImageUsageFlags usage, VkExtent3D imageExtent, uint32_t imageCount, VkImageType type, VkFormat format, VkImageCreateFlags createFlags, VkMemoryPropertyFlagBits memoryProperty)
    {
        mImageCount = imageCount;

        VkImageCreateInfo imageCreateInfo{};
        imageCreateInfo.sType = VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO;
        imageCreateInfo.flags = createFlags;
        imageCreateInfo.extent = imageExtent;
        imageCreateInfo.format = format;
        imageCreateInfo.mipLevels = 1;
        imageCreateInfo.arrayLayers = imageCount;
        imageCreateInfo.samples = VK_SAMPLE_COUNT_1_BIT;
        imageCreateInfo.imageType = type;
        imageCreateInfo.tiling = VK_IMAGE_TILING_OPTIMAL;
        imageCreateInfo.usage = usage;
        imageCreateInfo.queueFamilyIndexCount = 1;
        imageCreateInfo.pQueueFamilyIndices = &queueFamilyIndex;
        imageCreateInfo.sharingMode = VK_SHARING_MODE_EXCLUSIVE;
        imageCreateInfo.initialLayout = layout;

        VmaAllocationCreateInfo allocationCreateInfo{};
        allocationCreateInfo.usage = VMA_MEMORY_USAGE_AUTO;
        const VkResult result = vmaCreateImage(mVmaAllocator, &imageCreateInfo, &allocationCreateInfo, &mImage, &mVmaAllocation, nullptr);
        ASSERT(result == VK_SUCCESS, "이미지 메모리 할당 실패. result(%d)", result);
    }

    void Image::Release()
    {
        // MEMO: Pooling 시에 활용할 리셋 함수
    }

    VkImage Image::GetImage() const
    {
        return mImage;
    }
}
