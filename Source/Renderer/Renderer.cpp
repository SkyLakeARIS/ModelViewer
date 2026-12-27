#define VMA_IMPLEMENTATION
#include "Renderer.h"
#include <algorithm>
#include <fstream>
#include "imgui.h"
#include "imgui_impl_vulkan.h"
#include "imgui_impl_win32.h"
#include "Shader/DescriptorSet.h"
#include "FrameContext.h"
#include "Uploader.h"
#include "VkHelper.h"
#include "../Util/Macro.h"
#include "../Util/Util.h"
#include "Resources/Buffer.h"
#include "Resources/Image.h"
#include "Resources/ResourceManager.h"
#include "Resources/Texture.h"
#include "Shader/DescriptorAllocator.h"
#include "Shader/DescriptorLayout.h"

namespace renderer
{
    bool CompareByCameraDistanceIncr(const RenderPacket& left, const RenderPacket& right)
    {
        if (left.bTransparency != right.bTransparency)
        {
            return static_cast<int32_t>(left.bTransparency) < static_cast<int32_t>(right.bTransparency);
        }

        if (left.bTransparency)
        {
            return -left.Distance < -right.Distance;
        }

        return false;
    }

    bool CompareBySortKeyIncr(const Renderer::RenderCommand& left, const Renderer::RenderCommand& right)
    {
        return left.SortKey < right.SortKey;
    }

    void ImGuiErrorCallback(const VkResult err)
    {
        if (err < 0)
        {
            ASSERT(false, "ImGui backend 에러(vulkan). result(%d)", err);
        }
    }

    Renderer::Renderer()
        : mWindowHeight(0)
        , mWindowWidth(0)
        , mVkInstance(nullptr)
        , mPhysicalDevice()
        , mPhysicalDeviceProperties()
        , mGraphicsQueueIndex(UINT_MAX)
        , mDevice(nullptr)
        , mQueue(nullptr)
        , mSurface(nullptr)
        , mSurfaceFormat()
        , mSwapChain(nullptr)
        , mSwapChainExtent()
        , mDepthStencil(nullptr)
        , mFrameContext(nullptr)
        , mCurImageIndex(0)
        , mPrevInFlightIndex(0)
        , mResourceManager(nullptr)
        , mDescriptorAllocator(nullptr)
        , mCommandBufferTransfer(nullptr)
        , mCommandPoolTransfer(nullptr)
        , mDescriptorPoolImGUI(nullptr)
        , mVmaAllocator(nullptr)
        , mCommandCache()
    {
        mRenderCommands.reserve(64);
    }

    Renderer::~Renderer()
    {
        const VkResult result = vkDeviceWaitIdle(mDevice);
        ASSERT(result == VK_SUCCESS, "vkDeviceWaitIdle 실패. result(%u)", result);
        for(uint32_t inFlightIndex = 0; inFlightIndex < sMaxFrameInFlightCount; ++inFlightIndex)
        {
            removePendingObjects(inFlightIndex);
        }
        while(mPendingObjects.empty() == false)
        {
            delete mPendingObjects.front().Listener;
            mPendingObjects.front().Listener = nullptr;
            for(auto& meshData : mPendingObjects.front().MeshDataList)
            {
                delete[] meshData.VertexBuffer;
                meshData.VertexBuffer = nullptr;

                delete[] meshData.IndexBuffer;
                meshData.IndexBuffer = nullptr;

                meshData.States.clear();
                std::vector<PipelineStates>().swap(meshData.States);

            }
            mPendingObjects.front().MeshDataList.clear();
            std::vector<ImportedMeshDataUpload>().swap(mPendingObjects.front().MeshDataList);

            mPendingObjects.pop();
        }

        for(auto& images : mPendingImages)
        {
            for(auto& image : images)
            {
                delete image;
                image = nullptr;
            }
            images.clear();
            std::vector<Image*>().swap(images);
        }
        mPendingImages.clear();
        std::vector< std::vector<Image*>>().swap(mPendingImages);

        for(auto& imageViews : mPendingSwapchainImageViews)
        {
            for (auto& imageView : imageViews)
            {
                vkDestroyImageView(mDevice, imageView, nullptr);
                imageView = nullptr;
            }
            imageViews.clear();
            std::vector<VkImageView>().swap(imageViews);
        }
        mPendingSwapchainImageViews.clear();
        std::vector< std::vector<VkImageView>>().swap(mPendingSwapchainImageViews);

        for (auto& semaphores : mPendingSemaphores)
        {
            for (auto& semaphore : semaphores)
            {
                vkDestroySemaphore(mDevice, semaphore, nullptr);
                semaphore = nullptr;
            }
            semaphores.clear();
            std::vector<VkSemaphore>().swap(semaphores);
        }
        mPendingSemaphores.clear();
        std::vector< std::vector<VkSemaphore>>().swap(mPendingSemaphores);

        for (auto& swapchains : mPendingSwapchains)
        {
            for (auto& swapchain : swapchains)
            {
                vkDestroySwapchainKHR(mDevice, swapchain, nullptr);
                swapchain = nullptr;
            }
            swapchains.clear();
            std::vector<VkSwapchainKHR>().swap(swapchains);
        }
        mPendingSwapchains.clear();
        std::vector< std::vector<VkSwapchainKHR>>().swap(mPendingSwapchains);

        if(ImGui::GetCurrentContext())
        {
            if (ImGui::GetIO().BackendRendererUserData)
            {
                ImGui_ImplVulkan_Shutdown();
            }
            if (ImGui::GetIO().BackendPlatformUserData)
            {
                ImGui_ImplWin32_Shutdown();
            }
            ImGui::DestroyContext();

            vkDestroyDescriptorPool(mDevice, mDescriptorPoolImGUI, nullptr);
            mDescriptorPoolImGUI = nullptr;
            mShaderSourcesImGUI.clear();
            std::vector<uint8_t>().swap(mShaderSourcesImGUI);
        }

        Uploader::Release();

        delete mResourceManager;
        mResourceManager = nullptr;

        DescriptorLayout::Release();

        releaseDescriptorSet(mFrameContext->GetCommonDescriptorSet());
        delete mFrameContext;
        mFrameContext = nullptr;
        vkDestroyCommandPool(mDevice, mCommandPoolTransfer, nullptr);
        mCommandPoolTransfer = nullptr;

        delete mDescriptorAllocator;
        mDescriptorAllocator = nullptr;

    	for(const auto& semaphore : mRenderFinishedSemaphores)
        {
            vkDestroySemaphore(mDevice, semaphore, nullptr);
        }

        mImages.clear();
        std::vector<VkImage>().swap(mImages);
        for (auto& imageView : mImageViews)
        {
            vkDestroyImageView(mDevice, imageView, nullptr);
        }
        mImageViews.clear();
        std::vector<VkImageView>().swap(mImageViews);

        delete mDepthStencil;
        mDepthStencil = nullptr;

        vkDestroySwapchainKHR(mDevice, mSwapChain, nullptr);
        mSwapChain = nullptr;
        vkDestroySurfaceKHR(mVkInstance, mSurface, nullptr);
        mSurface = nullptr;
        vmaDestroyAllocator(mVmaAllocator);
        mVmaAllocator = nullptr;
        vkDestroyDevice(mDevice, nullptr);
        mDevice = nullptr;
        vkDestroyInstance(mVkInstance, nullptr);
        mVkInstance = nullptr;
    }

    bool Renderer::initializeWithVulkan(HWND handleWindow, HINSTANCE handleInstance, int16_t width, int16_t height, const char* const appName)
    {
        mWindowWidth = width;
        mWindowHeight = height;
        VkHelper::SetMaxFrameInFlightCount(sMaxFrameInFlightCount);
        if(createInstance(appName) == false)
        {
            return false;
        }

        if(createSurface(handleWindow, handleInstance) == false)
        {
            return false;
        }

        if(choosePhysicalDevice() == false)
        {
            return false;
        }
        VkHelper::SetPhysicalDevice(mPhysicalDevice);

        VkPhysicalDeviceMemoryProperties2 physicalDeviceMemoryProperties2{};
        physicalDeviceMemoryProperties2.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_MEMORY_PROPERTIES_2;

        vkGetPhysicalDeviceMemoryProperties2(mPhysicalDevice, &physicalDeviceMemoryProperties2);
        VkHelper::SetPhysicalDeviceMemoryProperties(physicalDeviceMemoryProperties2.memoryProperties);


        if(createLogicalDevice() == false)
        {
            return false;
        }
        VkHelper::SetQueueFamilyIndices(mGraphicsQueueIndex, UINT32_MAX);

        if(createVmaAllocator() == false)
        {
            return false;
        }

        setSurfaceExtent();

        if(createSwapChain(nullptr) == false)
        {
            return false;
        }

        if (createImageViews() == false)
        {
            return false;
        }

        if (createDepthStencil() == false)
        {
            return false;
        }

        if(createSyncObjects() == false)
        {
            return false;
        }

        return true;
    }

    bool Renderer::initializeManagers()
    {
        const uint32_t maxFrameInFlightCount = VkHelper::GetMaxFrameInFlightCount();
        mPendingImages.resize(maxFrameInFlightCount);
        mPendingSwapchainImageViews.resize(maxFrameInFlightCount);
        mPendingSemaphores.resize(maxFrameInFlightCount);
        mPendingSwapchains.resize(maxFrameInFlightCount);

        mFrameContext = new FrameContext(mDevice, mVmaAllocator);
        mResourceManager = new ResourceManager(mDevice, mVmaAllocator, mFrameContext);

        DescriptorLayout::Initialize(mDevice);
        if (mResourceManager->CreateShaders() == false)
        {
            return false;
        }

        mDescriptorAllocator = new DescriptorAllocator(mDevice, mVmaAllocator);
        for (EnumInt layoutType = 0; layoutType < static_cast<EnumInt>(eLayoutType::LayoutCount); ++layoutType)
        {
            if (mDescriptorAllocator->AllocatePool(static_cast<eLayoutType>(layoutType)) == false)
            {
                return false;
            }
        }

        if (mResourceManager->CreateSamplers() == false)
        {
            return false;
        }

        if (mFrameContext->Initialize() == false)
        {
            return false;
        }

        DescriptorSet* commonDescriptorSet = nullptr;
        const HashID commonSetHash = util::GetDjb2Hash(reinterpret_cast<const int8_t*>("./AssetData/Generated/CommonDescriptorSet.uniform"));
        if (createDescriptorSet(commonSetHash, UINT32_MAX, eLayoutType::Common, &commonDescriptorSet) == false)
        {
            return false;
        }

        mFrameContext->SetupCommonDescriptorSet(commonDescriptorSet, mResourceManager->GetSamplerByType(eSamplerType::Linear));

        if (createCommandPool(mGraphicsQueueIndex, VK_COMMAND_POOL_CREATE_RESET_COMMAND_BUFFER_BIT, mCommandPoolTransfer) == false)
        {
            return false;
        }

        if (createCommandBuffers(mCommandPoolTransfer, 1, VK_COMMAND_BUFFER_LEVEL_PRIMARY, mCommandBufferTransfer) == false)
        {
            return false;
        }

        if (Uploader::Initialize(mDevice, mVmaAllocator, mCommandBufferTransfer, mCommandPoolTransfer, mQueue, mGraphicsQueueIndex) == false)
        {
            return false;
        }

        if (mResourceManager->CreateBuffers() == false)
        {
            return false;
        }

        if (mResourceManager->CreateDefaultResources() == false)
        {
            return false;
        }

        return true;
    }

