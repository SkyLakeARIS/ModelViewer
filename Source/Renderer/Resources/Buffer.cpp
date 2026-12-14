#include <algorithm>
#include <stack>
#include "Buffer.h"
#include "VertexType.h"
#include "../Uploader.h"
#include "../VkHelper.h"
#include "../../Util/Macro.h"
#include "../Shader/DescriptorSet.h"

namespace renderer
{
    bool CompareBufferDataIncrByIndex(const BufferRange& first, const BufferRange& second)
    {
        return first.StartIndex < second.StartIndex;
    }

    RefreshBufferListener::RefreshBufferListener(DescriptorSet* const descriptorSet, uint32_t inFlightIndex)
        : mDescriptorSet(descriptorSet)
        , mInFlightIndex(inFlightIndex)
    {
    }

    RefreshBufferListener::~RefreshBufferListener()
    {
        mDescriptorSet = nullptr;
        mInFlightIndex = 0;
    }

    void RefreshBufferListener::OnUpdateBufferBinding(Buffer* const buffer) const
    {
        mDescriptorSet->MarkUpdateBinding(buffer, mInFlightIndex);
    }

    Buffer::Buffer(const VkDevice& device, VmaAllocator vmaAllocator)
        : mDevice(device)
        , mVmaAllocator(vmaAllocator)
        , mBuffer(nullptr)
        , mVmaAllocation(nullptr)
        , mAllocationSize(0)
        , mCursor(0)
        , mType()
        , mQueueFamilyIndex(0)
        , mMemoryProperties(0)
    {
    }

    Buffer::~Buffer()
    {
        mFreeSubResources.clear();
        std::vector<BufferRange>().swap(mFreeSubResources);
        for(const auto& subResource : mSubResources)
        {
            ASSERT(subResource.second.RefCount == 0, "깔끔하게 제거되지 않은 BufferData가 존재합니다. hash(%u), ref(%u)", subResource.first, subResource.second.RefCount);
        }
        mSubResources.clear();

        for (const auto& uniformSubResource : mUniformSubResources)
        {
            ASSERT(mUniformSubResources.empty(), "uniform 데이터가 깔끔하게 제거된 것 같지 않습니다. ownerObjectId(%u)", uniformSubResource.first);
        }
        mUniformSubResources.clear();

        for (auto& listener : mDescriptorSetListeners)
        {
            ASSERT(false, "깔끔하게 제거되지 않은 DescriptorSet 리스너가 존재합니다. ownerObjectId(%llu)", listener.first);
            delete listener.second;
            listener.second = nullptr;
        }
        mDescriptorSetListeners.clear();

        ASSERT(mOldBuffers.empty(), "깔끔하게 제거되지 않은 OldBufferData가 존재합니다. bufferType(%u), remain(%u)", static_cast<EnumInt>(mType), mOldBuffers.size());
        vmaDestroyBuffer(mVmaAllocator, mBuffer, mVmaAllocation);
        mVmaAllocation = nullptr;
        mBuffer = nullptr;
        mVmaAllocator = nullptr;
        mDevice = nullptr;
    }

    bool Buffer::Create(uint32_t requestSizeInBytes, eBufferType type, uint32_t memProperties, uint32_t queueFamilyIndex)
    {
        if(createBuffer(requestSizeInBytes, type, memProperties, queueFamilyIndex, mBuffer, mVmaAllocation) == false)
        {
            return false;
        }

        mAllocationSize = requestSizeInBytes;
        mMemoryProperties = memProperties;
        mType = type;
        mQueueFamilyIndex = queueFamilyIndex;
        return true;
    }

    void Buffer::Release()
    {
        // MEMO: Pooling 시에 활용할 리셋 함수
    }

