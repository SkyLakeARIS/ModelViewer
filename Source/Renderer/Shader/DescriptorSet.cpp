#include "DescriptorSet.h"
#include "DescriptorLayout.h"
#include "../VkHelper.h"
#include "../../Util/Macro.h"
#include "../Resources/Buffer.h"
#include "../Resources/Sampler.h"

namespace renderer
{
    DescriptorSet::DescriptorSet(const VkDevice& device, VmaAllocator vmaAllocator, const std::vector<VkDescriptorSet>& descriptorSets, const OwnerPoolInfo& ownerInfo)
        : mDevice(device)
        , mVmaAllocator(vmaAllocator)
        , mDescriptorSets(descriptorSets)
        , mOwnerInfo(ownerInfo)
        , mOwnerObjectId(0)
        , mBufferWriteInfo()
        , mbNeedUpdateBindings(nullptr)
    {
        const uint32_t maxFrameInFlightCount = VkHelper::GetMaxFrameInFlightCount();
        mbNeedUpdateBindings = new bool[maxFrameInFlightCount];
        for (uint32_t inFlightIndex = 0; inFlightIndex < maxFrameInFlightCount; ++inFlightIndex)
        {
            mbNeedUpdateBindings[inFlightIndex] = false;
        }
        mOwnerBuffers.resize(maxFrameInFlightCount, nullptr);
    }

    DescriptorSet::~DescriptorSet()
    {
        mUniformDataRanges.clear();
        std::vector<BufferRange>().swap(mUniformDataRanges);

        delete[] mbNeedUpdateBindings;
        mbNeedUpdateBindings = nullptr;
        mBufferWriteInfo = {};
        mOwnerBuffers.clear();
        std::vector<Buffer*>().swap(mOwnerBuffers);
        mVmaAllocator = nullptr;
        mDevice = nullptr;
    }

    void DescriptorSet::UpdateDescriptorSet(const std::vector<DescriptorWriteInfo>& writeInfos)
    {
        const uint32_t inFlightCount = VkHelper::GetMaxFrameInFlightCount();
        for(uint32_t inFlightIndex = 0; inFlightIndex < inFlightCount; ++inFlightIndex)
        {
            UpdateDescriptorSet(writeInfos, inFlightIndex);
        }
    }

    void DescriptorSet::UpdateDescriptorSet(const std::vector<DescriptorWriteInfo>& writeInfos, uint32_t inFlightIndex)
    {
        ASSERT(inFlightIndex < mDescriptorSets.size(), "inFlightIndex가 범위를 벗어났습니다. inFlightIndex(%u), descriptorSetCount(%u)", inFlightIndex, static_cast<uint32_t>(mDescriptorSets.size()));
        ASSERT(writeInfos.empty() == false, "비어있는 배열이 전달되었습니다. 의도한지 체크하세요. layoutType(%u)", mOwnerInfo.LayoutType);
        const std::vector<DescriptorInfo>& descriptorInfos = DescriptorLayout::GetDescriptorInfos(mOwnerInfo.LayoutType);
        ASSERT(writeInfos.size() == descriptorInfos.size(), "writeInfos 개수가 레이아웃과 다릅니다. layoutType(%d), writeInfoCount(%d), layoutCount(%d)", static_cast<EnumInt>(mOwnerInfo.LayoutType), writeInfos.size(), descriptorInfos.size());

        std::vector<VkDescriptorImageInfo> imageInfos;
        std::vector<VkDescriptorBufferInfo> bufferInfos;
        std::vector<VkWriteDescriptorSet> writeDescriptorSets;
        imageInfos.reserve(writeInfos.size());
        bufferInfos.reserve(writeInfos.size());
        writeDescriptorSets.reserve(writeInfos.size());

        for(const auto& writeInfo : writeInfos)
        {
            ASSERT(writeInfo.Descriptor.Count == 1, "배열 바인딩은 아직 지원하지 않습니다. (Count > 1) binding(%d), count(%d)", writeInfo.Descriptor.Binding, writeInfo.Descriptor.Count);

            if(writeInfo.bTexture && writeInfo.ImageView == nullptr)
            {
                continue;
            }

            VkWriteDescriptorSet writeDescriptorSet{};
            writeDescriptorSet.sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET;
            writeDescriptorSet.dstSet = mDescriptorSets[inFlightIndex];
            writeDescriptorSet.dstBinding = writeInfo.Descriptor.Binding;
            writeDescriptorSet.dstArrayElement = 0;
            writeDescriptorSet.descriptorCount = writeInfo.Descriptor.Count;
            writeDescriptorSet.descriptorType = writeInfo.Descriptor.Type;

            switch (writeInfo.Descriptor.Type)
            {
            case VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE:
            {
                imageInfos.push_back({nullptr, writeInfo.ImageView, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL});
                writeDescriptorSet.pImageInfo = &imageInfos.back();
                break;
            }
            case VK_DESCRIPTOR_TYPE_SAMPLER:
            {
                ASSERT(writeInfo.Sampler != nullptr, "Sampler 정보가 세팅되지 않았습니다. binding(%d)", writeInfo.Descriptor.Binding);
                imageInfos.push_back({writeInfo.Sampler->GetSampler(), nullptr, VK_IMAGE_LAYOUT_UNDEFINED});
                writeDescriptorSet.pImageInfo = &imageInfos.back();
                break;
            }
            case VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER:
            {
                if(writeInfo.Buffer != nullptr)
                {
                    bufferInfos.push_back({ writeInfo.Buffer->GetBuffer(), writeInfo.Offset, writeInfo.Range });
                    writeDescriptorSet.pBufferInfo = &bufferInfos.back();
                    mBufferWriteInfo = writeInfo;
                    mOwnerBuffers[inFlightIndex] = writeInfo.Buffer;
                }
                break;
            }
            default:
            {
                ASSERT(false, "처리되지 않은 DescriptorType이 전달되었습니다. type(%d)", writeInfo.Descriptor.Type);
                continue;
            }
            }

            writeDescriptorSets.push_back(writeDescriptorSet);
        }

        vkUpdateDescriptorSets(mDevice, writeDescriptorSets.size(), writeDescriptorSets.data(), 0, nullptr);
    }

