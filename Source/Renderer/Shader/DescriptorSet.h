#pragma once
#include "DescriptorLayout.h"
#include "../GfxPrerequisites.h"
#include "../../Util/Type.h"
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
        void MarkUpdateBinding(Buffer* const buffer, uint32_t inFlightIndex);
        void UpdateSetBindings(uint32_t inFlightIndex) const;
        void SetOwnerObjectId(HashId64 ownerObjectId);
        void SetUniformDataRanges(const std::vector<BufferRange>& bufferRanges);
        void ClearUniformDataRanges();
        BufferRange GetUniformRange(uint32_t inFlightIndex) const;
        HashId64 GetOwnerObjectID() const;
        VkDescriptorSet GetDescriptorSet(uint32_t inFlightIndex) const;
        eLayoutType GetLayoutType() const;
        uint16_t GetSetIndex() const;
        uint16_t GetOwnerPoolIndex() const;
    private:
        VkDevice mDevice;
        VmaAllocator mVmaAllocator;
        std::vector<VkDescriptorSet> mDescriptorSets;
        OwnerPoolInfo mOwnerInfo;
        HashId64 mOwnerObjectId;
        std::vector<BufferRange> mUniformDataRanges;
        DescriptorWriteInfo mBufferWriteInfo;
        std::vector<Buffer*> mOwnerBuffers;
        bool* mbNeedUpdateBindings;
    };
}

