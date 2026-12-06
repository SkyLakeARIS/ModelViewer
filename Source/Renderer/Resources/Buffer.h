#pragma once
#include "VertexType.h"
#include "../GfxPrerequisites.h"
#include "../../Util/Type.h"

namespace renderer
{
    class Buffer
    {
    public:
        enum class eBufferType
        {
            Vertex,
            Index,
            Uniform,
            Integrate,
            Staging,
            BufferTypeCount
        };
    private:
        struct BufferData
        {
            BufferRange Range;
            uint32_t RefCount;
        };
    public:
        Buffer(const VkDevice& device, VmaAllocator vmaAllocator);
        ~Buffer();

        bool Create(uint32_t requestSizeInBytes, eBufferType type, uint32_t memProperties, uint32_t queueFamilyIndex);
        void Release();
        void AddData(const void* const pData, uint32_t count, uint32_t elementSize, HashID hash, BufferRange& outRange);
        void AddDataOffset(const void* const pData, uint32_t count, uint32_t elementSize, uint32_t offset);
        void RemoveData(HashID hash);

        void GetOldBuffers(std::vector<std::pair<VkBuffer, VmaAllocation>>& pendingBuffers);
        VkBuffer GetBuffer() const;
    private:
        bool createBuffer(uint32_t allocSize, eBufferType type, uint32_t memProperties, uint32_t queueFamilyIndex, VkBuffer& outBuffer, VmaAllocation& outVmaAllocation) const;
        void resize(uint32_t allocSize);
    private:
        VkDevice mDevice;
        VmaAllocator mVmaAllocator;
        VkBuffer mBuffer;
        VmaAllocation mVmaAllocation;
        uint32_t mAllocationSize;
        uint32_t mCursor;
        std::unordered_map<HashID, BufferData> mSubResources;
        std::vector<BufferRange> mFreeSubResources;
        eBufferType mType;
        uint32_t mQueueFamilyIndex;
        uint32_t mMemoryProperties;
        std::vector<std::pair<VkBuffer, VmaAllocation>> mOldBuffers;
    };
}
