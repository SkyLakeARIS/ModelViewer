#pragma once
#include <atomic>
#include "../GfxPrerequisites.h"
#include "../../Util/Type.h"

namespace renderer
{
    class Image;

    class Texture
    {
    public:
        Texture(const VkDevice& device, VmaAllocator vmaAllocator);
        ~Texture();

        bool Create(const int8_t* const filePath);
        bool Create(const void* const data, uint32_t width, uint32_t height, uint32_t componentCount, uint32_t imageCount);
        void Release();

        VkImageView GetImageView() const;
    private:
        bool create(const void* const data, uint32_t width, uint32_t height, uint32_t componentCount, uint32_t imageCount, VkImageCreateFlags createFlags, VkImageViewType viewType);
        bool loadImage(const int8_t* const filePath, DirectX::ScratchImage& outImage);
    private:
        VkDevice mDevice;
        VmaAllocator mVmaAllocator;
        Image* mImage;
        VkImageView mImageView;

        std::atomic_int32_t mRefCount;
    };
}