    bool Renderer::initializeImGuiWithVulkan(HWND handleWindow)
    {
        constexpr const char* const ImGuiShaderPath = "./Shaders/PsImGui.spv";
        std::ifstream shaderFile(ImGuiShaderPath, std::ios::ate | std::ios::binary);

        if (shaderFile.is_open() == false)
        {
            ASSERT(false, "셰이더 파일 로드 실패 path(%d)", ImGuiShaderPath);
            return false;
        }

        const uint32_t fileSize = shaderFile.tellg();
        shaderFile.seekg(0, std::ios::beg);

        mShaderSourcesImGUI.resize(fileSize);

        shaderFile.read(reinterpret_cast<char*>(mShaderSourcesImGUI.data()), fileSize);
        shaderFile.close();

        constexpr VkDescriptorPoolSize poolSizes[] =
        {
            { VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE, IMGUI_IMPL_VULKAN_MINIMUM_SAMPLED_IMAGE_POOL_SIZE },
            { VK_DESCRIPTOR_TYPE_SAMPLER, IMGUI_IMPL_VULKAN_MINIMUM_SAMPLER_POOL_SIZE },
        };
        VkDescriptorPoolCreateInfo descriptorPoolCreateInfo = {};
        descriptorPoolCreateInfo.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO;
        descriptorPoolCreateInfo.flags = VK_DESCRIPTOR_POOL_CREATE_FREE_DESCRIPTOR_SET_BIT;
        descriptorPoolCreateInfo.maxSets = 0;
        for (const VkDescriptorPoolSize& poolSize : poolSizes)
        {
            descriptorPoolCreateInfo.maxSets += poolSize.descriptorCount;
        }
        descriptorPoolCreateInfo.poolSizeCount = static_cast<uint32_t>(std::size(poolSizes));
        descriptorPoolCreateInfo.pPoolSizes = poolSizes;
        const VkResult result = vkCreateDescriptorPool(mDevice, &descriptorPoolCreateInfo, nullptr, &mDescriptorPoolImGUI);
        if (result != VK_SUCCESS)
        {
            ASSERT(false, "ImGui 초기화 실패 - DescriptorPool 생성 실패 result(%d)", result);
            return false;
        }

        ImGui::CreateContext();
        ImGuiIO& imGuiIo = ImGui::GetIO();
        imGuiIo.ConfigFlags |= ImGuiConfigFlags_NavEnableKeyboard;

        if(ImGui_ImplWin32_Init(handleWindow) == false)
        {
            return false;
        }
        ImGui_ImplVulkan_InitInfo initInfo = {};
        initInfo.ApiVersion =VkHelper::GetApiVersion();
        initInfo.Instance = mVkInstance;
        initInfo.PhysicalDevice = mPhysicalDevice;
        initInfo.Device = mDevice;
        initInfo.QueueFamily = mGraphicsQueueIndex;
        initInfo.Queue = mQueue;
        initInfo.PipelineCache = nullptr;
        initInfo.DescriptorPool = mDescriptorPoolImGUI;
        initInfo.MinImageCount = VkHelper::GetMaxFrameInFlightCount();
        initInfo.ImageCount = VkHelper::GetMaxFrameInFlightCount();
        initInfo.Allocator = nullptr;
        initInfo.UseDynamicRendering = true;
        initInfo.PipelineInfoMain.PipelineRenderingCreateInfo.sType = VK_STRUCTURE_TYPE_PIPELINE_RENDERING_CREATE_INFO;
        initInfo.PipelineInfoMain.PipelineRenderingCreateInfo.colorAttachmentCount = 1;
        initInfo.PipelineInfoMain.PipelineRenderingCreateInfo.pColorAttachmentFormats = &mSurfaceFormat.format;
        initInfo.PipelineInfoMain.MSAASamples = VK_SAMPLE_COUNT_1_BIT;
        initInfo.CustomShaderFragCreateInfo.sType = VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO;
        initInfo.CustomShaderFragCreateInfo.pCode = reinterpret_cast<uint32_t*>(mShaderSourcesImGUI.data());
        initInfo.CustomShaderFragCreateInfo.codeSize = mShaderSourcesImGUI.size();
        initInfo.CheckVkResultFn = ImGuiErrorCallback;
        // MEMO: 성공밖에 없는 함수
        ImGui_ImplVulkan_Init(&initInfo);
        return true;
    }

    void Renderer::UpdateScene(const SceneUpdateInfo& sceneUpdateInfo)
    {
        PerFrameUniformBlock perFrameUniformBlock{};
        perFrameUniformBlock.MatViewProj = XMMatrixTranspose(sceneUpdateInfo.MatViewProj);
        perFrameUniformBlock.MatLightViewProj = XMMatrixTranspose(sceneUpdateInfo.MatLightViewProj);
        perFrameUniformBlock.CameraPosition = sceneUpdateInfo.CameraPosition;
        perFrameUniformBlock.vLightColor = sceneUpdateInfo.vLightColor;
        perFrameUniformBlock.vLightDir = sceneUpdateInfo.vLightDir;
        perFrameUniformBlock.MatOrthographic = XMMatrixTranspose(sceneUpdateInfo.MatOrthographic);

        mFrameContext->UpdateCommonUniform(&perFrameUniformBlock, 1, sizeof(PerFrameUniformBlock));
    }

    void Renderer::RenderScene()
    {
        // Scene Update
        const VkCommandBuffer cmdBuffer = mFrameContext->GetCommandBufferInFlight();



        const VkDeviceSize offset = 0;
        const Buffer* intergBuffer = mResourceManager->GetBuffer();
        const VkBuffer bufferVk = intergBuffer->GetBuffer();
        vkCmdBindVertexBuffers(cmdBuffer, 0, 1, &bufferVk, &offset);
        const VkIndexType indexType = VK_INDEX_TYPE_UINT32;
        vkCmdBindIndexBuffer(cmdBuffer, bufferVk, 0, indexType);

        const VkDescriptorSet descriptorSet = mFrameContext->GetCommandDescriptorSetInFlight();
        vkCmdBindDescriptorSets(cmdBuffer, VK_PIPELINE_BIND_POINT_GRAPHICS, DescriptorLayout::GetPipelineLayout(eLayoutType::Common), 0, 1, &descriptorSet, 0, nullptr);
    }

    void Renderer::DrawIndexed(uint32_t indexCount, uint32_t vertexOffset, uint32_t indexOffset)
    {
        const VkCommandBuffer cmdBuffer = mFrameContext->GetCommandBufferInFlight();
        vkCmdDrawIndexed(cmdBuffer, indexCount, 1, indexOffset, vertexOffset, 0);
    }

    void Renderer::AddObject(std::vector<ImportedMeshDataUpload>& meshDataList, IObjectUploadListener* const listener)
    {
        PendingAddObjectEntry pendingAddObjectEntry{};
        pendingAddObjectEntry.MeshDataList = std::move(meshDataList);
        pendingAddObjectEntry.Listener = listener;
        mPendingObjects.push(std::move(pendingAddObjectEntry));
    }