    void Buffer::AddMeshData(const void* const pVtxData, uint32_t vtxCount, uint32_t vtxElementSize, const void* const pIdxData, uint32_t idxCount, uint32_t idxElementSize, HashID hash, BufferRange& outVtxRange, BufferRange& outIdxRange)
    {
        const auto& subResourceIt = mSubResources.find(hash);
        if (subResourceIt == mSubResources.end())
        {
            BufferRange vertexRange{};
            BufferRange indexRange{};
            if (pVtxData)
            {
                addData(pVtxData, vtxCount, vtxElementSize, hash, vertexRange);
            }

            if (pIdxData)
            {
                addData(pIdxData, idxCount, idxElementSize, hash, indexRange);
            }

            BufferData bufferData{};
            bufferData.VertexRange = vertexRange;
            bufferData.IndexRange = indexRange;
            bufferData.ElementSize = (vtxElementSize) << 16 | (idxElementSize);
            bufferData.RefCount = 1;

            mSubResources.insert({ hash, std::move(bufferData) });

            outVtxRange = BufferRange{ vertexRange.StartIndex / vtxElementSize, vtxCount };
            outIdxRange = BufferRange{ indexRange.StartIndex / idxElementSize, idxCount };

        }
        else
        {
            const uint32_t vertexElementSize = subResourceIt->second.ElementSize >> 16;
            const uint32_t indexElementSize = subResourceIt->second.ElementSize & 0x0000ffff;
            outVtxRange = BufferRange{ subResourceIt->second.VertexRange.StartIndex / vertexElementSize, subResourceIt->second.VertexRange.Count / vertexElementSize };
            outIdxRange = BufferRange{ subResourceIt->second.IndexRange.StartIndex / indexElementSize, subResourceIt->second.IndexRange.Count / indexElementSize };
            ++subResourceIt->second.RefCount;
        }
    }

    void Buffer::AddUniformData(const void* const pData, uint32_t count, uint32_t elementSize, HashId64 objectId, BufferRange& outRange)
    {
        ASSERT(objectId > 0, "유효하지 않은 objectId 입니다. objectId(%llu)", objectId);

        if(mUniformSubResources.find(objectId) == mUniformSubResources.end())
        {
            const VkBuffer resizeChecker = mBuffer;
            addData(pData, count, elementSize, objectId, outRange);

            if(resizeChecker != mBuffer)
            {
                for (auto& listener : mDescriptorSetListeners)
                {
                    listener.second->OnUpdateBufferBinding(this);
                }
            }

            mUniformSubResources.insert(std::make_pair(objectId, outRange));
        }
        else
        {
            ASSERT(false, "중복 할당이 감지되었습니다. objectId(%llu)", objectId);
        }
    }

    void Buffer::AddDescriptorSetListener(HashId64 objectId, RefreshBufferListener* const listener)
    {
        const auto& listenerIt = mDescriptorSetListeners.find(objectId);
        if(listenerIt == mDescriptorSetListeners.end())
        {
            mDescriptorSetListeners.insert({ objectId, listener});
        }
        else
        {
            ASSERT(false, "리스너 중복 할당이 감지되었습니다. objectId(%llu)", objectId);
        }
    }

    void Buffer::AddDataOffset(const void* const pData, uint32_t count, uint32_t elementSize, uint32_t offset)
    {
        const uint32_t vertexSizeInBytes = count * elementSize;
        mCursor = offset;
        mCursor = VkHelper::AlignedSize(mCursor, elementSize);

        Uploader::UploadBuffer(pData, vertexSizeInBytes, offset, mMemoryProperties, mVmaAllocation, mBuffer);
    }

    void Buffer::WriteData(const void* const pData, uint32_t count, uint32_t elementSize, uint32_t offset) const
    {
        Uploader::UploadBuffer(pData, count * elementSize, offset, mMemoryProperties, mVmaAllocation, mBuffer);
    }

