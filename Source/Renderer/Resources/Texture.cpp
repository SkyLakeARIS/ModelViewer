#include <filesystem>
#include <memory>
#include "Buffer.h"
#include "Image.h"
#include "Texture.h"
#include "../Uploader.h"
#include "../VkHelper.h"
#include "../../Util/Define.h"
#include "../../Util/Macro.h"

namespace renderer
{

    Texture::Texture(const VkDevice& device, VmaAllocator vmaAllocator)
        : mDevice(device)
        , mVmaAllocator(vmaAllocator)
        , mImage(nullptr)
        , mImageView(nullptr)
    {
    }

    Texture::~Texture()
    {
        delete mImage;
        mImage = nullptr;
        vkDestroyImageView(mDevice, mImageView, nullptr);

        mImageView = nullptr;
        mVmaAllocator = nullptr;
        mDevice = nullptr;
    }

    bool Texture::Create(const int8_t* const filePath)
    {
        ASSERT(filePath != nullptr, "invalid path. (filePath is nullptr) ");
        ASSERT(*filePath != ' ', "invalid path. (filePath may empty string) ");
        ASSERT(*filePath != '\0', "invalid path. (filePath may empty(null) string) ");


        DirectX::ScratchImage rawImage;
        if (loadImage(filePath, rawImage) == false)
        {
            return false;
        }

        const uint32_t imageCount = static_cast<uint32_t>(rawImage.GetImageCount());
        const uint32_t imagePixelSize = imageCount > 1 ? static_cast<uint32_t>(rawImage.GetImage(0, 1, 0)->pixels - rawImage.GetImage(0, 0, 0)->pixels) : static_cast<uint32_t>(rawImage.GetPixelsSize());

        const VkImageCreateFlags createFlags = rawImage.GetMetadata().IsCubemap() ? VK_IMAGE_CREATE_CUBE_COMPATIBLE_BIT : 0;
        VkImageViewType viewType = imageCount > 1 ? VK_IMAGE_VIEW_TYPE_2D_ARRAY : VK_IMAGE_VIEW_TYPE_2D;
        viewType = rawImage.GetMetadata().IsCubemap() ? VK_IMAGE_VIEW_TYPE_CUBE : viewType;

        return create((void*)rawImage.GetPixels(), static_cast<uint32_t>(rawImage.GetMetadata().width), static_cast<uint32_t>(rawImage.GetMetadata().height), imagePixelSize / static_cast<uint32_t>(rawImage.GetMetadata().width * rawImage.GetMetadata().height), imageCount, createFlags, viewType);
    }

    bool Texture::Create(const void* const data, uint32_t width, uint32_t height, uint32_t componentCount, uint32_t imageCount)
    {
        ASSERT(data != nullptr, "invalid data. (data is nullptr) ");
        ASSERT(imageCount, "imageCount는 1 이상이어야 합니다. imageCount(%u)", imageCount);
        ASSERT(componentCount, "componentCount는 1 이상이어야 합니다. componentCount(%u)", componentCount);

        const VkImageViewType viewType = imageCount > 1 ? VK_IMAGE_VIEW_TYPE_2D_ARRAY : VK_IMAGE_VIEW_TYPE_2D;
        return create(data, width, height, componentCount, imageCount, 0, viewType);
    }

    void Texture::Release()
    {
        // MEMO: Pooling 시에 활용할 리셋 함수
    }

    VkImageView Texture::GetImageView() const
    {
        return mImageView;
    }