    void Renderer::processPendingObjects()
    {
        while(mPendingObjects.empty() == false)
        {
            PendingAddObjectEntry& pendingAddObjectEntry = mPendingObjects.front();
            ASSERT(pendingAddObjectEntry.Listener, "리스너가 nullptr 입니다. 리스너가 설정되어 있어야 합니다.");
            ASSERT(pendingAddObjectEntry.MeshDataList.empty() == false, "MeshData 리스트가 비어있습니다.");

            std::vector<MeshDataUploadResult> uploadResults;
            std::vector<SubMeshHandles> objectHandles;
            uploadResults.reserve(pendingAddObjectEntry.MeshDataList.size());
            for (auto& meshDataUpload : pendingAddObjectEntry.MeshDataList)
            {
                SubMeshHandles subMeshHandles{};
                MeshDataUploadResult renderInfoData = {};

                mResourceManager->AddBufferData(meshDataUpload.VertexBuffer, meshDataUpload.VertexCount, meshDataUpload.VertexFormatSize, meshDataUpload.IndexBuffer, meshDataUpload.IndexCount, meshDataUpload.IndexFormatSize, meshDataUpload.SubModelHash, renderInfoData.VertexRange, renderInfoData.IndexRange);
                subMeshHandles.SubMeshHash = meshDataUpload.SubModelHash;

                for (EnumInt textureType = 0; textureType < static_cast<EnumInt>(renderer::eTextureType::TextureTypeCount); ++textureType)
                {
                    if (meshDataUpload.Textures[textureType].FilePath[0] != 0)
                    {
                        HashID texHash;
                        mResourceManager->AddTexture(meshDataUpload.Textures[textureType].FilePath, texHash);
                        renderInfoData.TexHashes.push_back({ static_cast<eTextureType>(textureType), texHash });
                        subMeshHandles.TextureHashes.insert({ static_cast<eTextureType>(textureType), texHash });
                    }
                }

                const eShader shaderType = meshDataUpload.States.front().Shader;
                eLayoutType layoutType = DescriptorLayout::GetLayoutTypeByShaderType(shaderType);
                DescriptorSet* descriptorSet = nullptr;

                if (createDescriptorSet(meshDataUpload.SubModelHash, meshDataUpload.ObjectID, layoutType, &descriptorSet) == false)
                {
                    ASSERT(false, "Model 업로드 중 DescriptorSet 구성 실패. filePath(%s)", meshDataUpload.SubMeshName);
                }

                std::vector<DescriptorWriteInfo> writeInfos;
                DescriptorLayout::GetLayoutWriteInfosByShader(layoutType, shaderType, writeInfos);
                for (auto& writeInfo : writeInfos)
                {
                    if (writeInfo.bTexture && writeInfo.TextureType != eTextureType::TextureTypeCount)
                    {
                        const Texture* const texture = mResourceManager->TryGetTexture(renderInfoData.TexHashes[static_cast<EnumInt>(writeInfo.TextureType)].second);
                        ASSERT(texture != nullptr, "Model 업로드 중 텍스처가 없습니다. textureType(%u), filePath(%s)", static_cast<EnumInt>(writeInfo.TextureType), meshDataUpload.Textures[static_cast<EnumInt>(writeInfo.TextureType)].FilePath);
                        writeInfo.ImageView = texture->GetImageView();
                    }
                    else if (writeInfo.Descriptor.Type == VK_DESCRIPTOR_TYPE_SAMPLER)
                    {
                        writeInfo.Sampler = mResourceManager->GetSamplerByType(eSamplerType::Linear);
                    }
                }
                descriptorSet->UpdateDescriptorSet(writeInfos);
                renderInfoData.DescriptorSets.push_back({ shaderType, descriptorSet });
                subMeshHandles.DescriptorSets.insert({ shaderType, descriptorSet });

                for (const auto& states : meshDataUpload.States)
                {
                    HashID passPipelineHash;
                    mResourceManager->AddPipeline(passPipelineHash, states.Shader, states.VertexFormat, states.Topology, states.RasterType, states.BlendState, states.DepthStencilState, states.RenderPass);

                    ASSERT(passPipelineHash, "Model 업로드 중 파이프라인 구성 실패. renderPass(%u) pipelineHash(%u), filePath(%s)", static_cast<EnumInt>(states.RenderPass), passPipelineHash, meshDataUpload.SubMeshName);

                    renderInfoData.Pipelines.insert({ states.RenderPass, passPipelineHash });
                    subMeshHandles.PipelineHashes.insert({ states.RenderPass, passPipelineHash });
                    // TODO: 추후 실수 방지를 위해서 투명 메시 체커 함수를 만들고 하나로 관리하기
                    renderInfoData.bTransparency = states.BlendState == eBlendState::AlphaBlend;
                }

                uploadResults.push_back(std::move(renderInfoData));
                objectHandles.push_back(subMeshHandles);
                delete[] meshDataUpload.VertexBuffer;
                meshDataUpload.VertexBuffer = nullptr;
                delete[] meshDataUpload.IndexBuffer;
                meshDataUpload.IndexBuffer = nullptr;
            }

            mSubMeshHandlesByObject.insert({ pendingAddObjectEntry.MeshDataList.front().ObjectID, std::move(objectHandles) });
            pendingAddObjectEntry.Listener->OnCompleteUpload(uploadResults);
            delete pendingAddObjectEntry.Listener;
            pendingAddObjectEntry.Listener = nullptr;
            pendingAddObjectEntry.MeshDataList.clear();
            std::vector<ImportedMeshDataUpload>().swap(pendingAddObjectEntry.MeshDataList);
            mPendingObjects.pop();
        }
    }

    void Renderer::RemoveObject(ObjectID id)
    {
        const uint32_t nowInFlightIndex = mFrameContext->GetNowInFlightIndex();
        mPendingRemoveObjects.push_back({ nowInFlightIndex, id });
    }

    bool Renderer::BeginFrame()
    {
        mFrameContext->WaitForLastFrame();

        // MEMO: swapchain 재생성 이후, 되돌아오지 않은 상태의 같은 프레임에서 리소스가 제거되지 않도록 방지.
        const uint32_t nowInFlightIndex = mFrameContext->GetNowInFlightIndex();
        if(mPrevInFlightIndex != nowInFlightIndex)
        {
            removePendingResources();
            removePendingObjects(nowInFlightIndex);
            mResourceManager->RemovePendingResources();
            mFrameContext->RemovePendingResources();
            processPendingObjects();
        }
        mPrevInFlightIndex = nowInFlightIndex;

        VkResult result = mFrameContext->AcquireSwapchainImage(mSwapChain, mCurImageIndex);
        // MEMO: VK_SUBOPTIMAL_KHR은 일단 처리하지 않는다. 다양한 포멧 처리는 언젠가..
        if (result == VK_ERROR_OUT_OF_DATE_KHR)
        {
            recreateSwapchain();
            return false;
        }

        if (result != VK_SUCCESS && result != VK_SUBOPTIMAL_KHR)
        {
            ASSERT(false, "next image 획득 실패 resultCode(%d)", result);
            return false;
        }

        mFrameContext->ResetFence();

        mFrameContext->UpdateSetBindings();
        return true;
    }

    void Renderer::EndFrame()
    {
        mResourceManager->CollectOldResources();
        mFrameContext->CollectOldResources();
        mFrameContext->CountFrame();
    }

    void Renderer::BeginRender()
    {
        const VkCommandBuffer cmdBuffer = mFrameContext->GetCommandBufferInFlight();

        VkCommandBufferBeginInfo commandBufferBeginInfo{};
        commandBufferBeginInfo.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO;
        commandBufferBeginInfo.flags = VkCommandBufferUsageFlagBits::VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT;
        // MEMO: 암묵적 초기화
        const VkResult result = vkBeginCommandBuffer(cmdBuffer, &commandBufferBeginInfo);
        if (result != VK_SUCCESS)
        {
            ASSERT(false, "vkBeginCommandBuffer 실패 resultCode(%d)", result);
        }

    }

    void Renderer::EndRender()
    {
        const VkCommandBuffer cmdBuffer = mFrameContext->GetCommandBufferInFlight();

        Uploader::TransitionImageLayout(cmdBuffer, mImages[mCurImageIndex], VK_IMAGE_LAYOUT_GENERAL, VK_IMAGE_LAYOUT_PRESENT_SRC_KHR, VK_ACCESS_2_COLOR_ATTACHMENT_WRITE_BIT, VK_ACCESS_2_NONE, VK_PIPELINE_STAGE_2_COLOR_ATTACHMENT_OUTPUT_BIT, VK_PIPELINE_STAGE_2_BOTTOM_OF_PIPE_BIT, VK_IMAGE_ASPECT_COLOR_BIT);
        vkEndCommandBuffer(cmdBuffer);
    }

    void Renderer::BeginShadowPass()
    {
        const VkCommandBuffer cmdBuffer = mFrameContext->GetCommandBufferInFlight();
        const VkImage shadowImage = mFrameContext->GetShadowImageInFlight();
        const VkImageView shadowImageView = mFrameContext->GetShadowImageViewInFlight();
        const VkExtent2D shadowMapResolution = mFrameContext->GetShadowMapResolution();

        Uploader::TransitionImageLayout(cmdBuffer, shadowImage, VK_IMAGE_LAYOUT_UNDEFINED, VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL, VK_ACCESS_2_NONE, VK_ACCESS_2_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT | VK_ACCESS_2_DEPTH_STENCIL_ATTACHMENT_READ_BIT, VK_PIPELINE_STAGE_2_EARLY_FRAGMENT_TESTS_BIT | VK_PIPELINE_STAGE_2_LATE_FRAGMENT_TESTS_BIT, VK_PIPELINE_STAGE_2_EARLY_FRAGMENT_TESTS_BIT | VK_PIPELINE_STAGE_2_LATE_FRAGMENT_TESTS_BIT, VK_IMAGE_ASPECT_DEPTH_BIT);

        VkClearValue ClearDepthStencilValue;
        ClearDepthStencilValue.depthStencil = VkClearDepthStencilValue{ 1.0f, 0 };

        VkRenderingAttachmentInfo renderingAttachmentInfoDepth{};
        renderingAttachmentInfoDepth.sType = VK_STRUCTURE_TYPE_RENDERING_ATTACHMENT_INFO;
        renderingAttachmentInfoDepth.imageLayout = VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL;
        renderingAttachmentInfoDepth.imageView = shadowImageView;
        renderingAttachmentInfoDepth.loadOp = VkAttachmentLoadOp::VK_ATTACHMENT_LOAD_OP_CLEAR;
        renderingAttachmentInfoDepth.storeOp = VkAttachmentStoreOp::VK_ATTACHMENT_STORE_OP_STORE;
        renderingAttachmentInfoDepth.clearValue = ClearDepthStencilValue;

        VkRenderingInfo renderingInfo{};
        renderingInfo.sType = VK_STRUCTURE_TYPE_RENDERING_INFO;
        renderingInfo.pDepthAttachment = &renderingAttachmentInfoDepth;
        renderingInfo.layerCount = 1;
        renderingInfo.renderArea = { {0, 0}, shadowMapResolution };
        vkCmdBeginRendering(cmdBuffer, &renderingInfo);

        VkViewport viewport{};
        viewport.x = 0;
        viewport.y = 0;
        viewport.width = (float)shadowMapResolution.width;
        viewport.height = (float)shadowMapResolution.height;
        viewport.maxDepth = 1.0f;
        viewport.minDepth = 0.0f;

        vkCmdSetViewport(cmdBuffer, 0, 1, &viewport);

        VkRect2D scissor{ {0, 0}, shadowMapResolution };
        vkCmdSetScissor(cmdBuffer, 0, 1, &scissor);
    }

    void Renderer::EndShadowPass()
    {
        const VkCommandBuffer cmdBuffer = mFrameContext->GetCommandBufferInFlight();
        const VkImage shadowImage = mFrameContext->GetShadowImageInFlight();

        vkCmdEndRendering(cmdBuffer);

        Uploader::TransitionImageLayout(cmdBuffer, shadowImage, VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL, VK_ACCESS_2_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT | VK_ACCESS_2_DEPTH_STENCIL_ATTACHMENT_READ_BIT, VK_ACCESS_2_SHADER_SAMPLED_READ_BIT, VK_PIPELINE_STAGE_2_EARLY_FRAGMENT_TESTS_BIT | VK_PIPELINE_STAGE_2_LATE_FRAGMENT_TESTS_BIT, VK_PIPELINE_STAGE_2_FRAGMENT_SHADER_BIT, VK_IMAGE_ASPECT_DEPTH_BIT);
    }

