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

        bool Create();
        void UpdateDescriptorSet(const std::vector<DescriptorWriteInfo>& writeInfos);
        void UpdateDescriptorSet(const std::vector<DescriptorWriteInfo>& writeInfos, uint32_t inFlightIndex);
        void UpdateUniformData(const void* const pData, uint32_t count, uint32_t elementSize, uint32_t inFlightIndex);
        VkDescriptorSet GetDescriptorSet(uint32_t inFlightIndex) const;
        eLayoutType GetLayoutType() const;
        uint16_t GetSetIndex() const;
        uint16_t GetOwnerPoolIndex() const;
    private:
        VkDevice mDevice;
        VmaAllocator mVmaAllocator;
        std::vector<Buffer*> mBuffers;
        std::vector<VkDescriptorSet> mDescriptorSets;
        OwnerPoolInfo mOwnerInfo;
    };
}