    bool Texture::create(const void* const data, uint32_t width, uint32_t height, uint32_t componentCount, uint32_t imageCount, VkImageCreateFlags createFlags, VkImageViewType viewType)
    {
        const uint32_t graphicsQueueFamilyIndex = VkHelper::GetGraphicsQueueFamilyIndex();
        std::unique_ptr<Buffer> stagingBuffer = std::make_unique<Buffer>(mDevice, mVmaAllocator);
        if (stagingBuffer->Create(width * height * componentCount * imageCount, Buffer::eBufferType::Staging, VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT, graphicsQueueFamilyIndex) == false)
        {
            ASSERT(false, "텍스처 생성 중 실패(staging 단계) requestSize(%u)", width * height * componentCount * imageCount);
            return false;
        }

        stagingBuffer->AddDataOffset(data, width * height * imageCount, componentCount, 0);
        //
        // MEMO: 이미지 및 메모리 생성

        mImage = new Image(mDevice, mVmaAllocator);

        VkExtent3D imageExtent{ width, height, 1 };
        mImage->Create(VK_IMAGE_LAYOUT_UNDEFINED, graphicsQueueFamilyIndex, VK_IMAGE_USAGE_TRANSFER_DST_BIT | VK_IMAGE_USAGE_SAMPLED_BIT, imageExtent, imageCount, VK_IMAGE_TYPE_2D, VK_FORMAT_R8G8B8A8_SRGB, createFlags, VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT);

        // MEMO: staging buffer에서 이미지 메모리로 복사
        std::vector<VkBufferImageCopy2> regions;
        for (uint32_t nowImage = 0; nowImage < imageCount; ++nowImage)
        {
            VkBufferImageCopy2 copyImageInfo2{};
            copyImageInfo2.sType = VK_STRUCTURE_TYPE_BUFFER_IMAGE_COPY_2;
            VkImageSubresourceLayers subresourceLayers{ VK_IMAGE_ASPECT_COLOR_BIT, 0, nowImage, 1 };
            copyImageInfo2.imageSubresource = subresourceLayers;
            copyImageInfo2.imageOffset = { 0, 0, 0 };
            copyImageInfo2.imageExtent = imageExtent;
            copyImageInfo2.bufferOffset = static_cast<VkDeviceSize>(width) * height * componentCount * nowImage;
            copyImageInfo2.bufferImageHeight = 0;
            copyImageInfo2.bufferRowLength = 0;
            regions.push_back(copyImageInfo2);
        }

        Uploader::CopyBufferToImage(stagingBuffer->GetBuffer(), mImage->GetImage(), regions);


        VkImageViewCreateInfo imageViewCreateInfo{};
        imageViewCreateInfo.sType = VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO;
        imageViewCreateInfo.format = VK_FORMAT_R8G8B8A8_SRGB;
        imageViewCreateInfo.image = mImage->GetImage();
        imageViewCreateInfo.viewType = viewType;
        VkImageSubresourceRange subresourceRange = { VK_IMAGE_ASPECT_COLOR_BIT, 0, 1, 0, 1 };
        subresourceRange.layerCount = imageCount;
        imageViewCreateInfo.subresourceRange = subresourceRange;
        const VkResult result = vkCreateImageView(mDevice, &imageViewCreateInfo, nullptr, &mImageView);
        if (result != VK_SUCCESS)
        {
            ASSERT(false, "텍스처 생성 중 실패(ImageView)");
            return false;
        }

        return true;
    }

    bool Texture::loadImage(const int8_t* const filePath, DirectX::ScratchImage& outImage)
    {
        wchar_t texFilePath[util::MAX_PATH_LENGTH];
        
        const uint32_t filePathLength = static_cast<int32_t>(strlen(reinterpret_cast<char const*>(filePath)));
        std::filesystem::path path(reinterpret_cast<const char* const>(filePath));
        std::string fileExtension(path.extension().string());
        std::transform(fileExtension.begin(), fileExtension.end(), fileExtension.begin(), tolower);
        
        size_t  numConverted = 0;
        (void)mbstowcs_s(&numConverted, texFilePath, util::MAX_PATH_LENGTH, reinterpret_cast<char const*>(filePath), filePathLength);
        ASSERT(numConverted == (filePathLength + 1), "conversion result is incorrect. converted(%u) pathLength(%u)", numConverted, filePathLength);

        HRESULT result;
        
        if(fileExtension == ".dds")
        {
            result = LoadFromDDSFile(texFilePath, DirectX::DDS_FLAGS_FORCE_RGB, nullptr, outImage);
        }
        else if(fileExtension == ".png" || fileExtension == ".jpg")
        {
            result = LoadFromWICFile(texFilePath, DirectX::WIC_FLAGS_FORCE_RGB, nullptr, outImage);
        }
        else
        {
            ASSERT(false, "지원하지 않는 확장자 입니다. extension(%hs)", fileExtension.c_str());
            return false;
        }

        if (FAILED(result))
        {
            ASSERT(false, "리소스 로드 실패. result(%d)", result);
            return false;
        }

        return true;
    }
}