    void Renderer::BeginMainPass()
    {
        const VkCommandBuffer cmdBuffer = mFrameContext->GetCommandBufferInFlight();

        Uploader::TransitionImageLayout(cmdBuffer, mImages[mCurImageIndex], VK_IMAGE_LAYOUT_UNDEFINED, VK_IMAGE_LAYOUT_GENERAL, VK_ACCESS_2_NONE, VK_ACCESS_2_COLOR_ATTACHMENT_WRITE_BIT, VK_PIPELINE_STAGE_2_COLOR_ATTACHMENT_OUTPUT_BIT, VK_PIPELINE_STAGE_2_COLOR_ATTACHMENT_OUTPUT_BIT, VK_IMAGE_ASPECT_COLOR_BIT);

        Uploader::TransitionImageLayout(cmdBuffer, mDepthStencil->GetImage(), VK_IMAGE_LAYOUT_UNDEFINED, VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL, VK_ACCESS_2_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT, VK_ACCESS_2_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT, VK_PIPELINE_STAGE_2_EARLY_FRAGMENT_TESTS_BIT | VK_PIPELINE_STAGE_2_LATE_FRAGMENT_TESTS_BIT, VK_PIPELINE_STAGE_2_EARLY_FRAGMENT_TESTS_BIT | VK_PIPELINE_STAGE_2_LATE_FRAGMENT_TESTS_BIT, VK_IMAGE_ASPECT_DEPTH_BIT);

        constexpr VkClearValue ClearColorValue{ 0.4f, 0.8f, 0.6f, 1.0f };
        VkClearValue ClearDepthStencilValue;

        VkRenderingAttachmentInfo renderingAttachmentInfo{};
        renderingAttachmentInfo.sType = VK_STRUCTURE_TYPE_RENDERING_ATTACHMENT_INFO;
        renderingAttachmentInfo.imageLayout = VK_IMAGE_LAYOUT_GENERAL;
        renderingAttachmentInfo.imageView = mImageViews[mCurImageIndex];
        renderingAttachmentInfo.loadOp = VkAttachmentLoadOp::VK_ATTACHMENT_LOAD_OP_CLEAR;
        renderingAttachmentInfo.storeOp = VkAttachmentStoreOp::VK_ATTACHMENT_STORE_OP_STORE;
        renderingAttachmentInfo.clearValue = ClearColorValue;

        ClearDepthStencilValue.depthStencil = VkClearDepthStencilValue{ 1.0f, 0 };

        VkRenderingAttachmentInfo renderingAttachmentInfoDepth{};
        renderingAttachmentInfoDepth.sType = VK_STRUCTURE_TYPE_RENDERING_ATTACHMENT_INFO;
        renderingAttachmentInfoDepth.imageLayout = VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL;
        renderingAttachmentInfoDepth.imageView = mDepthStencil->GetImageView();
        renderingAttachmentInfoDepth.loadOp = VkAttachmentLoadOp::VK_ATTACHMENT_LOAD_OP_CLEAR;
        renderingAttachmentInfoDepth.storeOp = VkAttachmentStoreOp::VK_ATTACHMENT_STORE_OP_DONT_CARE;
        renderingAttachmentInfoDepth.clearValue = ClearDepthStencilValue;

        VkRenderingInfo renderingInfo{};
        renderingInfo.sType = VK_STRUCTURE_TYPE_RENDERING_INFO;
        renderingInfo.pColorAttachments = &renderingAttachmentInfo;
        renderingInfo.colorAttachmentCount = 1;
        renderingInfo.pDepthAttachment = &renderingAttachmentInfoDepth;
        renderingInfo.layerCount = 1;
        renderingInfo.renderArea = { {0, 0}, mSwapChainExtent };
        vkCmdBeginRendering(cmdBuffer, &renderingInfo);

        VkViewport viewport{};
        viewport.x = 0;
        viewport.y = 0;
        viewport.width = mSwapChainExtent.width;
        viewport.height = mSwapChainExtent.height;
        viewport.maxDepth = 1.0f;
        viewport.minDepth = 0.0f;

        vkCmdSetViewport(cmdBuffer, 0, 1, &viewport);

        VkRect2D scissor{ {0, 0}, mSwapChainExtent };
        vkCmdSetScissor(cmdBuffer, 0, 1, &scissor);
    }

    void Renderer::EndMainPass()
    {
        const VkCommandBuffer cmdBuffer = mFrameContext->GetCommandBufferInFlight();
        vkCmdEndRendering(cmdBuffer);
    }

    void Renderer::BeginUiPass()
    {
        const VkCommandBuffer cmdBuffer = mFrameContext->GetCommandBufferInFlight();
        Uploader::TransitionImageLayout(cmdBuffer, mImages[mCurImageIndex], VK_IMAGE_LAYOUT_GENERAL, VK_IMAGE_LAYOUT_GENERAL, VK_ACCESS_2_COLOR_ATTACHMENT_WRITE_BIT, VK_ACCESS_2_COLOR_ATTACHMENT_READ_BIT | VK_ACCESS_2_COLOR_ATTACHMENT_WRITE_BIT, VK_PIPELINE_STAGE_2_COLOR_ATTACHMENT_OUTPUT_BIT, VK_PIPELINE_STAGE_2_COLOR_ATTACHMENT_OUTPUT_BIT, VK_IMAGE_ASPECT_COLOR_BIT);

        constexpr VkClearValue ClearColorValue{ 0.4f, 0.8f, 0.6f, 1.0f };

        VkRenderingAttachmentInfo renderingAttachmentInfo{};
        renderingAttachmentInfo.sType = VK_STRUCTURE_TYPE_RENDERING_ATTACHMENT_INFO;
        renderingAttachmentInfo.imageLayout = VK_IMAGE_LAYOUT_GENERAL;
        renderingAttachmentInfo.imageView = mImageViews[mCurImageIndex];
        renderingAttachmentInfo.loadOp = VkAttachmentLoadOp::VK_ATTACHMENT_LOAD_OP_LOAD;
        renderingAttachmentInfo.storeOp = VkAttachmentStoreOp::VK_ATTACHMENT_STORE_OP_STORE;
        renderingAttachmentInfo.clearValue = ClearColorValue;

        VkRenderingInfo renderingInfo{};
        renderingInfo.sType = VK_STRUCTURE_TYPE_RENDERING_INFO;
        renderingInfo.pColorAttachments = &renderingAttachmentInfo;
        renderingInfo.colorAttachmentCount = 1;
        renderingInfo.layerCount = 1;
        renderingInfo.renderArea = { {0, 0}, mSwapChainExtent };
        vkCmdBeginRendering(cmdBuffer, &renderingInfo);
    }

    void Renderer::EndUiPass()
    {
        VkCommandBuffer cmdBuffer = mFrameContext->GetCommandBufferInFlight();
        ImGui_ImplVulkan_RenderDrawData(ImGui::GetDrawData(), cmdBuffer);
        vkCmdEndRendering(cmdBuffer);
    }

    void Renderer::SubmitPackets(std::vector<RenderPacket>& packets)
    {
        std::sort(packets.begin(), packets.end(), CompareByCameraDistanceIncr);
        mRenderCommands.clear();
        uint32_t zOrder = 0;
        for(const auto& packet : packets)
        {
            RenderCommand command;
            command.PushConstantData.WorldMatrix = XMMatrixTranspose(packet.PushConstantData.WorldMatrix);
            (void)memcpy(&command.PushConstantData.MaterialFactors, &packet.PushConstantData.MaterialFactors, sizeof(PhongFactors));
            command.VertexRange = packet.VertexRange;
            command.IndexRange = packet.IndexRange;
            command.RenderPass = packet.RenderPass;

            const auto& handlesIt = mSubMeshHandlesByObject.find(packet.ObjectID);
            ASSERT(handlesIt != mSubMeshHandlesByObject.end(), "존재하지 않는 리소스(물체)에 대한 드로우콜이 감지되었습니다., objID(%u)", packet.ObjectID);

            HashID pipelineHash = 0;
            for(const auto& subMeshHandles : handlesIt->second)
            {
                if(subMeshHandles.SubMeshHash == packet.SubMeshHash)
                {
                    if (packet.Shader != eShader::Shadow)
                    {
                        const auto& descriptorSetIt = subMeshHandles.DescriptorSets.find(packet.Shader);
                        ASSERT(descriptorSetIt != subMeshHandles.DescriptorSets.end(), "셰이더에 대해 DescriptorSet가 존재하지 않습니다., objID(%u), shaderType(%u)", packet.ObjectID, static_cast<EnumInt>(packet.Shader));
                        command.DescriptorSet = descriptorSetIt->second;
                    }
                    else
                    {
                        command.DescriptorSet = nullptr;
                    }
                    const auto& pipelineIt= subMeshHandles.PipelineHashes.find(packet.RenderPass);
                    ASSERT(pipelineIt != subMeshHandles.PipelineHashes.end(), "렌더패스에 대해 Pipeline가 존재하지 않습니다., objID(%u), RenderPass(%u)", packet.ObjectID, static_cast<EnumInt>(packet.RenderPass));
                    command.Pipeline = mResourceManager->TryGetPipeline(pipelineIt->second);
                    pipelineHash = pipelineIt->second;
                    break;
                }
            }

            // MEMO: 오름차 순 정렬
            command.SortKey = (static_cast<HashId64>(pipelineHash) << 32) | static_cast<HashId64>(zOrder);
            zOrder = packet.bTransparency ? zOrder + 1 : zOrder;
            mRenderCommands.push_back(command);
        }
        std::sort(mRenderCommands.begin(), mRenderCommands.end(), CompareBySortKeyIncr);
    }

