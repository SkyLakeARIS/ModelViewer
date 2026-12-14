#pragma once
#include "VertexType.h"
#include "../GfxPrerequisites.h"
#include "../../Util/Type.h"

namespace renderer
{
    class Buffer;
    class DescriptorSet;

    class RefreshBufferListener
    {
    public:
        RefreshBufferListener(DescriptorSet* const descriptorSet, uint32_t inFlightIndex);
        ~RefreshBufferListener();

        void OnUpdateBufferBinding(Buffer* const buffer) const;

    private:
        DescriptorSet* mDescriptorSet;
        uint32_t mInFlightIndex;
    };

    class Buffer
    {
    public:
        enum class eDataType : uint8_t
        {
            Mesh,
            Uniform,
            TypeCount
        };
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
            BufferRange VertexRange;
            BufferRange IndexRange;
            // MEMO: 31~16 - VertexElementSize, 15~0 - IndexElementSize
            uint32_t ElementSize;
            uint32_t RefCount;
        };
    public:
        Buffer(const VkDevice& device, VmaAllocator vmaAllocator);
        ~Buffer();

        bool Create(uint32_t requestSizeInBytes, eBufferType type, uint32_t memProperties, uint32_t queueFamilyIndex);
        void Release();
        void AddMeshData(const void* const pVtxData, uint32_t vtxCount, uint32_t vtxElementSize, const void* const pIdxData, uint32_t idxCount, uint32_t idxElementSize, HashID hash, BufferRange& outVtxRange, BufferRange& outIdxRange);
        void AddUniformData(const void* const pData, uint32_t count, uint32_t elementSize, HashId64 objectId, BufferRange& outRange);
        void AddDescriptorSetListener(HashId64 objectId, RefreshBufferListener* const listener);
        void AddDataOffset(const void* const pData, uint32_t count, uint32_t elementSize, uint32_t offset);
        void WriteData(const void* const pData, uint32_t count, uint32_t elementSize, uint32_t offset) const;
        void RemoveData(HashId64 hash, eDataType dataType);
        void GetOldBuffers(std::vector<std::pair<VkBuffer, VmaAllocation>>& pendingBuffers);
        VkBuffer GetBuffer() const;
    private:
        void addData(const void* const pData, uint32_t count, uint32_t elementSize, HashID hash, BufferRange& outRange);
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
        std::unordered_map<HashId64, BufferRange> mUniformSubResources;
        std::unordered_map<HashId64, RefreshBufferListener*> mDescriptorSetListeners;
        std::vector<BufferRange> mFreeSubResources;
        eBufferType mType;
        uint32_t mQueueFamilyIndex;
        uint32_t mMemoryProperties;
        std::vector<std::pair<VkBuffer, VmaAllocation>> mOldBuffers;
    };
}
