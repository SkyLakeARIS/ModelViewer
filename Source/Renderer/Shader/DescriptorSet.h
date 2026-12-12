#pragma once
#include "../GfxPrerequisites.h"
#include "../Resources/VertexType.h"

namespace renderer
{
    struct DescriptorWriteInfo;
    class DescriptorSet;
    enum class eLayoutType : uint8_t;
    class Buffer;

    struct OwnerPoolInfo
    {
        uint16_t PoolIndex;
        uint16_t SetIndex;
        eLayoutType LayoutType;
    };

    struct UniformWriteInfo
    {
        DescriptorSet* TargetSet;
        void* Data;
        BufferRange Range;
    };

    class DescriptorSet
    {
    public:
        DescriptorSet(const VkDevice& device, VmaAllocator vmaAllocator, const std::vector<VkDescriptorSet>& descriptorSets, const OwnerPoolInfo& ownerInfo);
        ~DescriptorSet();

        void UpdateDescriptorSet(const std::vector<DescriptorWriteInfo>& writeInfos);
        void UpdateDescriptorSet(const std::vector<DescriptorWriteInfo>& writeInfos, uint32_t inFlightIndex);
        void SetOwnerObjectId(uint32_t ownerObjectId);
        void SetUniformDataRanges(const std::vector<BufferRange>& bufferRanges);
        void ClearUniformDataRanges();
        BufferRange GetUniformRange(uint32_t inFlightIndex) const;
        uint32_t GetOwnerObjectID() const;
        VkDescriptorSet GetDescriptorSet(uint32_t inFlightIndex) const;
        eLayoutType GetLayoutType() const;
        uint16_t GetSetIndex() const;
        uint16_t GetOwnerPoolIndex() const;
    private:
        VkDevice mDevice;
        VmaAllocator mVmaAllocator;
        std::vector<VkDescriptorSet> mDescriptorSets;
        OwnerPoolInfo mOwnerInfo;
        uint32_t mOwnerObjectId;
        std::vector<BufferRange> mUniformDataRanges;
    };
}

