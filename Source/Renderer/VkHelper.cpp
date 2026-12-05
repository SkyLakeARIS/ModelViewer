#include "VkHelper.h"
#include "../Util/Macro.h"

namespace renderer
{
    uint32_t VkHelper::sApiVersion = 0;
    uint32_t VkHelper::sGraphicsQueueFamilyIndex = UINT32_MAX;
    uint32_t VkHelper::sTransferQueueFamilyIndex = UINT32_MAX;
    VkPhysicalDeviceMemoryProperties VkHelper::sDeviceMemoryProperties = {};
    bool VkHelper::sbSupportStagingUpload = false;
    uint32_t VkHelper::sMaxFrameInFlightCount = 0;
    VkPhysicalDevice VkHelper::sPhysicalDevice = {};
    VkFormat VkHelper::sSwapchainImageFormat = {};
    VkFormat VkHelper::sDepthStencilImageFormat = {};
    VkFormat VkHelper::sShadowImageFormat = {};

    VkFormat VkHelper::GetSupportImageFormat(const std::vector<VkFormat>& candidates, VkImageTiling tiling, VkFormatFeatureFlags featureFlags)
    {
        for(const auto& candidate : candidates)
        {
            VkFormatProperties formatProperties;
            vkGetPhysicalDeviceFormatProperties(sPhysicalDevice, candidate, &formatProperties);

            if (((tiling == VkImageTiling::VK_IMAGE_TILING_LINEAR) && (formatProperties.linearTilingFeatures & featureFlags)) ||
                ((tiling == VkImageTiling::VK_IMAGE_TILING_OPTIMAL) && (formatProperties.optimalTilingFeatures & featureFlags)))
            {
                return candidate;
            }
        }
        ASSERT(false, "지원되는 Format이 존재하지 않습니다. 하드웨어 사양을 확인하거나 candidates 옵션을 확인하세요.");
        return VK_FORMAT_MAX_ENUM;
    }

    bool VkHelper::GetSupportSwapchainFormats(const VkPhysicalDeviceSurfaceInfo2KHR& deviceSurfaceInfo, const std::vector<VkSurfaceFormatKHR>& preferredFormats, VkSurfaceFormatKHR& outFormat)
    {
        ASSERT(sPhysicalDevice, "sPhysicalDevice 이 세팅되지 않았습니다.");
        ASSERT(preferredFormats.empty() == false, "preferredFormats이 비어있습니다. 요소가 한 개 이상 존재해야 합니다. size(%d)", preferredFormats.size());

        bool bIsFound = false;
        uint32_t surfaceFormatCount = 0;
        VkResult result = vkGetPhysicalDeviceSurfaceFormats2KHR(sPhysicalDevice, &deviceSurfaceInfo, &surfaceFormatCount, nullptr);
        if (result != VK_SUCCESS)
        {
            ASSERT(false, "SurfaceFormats2 쿼리 실패 resultCode(%d)", result);
            return bIsFound;
        }

        VkSurfaceFormat2KHR surfaceFormat{};
        surfaceFormat.sType = VK_STRUCTURE_TYPE_SURFACE_FORMAT_2_KHR;
        std::vector<VkSurfaceFormat2KHR> surfaceFormats(surfaceFormatCount, surfaceFormat);
        result = vkGetPhysicalDeviceSurfaceFormats2KHR(sPhysicalDevice, &deviceSurfaceInfo, &surfaceFormatCount, surfaceFormats.data());
        if (result != VK_SUCCESS)
        {
            ASSERT(false, "SurfaceFormats2 구성 실패 resultCode(%d)", result);
            return bIsFound;
        }

        for(const auto& preferred : preferredFormats)
        {
            for (const auto& format : surfaceFormats)
            {
                // MEMO: preferred format
                if (format.surfaceFormat.format == preferred.format && format.surfaceFormat.colorSpace == preferred.colorSpace)
                {
                    outFormat.format = format.surfaceFormat.format;
                    outFormat.colorSpace = format.surfaceFormat.colorSpace;
                    bIsFound = true;
                    goto FORMAT_FOUND;
                }
            }
        }

        ASSERT(bIsFound, "적절한 swapchain format을 찾지 못했습니다. 다른 포멧을 시도하세요.");
        FORMAT_FOUND:
        return bIsFound;
    }