    void Renderer::Render()
    {
        BeginRender();
        if (mRenderCommands.empty() == false)
        {
            const uint32_t nowInFlightIndex = mFrameContext->GetNowInFlightIndex();
            const VkCommandBuffer cmdBuffer = mFrameContext->GetCommandBufferInFlight();

            const VkDescriptorSet commonDescriptorSet = mFrameContext->GetCommandDescriptorSetInFlight();
            vkCmdBindDescriptorSets(cmdBuffer, VK_PIPELINE_BIND_POINT_GRAPHICS, DescriptorLayout::GetPipelineLayout(eLayoutType::Common), 0, 1, &commonDescriptorSet, 0, nullptr);

            const VkDeviceSize offset = 0;
            const Buffer* intergBuffer = mResourceManager->GetBuffer();
            const VkBuffer bufferVk = intergBuffer->GetBuffer();
            vkCmdBindVertexBuffers(cmdBuffer, 0, 1, &bufferVk, &offset);
            const VkIndexType indexType = VK_INDEX_TYPE_UINT32;
            vkCmdBindIndexBuffer(cmdBuffer, bufferVk, 0, indexType);

            for (const auto& command : mRenderCommands)
            {
                if (command.RenderPass != mCommandCache.RenderPass)
                {
                    if (mCommandCache.RenderPass == eRenderPass::Shadow)
                    {
                        EndShadowPass();
                    }
                    else if (mCommandCache.RenderPass == eRenderPass::Main)
                    {
                        EndMainPass();
                    }

                    if (command.RenderPass == eRenderPass::Shadow)
                    {
                        BeginShadowPass();
                    }
                    else if (command.RenderPass == eRenderPass::Main)
                    {
                        BeginMainPass();
                    }

                    mCommandCache.RenderPass = command.RenderPass;
                }

                if (command.Pipeline != mCommandCache.Pipeline)
                {
                    vkCmdBindPipeline(cmdBuffer, VK_PIPELINE_BIND_POINT_GRAPHICS, command.Pipeline);
                    mCommandCache.Pipeline = command.Pipeline;
                }

                eLayoutType meshDescriptorLayoutType = eLayoutType::LayoutCount;
                if (command.DescriptorSet)
                {
                    meshDescriptorLayoutType = command.DescriptorSet->GetLayoutType();
                    const VkDescriptorSet meshDescriptorSet = command.DescriptorSet->GetDescriptorSet(nowInFlightIndex);

                    vkCmdBindDescriptorSets(cmdBuffer, VK_PIPELINE_BIND_POINT_GRAPHICS, DescriptorLayout::GetPipelineLayout(meshDescriptorLayoutType), 1, 1, &meshDescriptorSet, 0, nullptr);

                }
                else
                {
                    meshDescriptorLayoutType = command.RenderPass == eRenderPass::Shadow ? DescriptorLayout::GetLayoutTypeByShaderType(eShader::Shadow) : eLayoutType::LayoutCount;
                }
                ASSERT(meshDescriptorLayoutType != eLayoutType::LayoutCount, "올바르지 않은 드로우 콜입니다. Pass(%u)", static_cast<EnumInt>(command.RenderPass));

                VkPushConstantsInfo pushConstantsInfo{};
                pushConstantsInfo.sType = VK_STRUCTURE_TYPE_PUSH_CONSTANTS_INFO;
                pushConstantsInfo.offset = 0;
                pushConstantsInfo.size = sizeof(PushConstantBlock);
                pushConstantsInfo.layout = DescriptorLayout::GetPipelineLayout(meshDescriptorLayoutType);
                pushConstantsInfo.pValues = &command.PushConstantData;
                pushConstantsInfo.stageFlags = VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT;
                vkCmdPushConstants2(cmdBuffer, &pushConstantsInfo);

                if (command.IndexRange.Count)
                {
                    vkCmdDrawIndexed(cmdBuffer, command.IndexRange.Count, 1, command.IndexRange.StartIndex, command.VertexRange.StartIndex, 0);
                }
                else
                {
                    vkCmdDraw(cmdBuffer, command.VertexRange.Count, 1, command.VertexRange.StartIndex, 0);
                }
            }

            if (mCommandCache.RenderPass == eRenderPass::Shadow)
            {
                EndShadowPass();
            }
            else if (mCommandCache.RenderPass == eRenderPass::Main)
            {
                EndMainPass();
            }
            mCommandCache = {};
        }
        else
        {
            BeginMainPass();
            EndMainPass();
        }

        // imgui UI pass 처리
        BeginUiPass();
        EndUiPass();

        EndRender();
        SubmitCommands();
    }

    void Renderer::SubmitCommands() const
    {
        const VkCommandBuffer cmdBuffer = mFrameContext->GetCommandBufferInFlight();

        VkCommandBufferSubmitInfo commandBufferSubmitInfo{};
        commandBufferSubmitInfo.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_SUBMIT_INFO;
        commandBufferSubmitInfo.commandBuffer = cmdBuffer;

        VkSemaphoreSubmitInfo signalSemaphoreSubmitInfo{};
        signalSemaphoreSubmitInfo.sType = VK_STRUCTURE_TYPE_SEMAPHORE_SUBMIT_INFO;
        signalSemaphoreSubmitInfo.semaphore = mRenderFinishedSemaphores[mCurImageIndex];
        signalSemaphoreSubmitInfo.stageMask = VK_PIPELINE_STAGE_2_ALL_GRAPHICS_BIT;
        signalSemaphoreSubmitInfo.value = 1;

        VkSemaphoreSubmitInfo waitSemaphoreSubmitInfo{};
        waitSemaphoreSubmitInfo.sType = VK_STRUCTURE_TYPE_SEMAPHORE_SUBMIT_INFO;
        waitSemaphoreSubmitInfo.semaphore = mFrameContext->GetImageReadySemaphoreInFlight();
        waitSemaphoreSubmitInfo.stageMask = VK_PIPELINE_STAGE_2_COLOR_ATTACHMENT_OUTPUT_BIT_KHR;
        waitSemaphoreSubmitInfo.value = 1;

        VkSubmitInfo2 submitInfo{};
        submitInfo.sType = VK_STRUCTURE_TYPE_SUBMIT_INFO_2;
        submitInfo.pCommandBufferInfos = &commandBufferSubmitInfo;
        submitInfo.commandBufferInfoCount = 1;
        submitInfo.pWaitSemaphoreInfos = &waitSemaphoreSubmitInfo;
        submitInfo.waitSemaphoreInfoCount = 1;
        submitInfo.pSignalSemaphoreInfos = &signalSemaphoreSubmitInfo;
        submitInfo.signalSemaphoreInfoCount = 1;
        vkQueueSubmit2(mQueue, 1, & submitInfo, mFrameContext->GetRenderFinishedSemaphoreInFlight());
    }

    void Renderer::Present() const
    {
        VkPresentInfoKHR presentInfo{};
        presentInfo.sType = VK_STRUCTURE_TYPE_PRESENT_INFO_KHR;
        presentInfo.pSwapchains = &mSwapChain;
        presentInfo.swapchainCount = 1;
        presentInfo.pImageIndices = &mCurImageIndex;

        presentInfo.pWaitSemaphores = &mRenderFinishedSemaphores[mCurImageIndex];
        presentInfo.waitSemaphoreCount = 1;

        vkQueuePresentKHR(mQueue, &presentInfo);
    }

    bool Renderer::createDescriptorSet(HashID objectHash, ObjectID objectId, eLayoutType layoutType, DescriptorSet** outDescriptorSet) const
    {
        DescriptorSet* descriptorSet = nullptr;
        if(mDescriptorAllocator->AllocateSet(layoutType, &descriptorSet) == false)
        {
            return false;
        }

        const HashId64 ownerObjectId = static_cast<HashId64>(objectHash) << 32 | objectId;
        descriptorSet->SetOwnerObjectId(ownerObjectId);
        std::vector<BufferRange> uniformRanges;
        mFrameContext->AllocateUniformData(ownerObjectId, uniformRanges);
        mFrameContext->AddSetListener(descriptorSet);

        descriptorSet->SetUniformDataRanges(uniformRanges);

        *outDescriptorSet = descriptorSet;
        descriptorSet = nullptr;
        return true;
    }

    void Renderer::releaseDescriptorSet(DescriptorSet* const descriptorSet) const
    {
        ASSERT(descriptorSet, "descriptorSet는 nullptr가 아니어야 합니다.");
        ASSERT(mFrameContext, "mFrameContext는 nullptr가 아니어야 합니다. 먼저 제거되었을 수도 있습니다.");
        ASSERT(mDescriptorAllocator, "mDescriptorAllocator는 nullptr가 아니어야 합니다. 먼저 제거되었을 수도 있습니다.");

        mFrameContext->ReleaseUniformData(descriptorSet->GetOwnerObjectID());
        mDescriptorAllocator->ReleaseSet(descriptorSet);
    }

    void Renderer::UploadPushConstant(const PushConstantBlock& dataBlock, eShader shaderType) const
    {
        VkCommandBuffer cmdBuf = mFrameContext->GetCommandBufferInFlight();
        VkPushConstantsInfo pushConstantsInfo{};
        pushConstantsInfo.sType = VK_STRUCTURE_TYPE_PUSH_CONSTANTS_INFO;
        pushConstantsInfo.offset = 0;
        pushConstantsInfo.size = sizeof(PushConstantBlock);
        const eLayoutType layoutType = DescriptorLayout::GetLayoutTypeByShaderType(shaderType);
        pushConstantsInfo.layout = DescriptorLayout::GetPipelineLayout(layoutType);
        pushConstantsInfo.pValues = &dataBlock;
        pushConstantsInfo.stageFlags = VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT;
        vkCmdPushConstants2(cmdBuf, &pushConstantsInfo);
    }

    void Renderer::BindDescriptorSet(const DescriptorSet* const descriptorSet)
    {
        const VkCommandBuffer cmdBuffer = mFrameContext->GetCommandBufferInFlight();
        const uint32_t nowInFlightIndex = mFrameContext->GetNowInFlightIndex();

        const eLayoutType layoutType = descriptorSet->GetLayoutType();
        const uint32_t setBindingSlot = 1;
        const VkDescriptorSet descSet = descriptorSet->GetDescriptorSet(nowInFlightIndex);
        vkCmdBindDescriptorSets(cmdBuffer, VK_PIPELINE_BIND_POINT_GRAPHICS, DescriptorLayout::GetPipelineLayout(layoutType), setBindingSlot, 1, &descSet, 0, nullptr);
    }

