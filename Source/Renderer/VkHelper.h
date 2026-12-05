#pragma once
#include "GfxPrerequisites.h"

namespace renderer
{
    class VkHelper final
    {
    public:
        static VkFormat GetSupportImageFormat(const std::vector<VkFormat>& candidates, VkImageTiling tiling, VkFormatFeatureFlags featureFlags);
        static bool GetSupportSwapchainFormats(const VkPhysicalDeviceSurfaceInfo2KHR& deviceSurfaceInfo, const std::vector<VkSurfaceFormatKHR>& preferredFormats, VkSurfaceFormatKHR& outFormat);
        static void GetSurfaceCapabilities(VkSurfaceKHR surface, VkSurfaceCapabilitiesKHR& outSurfaceCapabilities);
        static uint32_t AlignedSize(uint32_t value, uint32_t alignment);

        static void SetApiVersion(uint32_t apiVersion);
        static void SetMaxFrameInFlightCount(uint32_t maxInFlightCount);
        static void SetQueueFamilyIndices(uint32_t graphics, uint32_t transfer);
        static void SetPhysicalDevice(VkPhysicalDevice physicalDevice);
        static void SetPhysicalDeviceMemoryProperties(const VkPhysicalDeviceMemoryProperties& properties);
        static void SetSupportStagingUpload(bool bEnable);
        static void SetSwapchainImageFormat(VkFormat format);
        static void SetDepthStencilImageFormat(VkFormat format);
        static void SetShadowImageFormat(VkFormat format);

        static uint32_t GetApiVersion();
        static uint32_t GetMaxFrameInFlightCount();
        static uint32_t GetGraphicsQueueFamilyIndex();
        static uint32_t GetTransferQueueFamilyIndex();
        static VkFormat GetSwapchainImageFormat();
        static VkFormat GetDepthStencilImageFormat();
        static VkFormat GetShadowImageFormat();

        static bool IsSupportStagingUpload();
    private:
        VkHelper() = default;
        ~VkHelper() = default;
    private:
        static uint32_t sApiVersion;
        static uint32_t sMaxFrameInFlightCount;
        static uint32_t sGraphicsQueueFamilyIndex;
        static uint32_t sTransferQueueFamilyIndex;
        static VkPhysicalDeviceMemoryProperties sDeviceMemoryProperties;
        static bool sbSupportStagingUpload;
        static VkPhysicalDevice sPhysicalDevice;
        static VkFormat sSwapchainImageFormat;
        static VkFormat sDepthStencilImageFormat;
        static VkFormat sShadowImageFormat;
    };
}
