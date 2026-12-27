#pragma once
#include <map>
#include <queue>
#include "GfxPrerequisites.h"
#include "RenderPacket.h"
#include "Importer/ImportedModelData.h"

namespace renderer
{
    enum class eLayoutType : uint8_t;
    struct UniformWriteInfo;
    class ResourceManager;
    class DescriptorAllocator;
    class FrameContext;
    class DescriptorSet;
    class Image;

    struct SceneUpdateInfo
    {
        XMMATRIX MatViewProj;
        XMMATRIX MatLightViewProj;
        XMFLOAT4 vLightColor;
        XMFLOAT4 vLightDir;
        XMFLOAT3 CameraPosition;
        XMMATRIX MatOrthographic;
    };

    struct MeshDataUploadResult
    {
        BufferRange VertexRange;
        BufferRange IndexRange;
        bool bTransparency;
        std::unordered_map<eRenderPass, HashID> Pipelines;
        std::vector<std::pair<eTextureType, HashID>> TexHashes;
        std::vector<std::pair<eShader, DescriptorSet*>> DescriptorSets;
    };

    class IObjectUploadListener
    {
    public:
        IObjectUploadListener() = default;
        virtual ~IObjectUploadListener() = default;

        virtual void OnCompleteUpload(std::vector<renderer::MeshDataUploadResult>& uploadResults) const = 0;
    };

    class Renderer final
    {
    private:
        struct RenderCommand
        {
            // MEMO: 오름차순 정렬
            HashId64 SortKey; // PipelineHash(32bit)-Distance(32bit)
            renderer::PushConstantBlock PushConstantData;
            renderer::BufferRange VertexRange;
            renderer::BufferRange IndexRange;
            DescriptorSet* DescriptorSet;
            VkPipeline Pipeline;
            eRenderPass RenderPass;
        };

        struct RenderCommandCache
        {
            eRenderPass RenderPass = eRenderPass::PassCount;
            VkPipeline Pipeline = nullptr;
        };

        struct PerFrameUniformBlock
        {
            XMMATRIX MatViewProj;
            XMMATRIX MatLightViewProj;
            XMFLOAT4 vLightColor;
            XMFLOAT4 vLightDir;
            XMFLOAT3 CameraPosition;
            float Reserve;
            XMFLOAT4 Reserve2;
            XMMATRIX MatOrthographic;
        };

        // MEMO: Pool-Buffer = 1:1, 더블버퍼링
        static constexpr uint8_t sMaxFrameInFlightCount = 2;
    public:

        struct SubMeshHandles
        {
            HashID SubMeshHash;
            std::unordered_map<eTextureType, HashID> TextureHashes;
            // DescriptorSetId
            std::unordered_map<eShader, DescriptorSet*> DescriptorSets;
            std::unordered_map<eRenderPass, HashID> PipelineHashes;
        };

        struct PendingAddObjectEntry
        {
            IObjectUploadListener* Listener;
            std::vector<ImportedMeshDataUpload> MeshDataList;
        };
    public:
        Renderer();
        ~Renderer();

        bool initializeWithVulkan(HWND handleWindow, HINSTANCE handleInstance, int16_t width, int16_t height, const char* const appName);
        bool initializeManagers();
        bool initializeImGuiWithVulkan(HWND handleWindow);
        void UpdateScene(const SceneUpdateInfo& sceneUpdateInfo);
        void RenderScene();
        void DrawIndexed(uint32_t indexCount, uint32_t vertexOffset, uint32_t indexOffset);

        void AddObject(std::vector<ImportedMeshDataUpload>& meshDataList, IObjectUploadListener* const listener);
        void RemoveObject(ObjectID id);
        //
        bool BeginFrame();
        void EndFrame();

        void SubmitPackets(std::vector<RenderPacket>& packets);
        void Render();
        void Present() const;


        void UploadPushConstant(const PushConstantBlock& dataBlock, eShader shaderType) const;
        void BindDescriptorSet(const DescriptorSet* const descriptorSet);
        void BindPipeline(HashID hash) const;

        uint32_t GetNowInFlightIndex() const;
        XMINT2 GetSwapchainExtent() const;

        friend bool CompareBySortKeyIncr(const Renderer::RenderCommand& left, const Renderer::RenderCommand& right);
    private:
        bool createInstance(const char* const appName);
        bool createSurface(HWND handleWindow, HINSTANCE handleInstance);
        bool choosePhysicalDevice();
        bool createLogicalDevice();
        bool createSwapChain(VkSwapchainKHR oldSwapchain);
        bool createImageViews();
        bool createSyncObjects();
        bool createCommandPool(uint32_t queueFamilyIndex, VkCommandPoolCreateFlags flag, VkCommandPool& outCommandPool) const;
        bool createCommandBuffers(VkCommandPool commandPool, uint32_t bufferCount, VkCommandBufferLevel level, VkCommandBuffer& outBuffers) const;
        bool createDepthStencil();
        bool createVmaAllocator();
        void setSurfaceExtent();
        bool recreateSwapchain();
        bool createDescriptorSet(HashID objectHash, ObjectID objectId, eLayoutType layoutType, DescriptorSet** outDescriptorSet) const;
        void releaseDescriptorSet(DescriptorSet* const descriptorSet) const;
        void processPendingObjects();
        void removePendingResources();
        void removePendingObjects(uint32_t nowInFlightIndex);

        void submitCommands() const;

        void beginRender();
        void endRender();
        void beginShadowPass();
        void endShadowPass();
        void beginMainPass();
        void endMainPass();
        void beginUiPass();
        void endUiPass();
    private:
        int16_t mWindowHeight;
        int16_t mWindowWidth;

        VkInstance mVkInstance;

        VkPhysicalDevice mPhysicalDevice;
        VkPhysicalDeviceProperties2 mPhysicalDeviceProperties;
        uint32_t mGraphicsQueueIndex;
        VkDevice mDevice;
        VkQueue mQueue;

        VkSurfaceKHR mSurface;
        VkSurfaceFormatKHR mSurfaceFormat;
        VkSwapchainKHR mSwapChain;
        VkExtent2D mSwapChainExtent;
        std::vector<VkImage> mImages;
        std::vector<VkImageView> mImageViews;
        Image* mDepthStencil;

        FrameContext* mFrameContext;
        std::vector<VkSemaphore> mRenderFinishedSemaphores;
        uint32_t mCurImageIndex;
        std::vector<std::vector<Image*>> mPendingImages;
        std::vector< std::vector<VkSwapchainKHR>> mPendingSwapchains;
        std::vector<std::vector<VkImageView>> mPendingSwapchainImageViews;
        std::vector<std::vector<VkSemaphore>> mPendingSemaphores;
        uint32_t mPrevInFlightIndex;
        // pipeline
        ResourceManager* mResourceManager;
        // shader
        DescriptorAllocator* mDescriptorAllocator;
        //
        VkCommandBuffer mCommandBufferTransfer;
        VkCommandPool mCommandPoolTransfer;
        // imgui
        VkDescriptorPool mDescriptorPoolImGUI;
        std::vector<uint8_t> mShaderSourcesImGUI;
        //
        VmaAllocator mVmaAllocator;
        //
        std::map<ObjectID, std::vector<SubMeshHandles>> mSubMeshHandlesByObject; // ObjectID-Handles
        std::queue<PendingAddObjectEntry> mPendingObjects;
        std::deque<std::pair<uint32_t, ObjectID>> mPendingRemoveObjects; // inFlight-ObjectID
        //
        std::vector<RenderCommand> mRenderCommands;
        RenderCommandCache mCommandCache;
    };
}