    void Renderer::BindPipeline(HashID hash) const
    {
        const VkCommandBuffer cmdBuffer = mFrameContext->GetCommandBufferInFlight();

        const VkPipeline pipeline = mResourceManager->TryGetPipeline(hash);
        vkCmdBindPipeline(cmdBuffer, VK_PIPELINE_BIND_POINT_GRAPHICS, pipeline);
    }

    uint32_t Renderer::GetNowInFlightIndex() const
    {
        return mFrameContext->GetNowInFlightIndex();
    }

    XMINT2 Renderer::GetSwapchainExtent() const
    {
        return XMINT2(mSwapChainExtent.width, mSwapChainExtent.height);
    }

    bool Renderer::createInstance(const char* const appName)
    {
        VkResult result = VK_SUCCESS;
        std::vector<const char*> requiredLayers;
#ifdef _DEBUG
        requiredLayers.push_back("VK_LAYER_KHRONOS_validation");
#endif

        std::vector<const char*> instanceLayers(requiredLayers.begin(), requiredLayers.end());
        instanceLayers.push_back(nullptr);

        std::vector<VkExtensionProperties> extensions;
        for (const auto& layerName : instanceLayers)
        {
            const uint32_t extensionCount = extensions.size();
            uint32_t layerExtensionCount = 0;
            result = vkEnumerateInstanceExtensionProperties(layerName, &layerExtensionCount, nullptr);
            if (result != VK_SUCCESS)
            {
                ASSERT(false, "Instance Extensions 쿼리 실패 resultCode(%d)", result);
            }

            extensions.resize(extensionCount + layerExtensionCount);
            result = vkEnumerateInstanceExtensionProperties(layerName, &layerExtensionCount, &extensions[extensionCount]);
            if (result != VK_SUCCESS)
            {
                ASSERT(false, "Instance Extensions 구성 실패 resultCode(%d)", result);
            }
        }

        std::vector<const char*> requiredExtensionNames;
        requiredExtensionNames.reserve(extensions.size());

        for (const auto& extension : extensions)
        {
            requiredExtensionNames.push_back(extension.extensionName);
        }
        
        VkApplicationInfo appInfo = {};
        appInfo.sType = VK_STRUCTURE_TYPE_APPLICATION_INFO;
        appInfo.pApplicationName = appName;
        appInfo.pEngineName = appName;
        appInfo.applicationVersion = VK_MAKE_VERSION(1, 0, 0);
        appInfo.engineVersion = VK_MAKE_VERSION(1, 0, 0);
        appInfo.apiVersion = VK_API_VERSION_1_4;

        VkHelper::SetApiVersion(appInfo.apiVersion);

        VkInstanceCreateInfo createInfo = {};
        createInfo.sType = VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO;
        createInfo.pApplicationInfo = &appInfo;
        createInfo.enabledExtensionCount = requiredExtensionNames.size();
        createInfo.ppEnabledExtensionNames = requiredExtensionNames.data();
        createInfo.enabledLayerCount = requiredLayers.size();
        createInfo.ppEnabledLayerNames = requiredLayers.data();

        result = vkCreateInstance(&createInfo, nullptr, &mVkInstance);
        if (result != VK_SUCCESS)
        {
            ASSERT(false, "Instance 생성 실패 resultCode(%d)", result);
            return false;
        }

        return true;
    }

    bool Renderer::createSurface(HWND handleWindow, HINSTANCE handleInstance)
    {
        VkWin32SurfaceCreateInfoKHR win32SurfaceCreateInfo{};
        win32SurfaceCreateInfo.sType = VK_STRUCTURE_TYPE_WIN32_SURFACE_CREATE_INFO_KHR;
        win32SurfaceCreateInfo.hwnd = handleWindow;
        win32SurfaceCreateInfo.hinstance = handleInstance;

        const VkResult result = vkCreateWin32SurfaceKHR(mVkInstance, &win32SurfaceCreateInfo, nullptr, &mSurface);
        if (result != VK_SUCCESS)
        {
            ASSERT(false, "surface(Win32) 생성 실패 resultCode(%d)", result);
            return false;
        }

        return true;
    }

    bool Renderer::choosePhysicalDevice()
    {
        uint32_t physicalDeviceCount = 0;
        VkResult result = vkEnumeratePhysicalDevices(mVkInstance, &physicalDeviceCount, nullptr);
        if (result != VK_SUCCESS)
        {
            ASSERT(false, "PhysicalDevices 쿼리 실패 resultCode(%d)", result);
        }

        std::vector<VkPhysicalDevice> physicalDevices(physicalDeviceCount);
        result = vkEnumeratePhysicalDevices(mVkInstance, &physicalDeviceCount, physicalDevices.data());
        if (result != VK_SUCCESS)
        {
            ASSERT(false, "PhysicalDevices 구성 실패 resultCode(%d)", result);
        }

        constexpr uint32_t DeviceTypeScoreTable[] =
        {
            0,
            3000,
            4000,
            2000,
            1000,
        };
        uint32_t highScore = 0;
        bool bSupportGraphicsQueueChosenDevice = false;
        for (const auto& physicalDevice : physicalDevices)
        {
            uint32_t score = 0;
            // MEMO: App이 선호하는 GPU 정보 및 요구하는 API 버전 정보를 확인하는 부분
            VkPhysicalDeviceProperties2 deviceProperties2{};
            deviceProperties2.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_PROPERTIES_2;
            vkGetPhysicalDeviceProperties2(physicalDevice, &deviceProperties2);

            score = DeviceTypeScoreTable[deviceProperties2.properties.deviceType];
            score += deviceProperties2.properties.apiVersion > VK_API_VERSION_1_3 ? 1000 : 0;
            score += deviceProperties2.properties.apiVersion > VK_API_VERSION_1_4 ? 1000 : 0;
            
            // MEMO: 다 얻어오기보다, 필수 요구사항을 검사할 대상들만 얻어와 처리하도록 한다
            VkPhysicalDeviceVulkan11Features deviceFeatures11{};
            deviceFeatures11.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_1_FEATURES;
            VkPhysicalDeviceVulkan12Features deviceFeatures12{};
            deviceFeatures12.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_2_FEATURES;
            deviceFeatures12.pNext = &deviceFeatures11;
            VkPhysicalDeviceVulkan13Features deviceFeatures13{};
            deviceFeatures13.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_3_FEATURES;
            deviceFeatures13.pNext = &deviceFeatures12;

            VkPhysicalDeviceFeatures2 deviceFeatures{};
            deviceFeatures.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_FEATURES_2;
            deviceFeatures.pNext = &deviceFeatures13;
            vkGetPhysicalDeviceFeatures2(physicalDevice, &deviceFeatures);

            if (deviceFeatures12.bufferDeviceAddress == false)
            {
                continue;
            }

            if (deviceFeatures12.descriptorIndexing == false)
            {
                continue;
            }

            if (deviceFeatures13.dynamicRendering == false)
            {
                continue;
            }

            if (deviceFeatures13.synchronization2 == false)
            {
                continue;
            }

            uint32_t queueFamilyCount = 0;
            vkGetPhysicalDeviceQueueFamilyProperties2(physicalDevice, &queueFamilyCount, nullptr);
            VkQueueFamilyProperties2 queueFamilyProperty{};
            queueFamilyProperty.sType = VK_STRUCTURE_TYPE_QUEUE_FAMILY_PROPERTIES_2;
            std::vector<VkQueueFamilyProperties2> queueFamilyProperties(queueFamilyCount, queueFamilyProperty);

            vkGetPhysicalDeviceQueueFamilyProperties2(physicalDevice, &queueFamilyCount, queueFamilyProperties.data());

            bool bSupportGraphicsQueue = false;
            VkBool32 isSupportSurface = VK_FALSE;
            for (uint32_t queueFamily = 0; queueFamily < queueFamilyProperties.size(); ++queueFamily)
            {
                if (queueFamilyProperties[queueFamily].queueFamilyProperties.queueFlags & VkQueueFlagBits::VK_QUEUE_GRAPHICS_BIT)
                {
                    result = vkGetPhysicalDeviceSurfaceSupportKHR(physicalDevice, queueFamily, mSurface, &isSupportSurface);
                    if (result != VK_SUCCESS)
                    {
                        ASSERT(false, "SurfaceSupport 조회 실패 resultCode(%d)", result);
                    }
                    bSupportGraphicsQueue = true;
                }
            }

            if (bSupportGraphicsQueue == false || isSupportSurface == VK_FALSE)
            {
                continue;
            }

            if (score > highScore)
            {
                highScore = score;
                mPhysicalDevice = physicalDevice;
                mPhysicalDeviceProperties = std::move(deviceProperties2);
                bSupportGraphicsQueueChosenDevice = bSupportGraphicsQueue;
            }
        }

        if (bSupportGraphicsQueueChosenDevice == false)
        {
            ASSERT(false, "선택된 GPU가 GraphicsQueue를 지원하지 않습니다.");
            return false;
        }

        if (mPhysicalDeviceProperties.properties.apiVersion < VK_API_VERSION_1_3)
        {
            ASSERT(false, "선택된 GPU가 요구하는 버전을 지원하지 않습니다.");
            return false;
        }

        VkHelper::SetSupportStagingUpload(mPhysicalDeviceProperties.properties.deviceType == VK_PHYSICAL_DEVICE_TYPE_DISCRETE_GPU);
        return true;
    }