    void DescriptorSet::MarkUpdateBinding(Buffer* const buffer, uint32_t inFlightIndex)
    {
        ASSERT(inFlightIndex < mOwnerBuffers.size(), "inFlightIndex가 범위를 벗어났습니다. inFlightIndex(%u), ownerBufferCount(%u)", inFlightIndex, static_cast<uint32_t>(mOwnerBuffers.size()));
        mOwnerBuffers[inFlightIndex] = buffer;
        mbNeedUpdateBindings[inFlightIndex] = true;
    }

    void DescriptorSet::UpdateSetBindings(uint32_t inFlightIndex) const
    {
        if(!mbNeedUpdateBindings[inFlightIndex])
        {
            return;
        }

        const VkDescriptorBufferInfo descriptorBufferInfo{ mOwnerBuffers[inFlightIndex]->GetBuffer(), mUniformDataRanges[inFlightIndex].StartIndex, mUniformDataRanges[inFlightIndex].Count};

        VkWriteDescriptorSet writeDescriptorSet{};
        writeDescriptorSet.sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET;
        writeDescriptorSet.dstSet = mDescriptorSets[inFlightIndex];
        writeDescriptorSet.dstBinding = mBufferWriteInfo.Descriptor.Binding;
        writeDescriptorSet.dstArrayElement = 0;
        writeDescriptorSet.descriptorCount = mBufferWriteInfo.Descriptor.Count;
        writeDescriptorSet.descriptorType = mBufferWriteInfo.Descriptor.Type;
        writeDescriptorSet.pBufferInfo = &descriptorBufferInfo;

        std::vector<VkWriteDescriptorSet> writeDescriptorSets;
        writeDescriptorSets.push_back(writeDescriptorSet);

        vkUpdateDescriptorSets(mDevice, writeDescriptorSets.size(), writeDescriptorSets.data(), 0, nullptr);

        mbNeedUpdateBindings[inFlightIndex] = false;
    }

    void DescriptorSet::SetOwnerObjectId(HashId64 ownerObjectId)
    {
        ASSERT(ownerObjectId > 0, "objectId는 1 이상이어야 합니다. (%llu)", ownerObjectId);
        mOwnerObjectId = ownerObjectId;
    }

    void DescriptorSet::SetUniformDataRanges(const std::vector<BufferRange>& bufferRanges)
    {
        ASSERT(mOwnerObjectId > 0, "objectId가 먼저 세팅되는게 좋습니다. (%llu)", mOwnerObjectId);
        ASSERT(bufferRanges.empty() == false, "비어있는 uniform buffer range 정보를 전달했습니다.");
        ASSERT(mUniformDataRanges.empty(), "uniformBufferRanges가 중복으로 세팅되고 있습니다. BufferRangeSize(%d), ownerObjectId(%llu)", mUniformDataRanges.size(), mOwnerObjectId);
        mUniformDataRanges.insert(mUniformDataRanges.end(), bufferRanges.begin(), bufferRanges.end());
    }

    void DescriptorSet::ClearUniformDataRanges()
    {
        mUniformDataRanges.clear();
    }

    BufferRange DescriptorSet::GetUniformRange(uint32_t inFlightIndex) const
    {
        ASSERT(mUniformDataRanges[inFlightIndex].Count != 0, "uniformDataRange 값이 세팅되지 않은 것 같습니다. ownerObjectId(%llu), startIndex(%u), count(%u)", mOwnerObjectId, mUniformDataRanges[inFlightIndex].StartIndex, mUniformDataRanges[inFlightIndex].Count);
        return mUniformDataRanges[inFlightIndex];
    }

    HashId64 DescriptorSet::GetOwnerObjectID() const
    {
        return mOwnerObjectId;
    }

    VkDescriptorSet DescriptorSet::GetDescriptorSet(uint32_t inFlightIndex) const
    {
        return mDescriptorSets[inFlightIndex];
    }

    eLayoutType DescriptorSet::GetLayoutType() const
    {
        return mOwnerInfo.LayoutType;
    }

    uint16_t DescriptorSet::GetSetIndex() const
    {
        return mOwnerInfo.SetIndex;
    }

    uint16_t DescriptorSet::GetOwnerPoolIndex() const
    {
        return mOwnerInfo.PoolIndex;
    }
}