    void Buffer::RemoveData(HashId64 hash, eDataType dataType)
    {
        ASSERT(dataType != eDataType::TypeCount, "올바르지 않은 dataType입니다. Type(%d)", static_cast<EnumInt>(dataType));
        if (dataType == eDataType::Mesh)
        {
            const auto& subResourceIt = mSubResources.find(static_cast<HashID>(hash));
            ASSERT(subResourceIt != mSubResources.end(), "존재하지 않는 데이터(BufferData)를 제거하려고 합니다. hash(%u)", static_cast<HashID>(hash));
            --subResourceIt->second.RefCount;
            if (subResourceIt->second.RefCount > 0)
            {
                return;
            }

            const BufferRange freeVertexData = subResourceIt->second.VertexRange;
            const BufferRange freeIndexData = subResourceIt->second.IndexRange;
            mSubResources.erase(subResourceIt);

            // MEMO: vertex 데이터를 먼저 넣으므로 제거할 떄는 반대로 체크
            if ((freeIndexData.StartIndex + freeIndexData.Count) == mCursor)
            {
                mCursor = freeIndexData.StartIndex;
            }
            else
            {
                mFreeSubResources.push_back(freeIndexData);
            }

            if ((freeVertexData.StartIndex + freeVertexData.Count) == mCursor)
            {
                mCursor = freeVertexData.StartIndex;
            }
            else
            {
                mFreeSubResources.push_back(freeVertexData);
            }
        }
        else
        {
            const auto& uniformSubResourceIt = mUniformSubResources.find(hash);
            ASSERT(uniformSubResourceIt != mUniformSubResources.end(), "존재하지 않는 데이터(UniformData)를 제거하려고 합니다. OwnerObjectId(%llu)", hash);

            const BufferRange freeUniformData = uniformSubResourceIt->second;

            const auto& listenerIt = mDescriptorSetListeners.find(hash);
            if (listenerIt != mDescriptorSetListeners.end())
            {
                delete listenerIt->second;
                listenerIt->second = nullptr;
                mDescriptorSetListeners.erase(listenerIt);
            }

            mUniformSubResources.erase(uniformSubResourceIt);

            if ((freeUniformData.StartIndex + freeUniformData.Count) == mCursor)
            {
                mCursor = freeUniformData.StartIndex;
            }
            else
            {
                mFreeSubResources.push_back(freeUniformData);
            }
        }

        if (mFreeSubResources.size() >= 2)
        {
            std::sort(mFreeSubResources.begin(), mFreeSubResources.end(), CompareBufferDataIncrByIndex);
            // MEMO: 순방향 제거하면 잘못된 인덱스 참조하는 문제를 해결
            std::stack<int32_t> removeIndices;
            int32_t pivot = 0;
            int32_t cursor = 1;
            while (cursor < static_cast<int32_t>(mFreeSubResources.size()))
            {
                if ((mFreeSubResources[pivot].StartIndex + mFreeSubResources[pivot].Count) == mFreeSubResources[cursor].StartIndex)
                {
                    mFreeSubResources[pivot].Count += mFreeSubResources[cursor].Count;
                    removeIndices.push(cursor);
                }
                else
                {
                    pivot = cursor;
                }
                ++cursor;
            }
            // MEMO: 병합이 끝나고 필요 없어진 요소들 제거
            while (removeIndices.empty() == false)
            {
                const int32_t removeIndex = removeIndices.top();
                removeIndices.pop();

                mFreeSubResources[removeIndex] = mFreeSubResources.back();
                mFreeSubResources.pop_back();
            }
        }
    }

    void Buffer::GetOldBuffers(std::vector<std::pair<VkBuffer, VmaAllocation>>& pendingBuffers)
    {
        pendingBuffers.insert(pendingBuffers.end(), mOldBuffers.begin(), mOldBuffers.end());
        mOldBuffers.clear();
    }

    VkBuffer Buffer::GetBuffer() const
    {
        return mBuffer;
    }