    bool Renderer::createLogicalDevice()
    {
        uint32_t graphicsQueueIndex = UINT32_MAX;
        uint32_t queueFamilyCount = 0;
        vkGetPhysicalDeviceQueueFamilyProperties2(mPhysicalDevice, &queueFamilyCount, nullptr);

        VkQueueFamilyProperties2 queueFamilyProperty{};
        queueFamilyProperty.sType = VK_STRUCTURE_TYPE_QUEUE_FAMILY_PROPERTIES_2;
        std::vector<VkQueueFamilyProperties2> queueFamilyProperties(queueFamilyCount, queueFamilyProperty);
        vkGetPhysicalDeviceQueueFamilyProperties2(mPhysicalDevice, &queueFamilyCount, queueFamilyProperties.data());

        for (uint32_t queueFamily = 0; queueFamily < queueFamilyProperties.size(); ++queueFamily)
        {
            if (queueFamilyProperties[queueFamily].queueFamilyProperties.queueFlags & VkQueueFlagBits::VK_QUEUE_GRAPHICS_BIT)
            {
                graphicsQueueIndex = queueFamily;
            }
        }
        ASSERT(graphicsQueueIndex < UINT32_MAX, "QueueFamilyIndex 가 유효하지 않습니다.");

        uint32_t deviceExtensionCount = 0;
        VkResult result = vkEnumerateDeviceExtensionProperties(mPhysicalDevice, nullptr, &deviceExtensionCount, nullptr);
        if (result != VK_SUCCESS)
        {
            ASSERT(false, "PhysicalDevices DeviceExtension 쿼리 실패 resultCode(%d)", result);
        }

        std::vector<VkExtensionProperties> deviceExtensions(deviceExtensionCount);
        result = vkEnumerateDeviceExtensionProperties(mPhysicalDevice, nullptr, &deviceExtensionCount, deviceExtensions.data());
        if (result != VK_SUCCESS)
        {
            ASSERT(false, "PhysicalDevices DeviceExtension 구성 실패 resultCode(%d)", result);
        }

        std::vector<const char*> requiredDeviceExtensionNames;
        requiredDeviceExtensionNames.reserve(deviceExtensionCount);

        for (const auto& extension : deviceExtensions)
        {
            if (strcmp(extension.extensionName, VK_EXT_BUFFER_DEVICE_ADDRESS_EXTENSION_NAME) == 0)
            {
                continue;
            }
            requiredDeviceExtensionNames.push_back(extension.extensionName);
        }
        VkDeviceQueueCreateInfo queueCreateInfo{};
        queueCreateInfo.sType = VK_STRUCTURE_TYPE_DEVICE_QUEUE_CREATE_INFO;
        queueCreateInfo.queueFamilyIndex = graphicsQueueIndex;
        queueCreateInfo.queueCount = 1;
        float queuePriority = 0.5f;
        queueCreateInfo.pQueuePriorities = &queuePriority;

        mGraphicsQueueIndex = graphicsQueueIndex;

        VkPhysicalDeviceVulkan11Features deviceFeatures11{};
        deviceFeatures11.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_1_FEATURES;
        VkPhysicalDeviceVulkan12Features deviceFeatures12{};
        deviceFeatures12.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_2_FEATURES;
        deviceFeatures12.pNext = &deviceFeatures11;
        VkPhysicalDeviceVulkan13Features deviceFeatures13{};
        deviceFeatures13.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_3_FEATURES;
        deviceFeatures13.pNext = &deviceFeatures12;
    	VkPhysicalDeviceVulkan14Features deviceFeatures14{};
        deviceFeatures14.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_4_FEATURES;
        deviceFeatures14.pNext = &deviceFeatures13;

        VkPhysicalDeviceFeatures2 deviceFeatures{};
        deviceFeatures.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_FEATURES_2;
        deviceFeatures.pNext = &deviceFeatures14;
        vkGetPhysicalDeviceFeatures2(mPhysicalDevice, &deviceFeatures);


        VkDeviceCreateInfo deviceCreateInfo{
            VK_STRUCTURE_TYPE_DEVICE_CREATE_INFO,
            &deviceFeatures,
            0,
            1,
            &queueCreateInfo,
            0,
            nullptr,
            static_cast<uint32_t>(requiredDeviceExtensionNames.size()),
            requiredDeviceExtensionNames.data(),
            nullptr
        };

        result = vkCreateDevice(mPhysicalDevice, &deviceCreateInfo, nullptr, &mDevice);
        if (result != VK_SUCCESS)
        {
            ASSERT(false, "device 생성 실패 resultCode(%d)", result);
            return false;
        }

        VkDeviceQueueInfo2 deviceQueueInfo{};
        deviceQueueInfo.sType = VK_STRUCTURE_TYPE_DEVICE_QUEUE_INFO_2;
        deviceQueueInfo.queueFamilyIndex = graphicsQueueIndex;
        deviceQueueInfo.queueIndex = 0;

        vkGetDeviceQueue2(mDevice, &deviceQueueInfo, &mQueue);
        return true;
    }

    bool Renderer::createSwapChain(VkSwapchainKHR oldSwapchain)
    {

        VkPhysicalDeviceSurfaceInfo2KHR deviceSurfaceInfo{};
        deviceSurfaceInfo.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_SURFACE_INFO_2_KHR;
        deviceSurfaceInfo.surface = mSurface;

        uint32_t surfacePresentModeCount = 0;
        VkResult result = vkGetPhysicalDeviceSurfacePresentModesKHR(mPhysicalDevice, mSurface, &surfacePresentModeCount, nullptr);
        if (result != VK_SUCCESS)
        {
            ASSERT(false, "SurfacePresentModes 쿼리 실패 resultCode(%d)", result);
            return false;
        }

        std::vector<VkPresentModeKHR> surfacePresentModes(surfacePresentModeCount);
        result = vkGetPhysicalDeviceSurfacePresentModesKHR(mPhysicalDevice, mSurface, &surfacePresentModeCount, surfacePresentModes.data());
        if (result != VK_SUCCESS)
        {
            ASSERT(false, "SurfacePresentModes 구성 실패 resultCode(%d)", result);
            return false;
        }

        VkSwapchainCreateInfoKHR swapChainCreateInfo{};
        swapChainCreateInfo.sType = VK_STRUCTURE_TYPE_SWAPCHAIN_CREATE_INFO_KHR;
        swapChainCreateInfo.surface = mSurface;

        const std::vector<VkSurfaceFormatKHR> preferredFormats=
        {
            { VkFormat::VK_FORMAT_R8G8B8A8_SRGB, VK_COLOR_SPACE_SRGB_NONLINEAR_KHR},
            { VkFormat::VK_FORMAT_B8G8R8A8_SRGB, VK_COLOR_SPACE_SRGB_NONLINEAR_KHR},
            { VkFormat::VK_FORMAT_R8G8B8A8_UNORM, VK_COLOR_SPACE_SRGB_NONLINEAR_KHR},
        };
        VkSurfaceFormatKHR format;
        if (VkHelper::GetSupportSwapchainFormats(deviceSurfaceInfo, preferredFormats, format) == false)
        {
            return false;
        }

        swapChainCreateInfo.imageFormat = format.format;
        swapChainCreateInfo.imageColorSpace = format.colorSpace;

        mSurfaceFormat.format = swapChainCreateInfo.imageFormat;
        VkHelper::SetSwapchainImageFormat(swapChainCreateInfo.imageFormat);
        mSurfaceFormat.colorSpace = swapChainCreateInfo.imageColorSpace;

        swapChainCreateInfo.presentMode = VK_PRESENT_MODE_FIFO_KHR;
        for (const auto& mode : surfacePresentModes)
        {
            // MEMO: preferred mode
            if (mode == VK_PRESENT_MODE_FIFO_RELAXED_KHR)
            {
                swapChainCreateInfo.presentMode = mode;
            }
        }

        VkSurfaceCapabilitiesKHR surfaceCapabilities{};

        VkHelper::GetSurfaceCapabilities(mSurface, surfaceCapabilities);

        swapChainCreateInfo.minImageCount = std::max(surfaceCapabilities.minImageCount, static_cast<uint32_t>(sMaxFrameInFlightCount) + 1);
        if(surfaceCapabilities.maxImageCount > 0 && surfaceCapabilities.maxImageCount < swapChainCreateInfo.minImageCount)
        {
            swapChainCreateInfo.minImageCount = surfaceCapabilities.maxImageCount;
        }

        swapChainCreateInfo.imageExtent = mSwapChainExtent;

        swapChainCreateInfo.imageArrayLayers = 1;
        swapChainCreateInfo.imageUsage = VkImageUsageFlagBits::VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT;
        swapChainCreateInfo.imageSharingMode = VkSharingMode::VK_SHARING_MODE_EXCLUSIVE;
        swapChainCreateInfo.preTransform = surfaceCapabilities.currentTransform;
        swapChainCreateInfo.compositeAlpha = VK_COMPOSITE_ALPHA_OPAQUE_BIT_KHR;
        swapChainCreateInfo.clipped = VK_TRUE;
        swapChainCreateInfo.oldSwapchain = oldSwapchain;

        result = vkCreateSwapchainKHR(mDevice, &swapChainCreateInfo, nullptr, &mSwapChain);
        if (result != VK_SUCCESS)
        {
            ASSERT(false, "SwapChain 생성 실패 resultCode(%d)", result);
            return false;
        }

        ASSERT(mImages.empty(), "images가 비어있지 않습니다. (리소스를 재생성하고 있는 경우 처리가 필요)");
        uint32_t imageCount = 0;
        result = vkGetSwapchainImagesKHR(mDevice, mSwapChain, &imageCount, nullptr);
        if (result != VK_SUCCESS)
        {
            ASSERT(false, "SwapChain Images 쿼리 실패 resultCode(%d)", result);
            return false;
        }

        mImages.resize(imageCount);
        result = vkGetSwapchainImagesKHR(mDevice, mSwapChain, &imageCount, mImages.data());
        if (result != VK_SUCCESS)
        {
            ASSERT(false, "SwapChain Images 구성 실패 resultCode(%d)", result);
            return false;
        }

        return true;
    }

    bool Renderer::createImageViews()
    {
        ASSERT(mImageViews.empty(), "image views가 비어있지 않습니다. (리소스를 재생성하고 있는 경우 처리가 필요)");
        mImageViews.reserve(mImages.size());

        VkImageViewCreateInfo viewCreateInfo{};
        viewCreateInfo.sType = VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO;
        viewCreateInfo.viewType = VK_IMAGE_VIEW_TYPE_2D;
        viewCreateInfo.format = mSurfaceFormat.format;
        viewCreateInfo.components = {}; // VK_COMPONENT_SWIZZLE_IDENTITY
        viewCreateInfo.subresourceRange = { VK_IMAGE_ASPECT_COLOR_BIT, 0, 1, 0, 1 };

        for (const auto& image : mImages)
        {
            viewCreateInfo.image = image;

            VkImageView imageView{};
            const VkResult result = vkCreateImageView(mDevice, &viewCreateInfo, nullptr, &imageView);
            if (result != VK_SUCCESS)
            {
                ASSERT(false, "ImageView 생성 실패 resultCode(%d)", result);
                continue;
            }
            mImageViews.push_back(std::move(imageView));
        }
        return true;
    }

