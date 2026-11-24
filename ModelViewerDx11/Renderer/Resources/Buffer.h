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

        VkBuffer GetBuffer() const;
    private:

        void resize();
    private:
        VkDevice mDevice;
        VmaAllocator mVmaAllocator;
        VkBuffer mBuffer;
        VmaAllocation mVmaAllocation;
        uint32_t mAlignment;
        uint32_t mAllocationSize;
        uint32_t mCursor;
        std::unordered_map<HashID, BufferData> mSubResources;
        std::vector<BufferRange> mFreeSubResources;
        uint32_t mMemoryProperties;
    };
}
