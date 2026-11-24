#pragma once
#include <queue>

#include "../GfxPrerequisites.h"

namespace renderer
{
    enum class eLayoutType : uint8_t;
    class DescriptorSet;

    class DescriptorAllocator
    {
    private:
        struct AllocationInfo
        {
            bool bValid;
            uint16_t PoolIndex;
            uint16_t SetIndex;
            DescriptorSet* DescriptorSet;
        };
        struct PoolInfo
        {
            VkDescriptorPool Pool;
            uint32_t AllocationCount;
            // MEMO: ValidBit로 컨트롤
            std::vector<AllocationInfo> AllocatedSets;
            // MEMO: SetIndex 저장
            std::queue<uint16_t> FreeSets;
        };
    public:

        DescriptorAllocator(const VkDevice& device, VmaAllocator vmaAllocator);
        ~DescriptorAllocator();

        bool AllocatePool(eLayoutType layoutType);
        bool AllocateSet(eLayoutType layoutType, DescriptorSet** outDescriptorSet);
        void ReleaseSet(const DescriptorSet* const descriptorSet);
    private:
        static constexpr uint16_t sMaxDescriptorCount = 64;
        static constexpr uint16_t sMaxDescriptorSetCount = 32;
    private:
        VkDevice mDevice;
        VmaAllocator mVmaAllocator;
        std::unordered_map<eLayoutType, std::vector<PoolInfo>> mDescriptorPools;
        std::unordered_map<eLayoutType, uint16_t> mNowPoolIndices;
    };

}