    void Buffer::addData(const void* const pData, uint32_t count, uint32_t elementSize, HashID hash, BufferRange& outRange)
    {
        const uint32_t vertexSizeInBytes = count * elementSize;
        // 재활용
        uint32_t writeCursor = VkHelper::AlignedSize(mCursor, elementSize);
        uint32_t minRemainSpace = UINT32_MAX;
        auto bestFitSpaceIt = mFreeSubResources.end();
        for (auto rangeIt = mFreeSubResources.begin(); rangeIt != mFreeSubResources.end(); ++rangeIt)
        {
            const uint32_t startIndexAligned = VkHelper::AlignedSize(rangeIt->StartIndex, elementSize);
            const int32_t remainSpace = (static_cast<int32_t>(rangeIt->Count) - static_cast<int32_t>(startIndexAligned - rangeIt->StartIndex)) - static_cast<int32_t>(vertexSizeInBytes);
            if (remainSpace >= 0)
            {
                // MEMO: save best-fit.
                if (remainSpace < minRemainSpace)
                {
                    writeCursor = startIndexAligned;
                    minRemainSpace = remainSpace;
                    bestFitSpaceIt = rangeIt;
                }
            }
        }

        // MEMO: 병합 시 연속성 보장을 위해 Alignment하며 생긴 자그만 블록도 처리
        BufferRange remain{ mCursor, writeCursor - mCursor };
        // MEMO: bestFitSpaceIt 무효화 회피
        const bool bIsFoundBestFit = bestFitSpaceIt != mFreeSubResources.end();
        if (bIsFoundBestFit)
        {
            remain.StartIndex = bestFitSpaceIt->StartIndex;
            remain.Count = writeCursor - bestFitSpaceIt->StartIndex;

            if (minRemainSpace == 0)
            {
                // MEMO: 딱맞는 공간이므로 제거
                *bestFitSpaceIt = mFreeSubResources.back();
                mFreeSubResources.pop_back();
            }
            else
            {
                // MEMO: 재활용하고 남은 공간은 또 재활용을 하기 위함.
                bestFitSpaceIt->StartIndex = writeCursor + vertexSizeInBytes;
                bestFitSpaceIt->Count = minRemainSpace;
            }
        }

        if (remain.Count > 0)
        {
            mFreeSubResources.push_back(remain);
        }

        if (writeCursor + vertexSizeInBytes > mAllocationSize)
        {
            const uint32_t allocSize = (mAllocationSize * 2 < writeCursor + vertexSizeInBytes) ? (writeCursor + vertexSizeInBytes) * 2 : mAllocationSize * 2;
            resize(allocSize);
        }

        if(pData)
        {
            Uploader::UploadBuffer(pData, vertexSizeInBytes, writeCursor, mMemoryProperties, mVmaAllocation, mBuffer);
        }

        if (!bIsFoundBestFit)
        {
            mCursor = writeCursor + vertexSizeInBytes;
        }

        outRange = BufferRange{ writeCursor, vertexSizeInBytes };
    }