    void VkHelper::GetSurfaceCapabilities(VkSurfaceKHR surface, VkSurfaceCapabilitiesKHR& outSurfaceCapabilities)
    {
        ASSERT(sPhysicalDevice, "sPhysicalDevice 이 세팅되지 않았습니다.");
        ASSERT(surface, "유효하지 않은 surface가 전달되었습니다. nullptr이 아니어야 합니다. surface(%p)", surface);

        VkSurfaceCapabilities2KHR surfaceCapabilities{};
        surfaceCapabilities.sType = VK_STRUCTURE_TYPE_SURFACE_CAPABILITIES_2_KHR;

        VkPhysicalDeviceSurfaceInfo2KHR deviceSurfaceInfo{};
        deviceSurfaceInfo.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_SURFACE_INFO_2_KHR;
        deviceSurfaceInfo.surface = surface;

        const VkResult result = vkGetPhysicalDeviceSurfaceCapabilities2KHR(sPhysicalDevice, &deviceSurfaceInfo, &surfaceCapabilities);
        ASSERT(result == VK_SUCCESS, "SurfaceCapabilities2 쿼리 실패 resultCode(%d)", result);

        (void)memcpy(&outSurfaceCapabilities, &surfaceCapabilities.surfaceCapabilities, sizeof(VkSurfaceCapabilitiesKHR));
    }

    uint32_t VkHelper::AlignedSize(uint32_t value, uint32_t alignment)
    {
        return ((((value) + (alignment) - 1) / (alignment)) * (alignment));
    }

    void VkHelper::SetApiVersion(uint32_t apiVersion)
    {
        sApiVersion = apiVersion;
    }

    void VkHelper::SetMaxFrameInFlightCount(uint32_t maxInFlightCount)
    {
        sMaxFrameInFlightCount = maxInFlightCount;
    }

    void VkHelper::SetQueueFamilyIndices(uint32_t graphics, uint32_t transfer)
    {
        sGraphicsQueueFamilyIndex = graphics;
        sTransferQueueFamilyIndex = transfer;
    }

    void VkHelper::SetPhysicalDevice(VkPhysicalDevice physicalDevice)
    {
        sPhysicalDevice = physicalDevice;
    }

    void VkHelper::SetPhysicalDeviceMemoryProperties(const VkPhysicalDeviceMemoryProperties& properties)
    {
        sDeviceMemoryProperties = properties;
    }

    void VkHelper::SetSupportStagingUpload(bool bEnable)
    {
        sbSupportStagingUpload = bEnable;
    }

    void VkHelper::SetSwapchainImageFormat(VkFormat format)
    {
        sSwapchainImageFormat = format;
    }

    void VkHelper::SetDepthStencilImageFormat(VkFormat format)
    {
        sDepthStencilImageFormat = format;
    }

    void VkHelper::SetShadowImageFormat(VkFormat format)
    {
        sShadowImageFormat = format;
    }

    uint32_t VkHelper::GetApiVersion()
    {
        return sApiVersion;
    }

    uint32_t VkHelper::GetMaxFrameInFlightCount()
    {
        return sMaxFrameInFlightCount;
    }

    uint32_t VkHelper::GetGraphicsQueueFamilyIndex()
    {
        return sGraphicsQueueFamilyIndex;
    }

    uint32_t VkHelper::GetTransferQueueFamilyIndex()
    {
        return sTransferQueueFamilyIndex;
    }

    VkFormat VkHelper::GetSwapchainImageFormat()
    {
        return sSwapchainImageFormat;
    }

    VkFormat VkHelper::GetDepthStencilImageFormat()
    {
        return sDepthStencilImageFormat;
    }

    VkFormat VkHelper::GetShadowImageFormat()
    {
        return sShadowImageFormat;
    }

    bool VkHelper::IsSupportStagingUpload()
    {
        return sbSupportStagingUpload;
    }
}
