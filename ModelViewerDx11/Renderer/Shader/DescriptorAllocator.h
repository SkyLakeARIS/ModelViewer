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

        DescriptorAllocator(const VkDevice& device);
        ~DescriptorAllocator();

        bool AllocatePool(eLayoutType layoutType);
        bool AllocateSet(eLayoutType layoutType, DescriptorSet** outDescriptorSet);
        void ReleaseSet(const DescriptorSet* const descriptorSet);
    private:
        static constexpr uint16_t sMaxDescriptorCount = 64;
        static constexpr uint16_t sMaxDescriptorSetCount = 32;
    private:
        VkDevice mDevice;
        // TODO: 이 풀이 얼마만큼 할당되었는지도 알려줘야 함. 그래야 중간중간 Set이 반납되었을 때 재활용해 준다거나 해줄 수 있음.
        std::unordered_map<eLayoutType, std::vector<PoolInfo>> mDescriptorPools;
        std::unordered_map<eLayoutType, uint16_t> mNowPoolIndices;

        //// MEMO: 할당된 DescriptorSet 관리
        //std::unordered_map<eLayoutType, std::vector<DescriptorSet*>> mDescriptorSetPools;
        //std::unordered_map<eLayoutType, std::vector<DescriptorSet*>> mRecycleSetPool;
    };

}