    bool Buffer::createBuffer(uint32_t allocSize, eBufferType type, uint32_t memProperties, uint32_t queueFamilyIndex, VkBuffer& outBuffer, VmaAllocation& outVmaAllocation) const
    {
        constexpr VkBufferUsageFlags BUFFER_USAGE_FLAG[] =
        {
            VK_BUFFER_USAGE_VERTEX_BUFFER_BIT,
            VK_BUFFER_USAGE_INDEX_BUFFER_BIT,
            VK_BUFFER_USAGE_UNIFORM_BUFFER_BIT | (VK_BUFFER_USAGE_TRANSFER_SRC_BIT | VK_BUFFER_USAGE_TRANSFER_DST_BIT),
            (VK_BUFFER_USAGE_VERTEX_BUFFER_BIT | VK_BUFFER_USAGE_INDEX_BUFFER_BIT),
            VK_BUFFER_USAGE_TRANSFER_SRC_BIT,
        };

        constexpr VmaAllocationCreateFlags ALLOCATION_CREATE_FLAGS[] =
        {
            VMA_ALLOCATION_CREATE_MAPPED_BIT | VMA_ALLOCATION_CREATE_HOST_ACCESS_SEQUENTIAL_WRITE_BIT,
            VMA_ALLOCATION_CREATE_MAPPED_BIT | VMA_ALLOCATION_CREATE_HOST_ACCESS_SEQUENTIAL_WRITE_BIT,
            VMA_ALLOCATION_CREATE_MAPPED_BIT | VMA_ALLOCATION_CREATE_HOST_ACCESS_SEQUENTIAL_WRITE_BIT,
            {},
            VMA_ALLOCATION_CREATE_MAPPED_BIT | VMA_ALLOCATION_CREATE_HOST_ACCESS_SEQUENTIAL_WRITE_BIT,
        };
        static_assert(std::size(BUFFER_USAGE_FLAG) == static_cast<EnumInt>(eBufferType::BufferTypeCount), "BUFFER_USAGE_FLAG 요소 수와 eBufferType열거형 수가 맞아야 합니다.");
        VkBufferCreateInfo createInfo{};
        createInfo.sType = VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO;
        createInfo.size = allocSize;
        createInfo.pQueueFamilyIndices = &queueFamilyIndex;
        createInfo.queueFamilyIndexCount = 1;
        createInfo.sharingMode = VK_SHARING_MODE_EXCLUSIVE;
        createInfo.usage = BUFFER_USAGE_FLAG[static_cast<EnumInt>(type)];
        const bool bIsSupportStagingUpload = VkHelper::IsSupportStagingUpload();
        if ((memProperties & VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT) && bIsSupportStagingUpload)
        {
            createInfo.usage |= (VK_BUFFER_USAGE_TRANSFER_SRC_BIT | VK_BUFFER_USAGE_TRANSFER_DST_BIT);
        }

        if (bIsSupportStagingUpload == false && (memProperties & VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT))
        {
            ASSERT(false, "staging 이 필요하지 않은 GPU일 수 있습니다.");
        }

        VmaAllocationCreateInfo allocationCreateInfo = {};
        allocationCreateInfo.usage = VMA_MEMORY_USAGE_AUTO;
        if ((memProperties & VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT) && bIsSupportStagingUpload)
        {
            allocationCreateInfo.flags = {};
        }
        else
        {
            allocationCreateInfo.requiredFlags = VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT;
            allocationCreateInfo.preferredFlags = VK_MEMORY_PROPERTY_HOST_COHERENT_BIT;
            allocationCreateInfo.flags = ALLOCATION_CREATE_FLAGS[static_cast<EnumInt>(type)];
        }
        const VkResult result = vmaCreateBuffer(mVmaAllocator, &createInfo, &allocationCreateInfo, &outBuffer, &outVmaAllocation, nullptr);
        if (result != VK_SUCCESS)
        {
            ASSERT(false, "Buffer 메모리 할당 실패. result(%d) size(%u), memProperties(%u), VmaFlags(%u), VmaRequiredFlags(%u), VmaPreferredFlags(%u)", result, allocSize, memProperties, allocationCreateInfo.flags, allocationCreateInfo.requiredFlags, allocationCreateInfo.preferredFlags);
            return false;
        }

        return true;
    }

    void Buffer::resize(uint32_t allocSize)
    {
        VkBuffer newBuffer = nullptr;
        VmaAllocation newVmaAllocation = nullptr;
        if (createBuffer(allocSize, mType, mMemoryProperties, mQueueFamilyIndex, newBuffer, newVmaAllocation) == false)
        {
            ASSERT(false, "메모리 확장 과정 중 실패가 발생했습니다. oldAllocSize(%u), triedAllocSizeBuffer(%u)", mAllocationSize, allocSize);
            return;
        }

        Uploader::CopyBufferToBuffer(mBuffer, newBuffer, mAllocationSize);

        mOldBuffers.push_back(std::make_pair(mBuffer, mVmaAllocation));
        mBuffer = newBuffer;
        mVmaAllocation = newVmaAllocation;
        mAllocationSize = allocSize;
    }
}