    bool Renderer::createSyncObjects()
    {
        VkSemaphoreCreateInfo semaphoreCreateInfo{};
        semaphoreCreateInfo.sType = VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO;

        mRenderFinishedSemaphores.resize(mImages.size());
        for (auto& semaphore: mRenderFinishedSemaphores)
        {
            const VkResult result = vkCreateSemaphore(mDevice, &semaphoreCreateInfo, nullptr, &semaphore);
            if (result != VK_SUCCESS)
            {
                ASSERT(false, "Semaphore(RenderFinished) 생성 실패 resultCode(%d)", result);
                return false;
            }
        }
        return true;
    }

    bool Renderer::createCommandPool(uint32_t queueFamilyIndex, VkCommandPoolCreateFlags flag, VkCommandPool& outCommandPool) const
    {
        VkCommandPoolCreateInfo commandPoolCreateInfo{};
        commandPoolCreateInfo.sType = VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO;
        commandPoolCreateInfo.queueFamilyIndex = queueFamilyIndex;
        commandPoolCreateInfo.flags = flag;

        const VkResult result = vkCreateCommandPool(mDevice, &commandPoolCreateInfo, nullptr, &outCommandPool);
        if(result != VK_SUCCESS)
        {
            ASSERT(false, "CommandPool 생성 실패 resultCode(%d)", result);
            return false;
        }
        return true;
    }

    bool Renderer::createCommandBuffers(VkCommandPool commandPool, uint32_t bufferCount, VkCommandBufferLevel level, VkCommandBuffer& outBuffers) const
    {
        VkCommandBufferAllocateInfo commandBufferAllocateInfo{};
        commandBufferAllocateInfo.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO;
        commandBufferAllocateInfo.commandPool = commandPool;
        commandBufferAllocateInfo.commandBufferCount = bufferCount;
        commandBufferAllocateInfo.level = level;

        const VkResult result = vkAllocateCommandBuffers(mDevice, &commandBufferAllocateInfo, &outBuffers);
        if (result != VK_SUCCESS)
        {
            ASSERT(false, "CommandBuffer 생성 실패 resultCode(%d)", result);
            return false;
        }
        return true;
    }

    bool Renderer::createDepthStencil()
    {
        const VkFormat depthStencilFormat = VkHelper::GetSupportImageFormat({ VK_FORMAT_D24_UNORM_S8_UINT, VK_FORMAT_D16_UNORM_S8_UINT }, VK_IMAGE_TILING_OPTIMAL, VK_FORMAT_FEATURE_DEPTH_STENCIL_ATTACHMENT_BIT);
        if(depthStencilFormat == VK_FORMAT_MAX_ENUM)
        {
            ASSERT(false, "DepthStencilView 생성 중 포멧 선정 실패. returnFormat(%d)", depthStencilFormat);
            return false;
        }
        mDepthStencil = new Image(mDevice, mVmaAllocator);
        mDepthStencil->Create(VK_IMAGE_LAYOUT_UNDEFINED, mGraphicsQueueIndex, VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT, { mSwapChainExtent.width, mSwapChainExtent.height, 1 }, 1, VK_IMAGE_TYPE_2D, depthStencilFormat, {}, VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT, true, VK_IMAGE_ASPECT_DEPTH_BIT | VK_IMAGE_ASPECT_STENCIL_BIT);

        if (mDepthStencil->GetImageView() == nullptr)
        {
            ASSERT(false, "DepthStencilView 생성 실패.");
            return false;
        }

        VkHelper::SetDepthStencilImageFormat(depthStencilFormat);
        return true;
    }

    bool Renderer::createVmaAllocator()
    {
        VmaAllocatorCreateInfo allocatorCreateInfo = {};
        allocatorCreateInfo.flags = VMA_ALLOCATOR_CREATE_EXT_MEMORY_BUDGET_BIT |
            VMA_ALLOCATOR_CREATE_KHR_MAINTENANCE4_BIT;
        allocatorCreateInfo.vulkanApiVersion = VkHelper::GetApiVersion();
        allocatorCreateInfo.instance = mVkInstance;
        allocatorCreateInfo.physicalDevice = mPhysicalDevice;
        allocatorCreateInfo.device = mDevice;
        // MEMO: 기본 블록 사이즈는 256mb로 이용. (바이트 단위)

        const VkResult result = vmaCreateAllocator(&allocatorCreateInfo, &mVmaAllocator);
        if(result != VK_SUCCESS)
        {
            ASSERT(false, "VmaAllocator 개체 생성 실패. result(%d)", result);
            return false;
        }
        return true;
    }

    void Renderer::setSurfaceExtent()
    {
        VkSurfaceCapabilitiesKHR surfaceCapabilities{};
        VkHelper::GetSurfaceCapabilities(mSurface, surfaceCapabilities);

        if (surfaceCapabilities.currentExtent.width == UINT_MAX && surfaceCapabilities.currentExtent.height == UINT_MAX)
        {
            mSwapChainExtent.width = std::clamp(static_cast<uint32_t>(mWindowWidth), surfaceCapabilities.minImageExtent.width, surfaceCapabilities.maxImageExtent.width);
            mSwapChainExtent.height = std::clamp(static_cast<uint32_t>(mWindowHeight), surfaceCapabilities.minImageExtent.height, surfaceCapabilities.maxImageExtent.height);
        }
        else
        {
            mSwapChainExtent = surfaceCapabilities.currentExtent;
        }
    }

    bool Renderer::recreateSwapchain()
    {
        setSurfaceExtent();

        // MEMO: 창이 최소화된 상태로 간주
        if (mSwapChainExtent.width == 0 || mSwapChainExtent.height == 0)
        {
            return false;
        }

        const uint32_t nowInFlightIndex = mFrameContext->GetNowInFlightIndex();

        mPendingImages[nowInFlightIndex].push_back(mDepthStencil);
        mDepthStencil = nullptr;

        mPendingSwapchainImageViews[nowInFlightIndex].insert(mPendingSwapchainImageViews[nowInFlightIndex].end(), mImageViews.begin(), mImageViews.end());
        mImageViews.clear();

        mPendingSemaphores[nowInFlightIndex].insert(mPendingSemaphores[nowInFlightIndex].end(), mRenderFinishedSemaphores.begin(), mRenderFinishedSemaphores.end());
        mRenderFinishedSemaphores.clear();

        const VkSwapchainKHR oldSwapchain = mSwapChain;
        mPendingSwapchains[nowInFlightIndex].push_back(mSwapChain);
        mSwapChain = nullptr;
        mImages.clear();

        if (createSwapChain(oldSwapchain) == false)
        {
            ASSERT(false, "swapchain 재생성 과정에 실패. - swapchain");
            return false;
        }

        if (createImageViews() == false)
        {
            ASSERT(false, "swapchain 재생성 과정에 실패. - imageViews");
            return false;
        }

        if (createSyncObjects() == false)
        {
            ASSERT(false, "swapchain 재생성 과정에 실패. - syncObjects");
            return false;
        }

        if (createDepthStencil() == false)
        {
            ASSERT(false, "swapchain 재생성 과정에 실패. - depthStencil");
            return false;
        }

        return true;
    }

    void Renderer::removePendingResources()
    {

        const uint32_t nowInFlightIndex = mFrameContext->GetNowInFlightIndex();

        for (auto& image : mPendingImages[nowInFlightIndex])
        {
            delete image;
            image = nullptr;
        }
        mPendingImages[nowInFlightIndex].clear();

        for (auto& imageView : mPendingSwapchainImageViews[nowInFlightIndex])
        {
            vkDestroyImageView(mDevice, imageView, nullptr);
            imageView = nullptr;
        }
        mPendingSwapchainImageViews[nowInFlightIndex].clear();

        for (auto& semaphore : mPendingSemaphores[nowInFlightIndex])
        {
            vkDestroySemaphore(mDevice, semaphore, nullptr);
            semaphore = nullptr;
        }
        mPendingSemaphores[nowInFlightIndex].clear();

        for (auto& swapchain : mPendingSwapchains[nowInFlightIndex])
        {
            vkDestroySwapchainKHR(mDevice, swapchain, nullptr);
            swapchain = nullptr;
        }
        mPendingSwapchains[nowInFlightIndex].clear();
    }

    void Renderer::removePendingObjects(uint32_t nowInFlightIndex)
    {
        for(auto removeObjInfo = mPendingRemoveObjects.begin(); removeObjInfo != mPendingRemoveObjects.end();)
        {
            if(nowInFlightIndex != removeObjInfo->first)
            {
                ++removeObjInfo;
                continue;
            }
            const auto& objectHandlesIt = mSubMeshHandlesByObject.find(removeObjInfo->second);
            ASSERT(objectHandlesIt != mSubMeshHandlesByObject.end(), "제거하려는 ID에 대한 핸들 정보가 없습니다. objectId(%u)", removeObjInfo->second);

            for(auto& subMeshHandles : objectHandlesIt->second)
            {
                mResourceManager->RemoveBufferData(subMeshHandles.SubMeshHash, renderer::Buffer::eDataType::Mesh);

                for (const auto& texHashIt : subMeshHandles.TextureHashes)
                {
                    mResourceManager->RemoveTexture(texHashIt.second);
                }
                subMeshHandles.TextureHashes.clear();

                for (const auto& descriptorSetIt : subMeshHandles.DescriptorSets)
                {
                    ASSERT(descriptorSetIt.second, "descriptorSet는 nullptr가 아니어야 합니다.");

                    mFrameContext->ReleaseUniformData(descriptorSetIt.second->GetOwnerObjectID());
                    mDescriptorAllocator->ReleaseSet(descriptorSetIt.second);
                }
                subMeshHandles.DescriptorSets.clear();

                for(const auto& pipelineIt : subMeshHandles.PipelineHashes)
                {
                    mResourceManager->RemovePipeline(pipelineIt.second);
                }
                subMeshHandles.PipelineHashes.clear();
            }

            mSubMeshHandlesByObject.erase(objectHandlesIt);

            removeObjInfo = mPendingRemoveObjects.erase(removeObjInfo);
        }
    }
}
