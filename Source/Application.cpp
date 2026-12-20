#include "Application.h"
#include <string>
#include "Window.h"
#include "Core/Input.h"
#include "Core/Timer.h"
#include "imgui_impl_vulkan.h"
#include "imgui_impl_win32.h"
#include "Renderer/FrameContext.h"
#include "Renderer/Loader.h"
#include "Renderer/Renderer.h"
#include "Renderer/Importer/ModelImporter.h"
#include "Renderer/Resources/ResourceManager.h"
#include "Scene/Camera.h"
#include "Scene/Light.h"
#include "Scene/ObjectManager.h"
#include "Scene/ObjectBase.h"
#include "Util/Macro.h"

const uint32_t Application::sResolutionValues[] =
{
    (1280<<16)|(720),
    (1920<<16)|(1080)
};

const char* Application::sResolutionStrings[] =
{
    "1280*720",
    "1920*1080"
};

Application::Application()
    : mWindowWidth(1280)
    , mWindowHeight(720)
    , mResolutionIndex(0)
    , mPrevResolutionIndex(-1)
    , mAppFrameRate(120)
    , mAppFPS(0)
    , mPickPoint()
    , mbPickingEnabled(false)
    , mWindow(nullptr)
    , mNdcMeshDeferred{}
    , mLoader(nullptr)
    , mCurSubMeshIndexFocusModel(0)
    , mVkRenderer(nullptr)
    , mImporter(nullptr)
    , mCamera(nullptr)
    , mLight(nullptr)
    , mObjectManager(nullptr)
    , mDirectInput(nullptr)
{
    mImporter = new renderer::ModelImporter();
}

Application::~Application()
{
    mVkRenderer->WaitForDevice();
    delete mObjectManager;
    delete mLoader;
    mDirectInput->Release();
    delete mDirectInput;
    mDirectInput = nullptr;
    delete mImporter;
    delete mLight;
    delete mCamera;

    delete mWindow;
    delete mVkRenderer;
}

bool Application::InitializeWithWindows(HINSTANCE hInstance, HINSTANCE hPrevInstance, LPWSTR lpCmdLine,
                                          int32_t nCmdShow)
{
    UNREFERENCED_PARAMETER(hPrevInstance);
    UNREFERENCED_PARAMETER(lpCmdLine);

    mWindow = new Window(hInstance);

    mWindow->RegisterWindowClass();

    const HWND handleWindow = mWindow->MakeWindow(mWindowWidth, mWindowHeight);
    if (!handleWindow)
    {
        return false;
    }

    mWindow->DisplayWindow(nCmdShow);
    mWindow->RefreshWindow();

    mVkRenderer = new renderer::Renderer();
    if (!(mVkRenderer->initializeWithVulkan(handleWindow, hInstance, mWindowWidth, mWindowHeight, mWindow->GetAppNameA())))
    {
        ASSERT(false, "Fail to initialize shaders");
        return false;
    }

    if (mVkRenderer->initializeImGuiWithVulkan(mWindow->GetHandle()) == false)
    {
        return false;
    }

    mDirectInput = new core::DirectInput(hInstance, handleWindow, mWindowWidth, mWindowHeight);
    if (FAILED(mDirectInput->Initialize()))
    {
        ASSERT(false, "모델데이터 초기화 실패 SetupGeometry");
        return false;
    }
    mImporter->Initialize();

    return true;
}

void Application::Run()
{

    if(!initializeManagers())
    {
        return;
    }

    if(!initializeScene())
    {
        return;
    }

    const float RenderIntervalTime = 1000.0f / static_cast<float>(mAppFrameRate);

    core::Timer::Tick();
    // MEMO: 첫 프레임이 안정적으로 돌도록 함. 프로그램 내에서 FrameTime이 일관되도록
    double lastFrameTime = core::Timer::GetNowMS();
    double lastFPSTime = core::Timer::GetNowMS();
    int16_t frameCount = 0;
    while (true)
    {
        if (mWindow->ProcessMessages())
        {
            break;
        }

        core::Timer::Tick();

        const double startTime = core::Timer::GetNowMS();
        double deltaTime = startTime - lastFrameTime;
        // MEMO: 디버거 대응. deltaTime이 너무 크면 시간을 재조정한다.
        if (deltaTime > 100.0)
        {
            deltaTime = RenderIntervalTime;
        }

        if (RenderIntervalTime > deltaTime)
        {
            YieldProcessor();
            continue;
        }

        lastFrameTime = startTime;


        if (mVkRenderer->ReadyForFrame() == false)
        {
            continue;
        }

        mObjectManager->RemovePendingObjects();
        mVkRenderer->GetResourceManager()->RemovePendingResources();
        mVkRenderer->GetFrameContext()->RemovePendingResources();
        mVkRenderer->ProcessPendingObjects();
        mVkRenderer->BeginRender();

        processInput(deltaTime);
        updateScene();


        renderScene();

        mVkRenderer->EndRender();

        mVkRenderer->SubmitCommands();
        mVkRenderer->Present();

        mVkRenderer->GetResourceManager()->CollectOldResources();
        mVkRenderer->GetFrameContext()->CollectOldResources();
        mVkRenderer->CountFrame();
        ++frameCount;
        if (startTime - lastFPSTime >= 1000.0)
        {
            OutputDebugString(L"Render FPS : ");
            OutputDebugString(std::to_wstring(frameCount).c_str());
            OutputDebugString(L"\n");
            lastFPSTime += 1000.0;
            mAppFPS = frameCount;
            frameCount = 0;
        }
    }
}


bool Application::initializeScene()
{
    core::Timer::Initialize();

    mCamera = new scene::Camera(
        XMVectorSet(0.0f, 10.0f, -15.0f, 0.0f)
        , XMVectorSet(0.0f, 10.0f, 0.0f, 0.0f)
        , XMVectorSet(0.0f, 1.0f, 0.0f, 0.0f),
        mWindowWidth,
        mWindowHeight);

    const int8_t* const modelFilePath = reinterpret_cast<const int8_t*>("../../../SampleAssets/Models/unagi.fbx");
    renderer::ImportedModelContainer characterModelContainer;
    if(mLoader->Load(modelFilePath, characterModelContainer) == false)
    {
        return false;
    }

    HashID characterID;
    mObjectManager->CreateObject(scene::eObjectType::Model, characterModelContainer, characterID);
    for (auto& subMeshUpload : characterModelContainer.SubMeshesUpload)
    {
        subMeshUpload.ObjectID = characterID;
    }

    mVkRenderer->AddObject(characterModelContainer.SubMeshesUpload, new scene::ObjectUploadListener(mObjectManager, characterID));

    renderer::ImportedModelContainer skyModelContainer;
    if(mLoader->LoadSkybox(skyModelContainer) == false)
    {
        return false;
    }

    HashID skyboxID;
    mObjectManager->CreateObject(scene::eObjectType::Sky, skyModelContainer, skyboxID);
    for (auto& subMeshUpload : skyModelContainer.SubMeshesUpload)
    {
        subMeshUpload.ObjectID = skyboxID;
    }
    mVkRenderer->AddObject(skyModelContainer.SubMeshesUpload, new scene::ObjectUploadListener(mObjectManager, skyboxID));

    const XMFLOAT3 lightPosition = XMFLOAT3(30.0f, 20.0f, 50.0f);
    const XMFLOAT3 lightLookAt = {};
    const XMVECTOR vLightPosition = XMLoadFloat3(&lightPosition);
    const XMVECTOR vLightLookAt = XMLoadFloat3(&lightLookAt);
    XMFLOAT3 lightDir;
    XMStoreFloat3(&lightDir, vLightLookAt - vLightPosition);
    mLight = new scene::Light(lightPosition, lightDir, XMFLOAT3(1.0f, 1.0f, 1.0f), 0.1f, 500.0f);
    mLight->Update();

    renderer::ImportedModelContainer lightModelContainer;
    if (mLoader->LoadBillboard(lightModelContainer) == false)
    {
        return false;
    }

    HashID lightIconID;
    mObjectManager->CreateObject(scene::eObjectType::Billboard, lightModelContainer, lightIconID);
    for (auto& subMeshUpload : lightModelContainer.SubMeshesUpload)
    {
        subMeshUpload.ObjectID = lightIconID;
    }
    mVkRenderer->AddObject(lightModelContainer.SubMeshesUpload, new scene::ObjectUploadListener(mObjectManager, lightIconID));

    renderer::ImportedModelContainer floorModelContainer;
    if (mLoader->LoadFloor(floorModelContainer) == false)
    {
        return false;
    }

    HashID floorID;
    mObjectManager->CreateObject(scene::eObjectType::Floor, floorModelContainer, floorID);
    for (auto& subMeshUpload : floorModelContainer.SubMeshesUpload)
    {
        subMeshUpload.ObjectID = floorID;
    }
    mVkRenderer->AddObject(floorModelContainer.SubMeshesUpload, new scene::ObjectUploadListener(mObjectManager, floorID));
    return true;
}

bool Application::initializeManagers()
{
    if(mVkRenderer->initializeManagers() == false)
    {
        return false;
    }
    mLoader = new renderer::Loader(mImporter, mVkRenderer);
    mObjectManager = new scene::ObjectManager(mVkRenderer);
    return true;
}

void Application::processInput(double deltaTime)
{
    bool bLmbPressed = false;
    bool bRmbPressed = false;
    mDirectInput->UpdateInput(bLmbPressed, bRmbPressed);

    /*
     *  direct input ver
     */

    const unsigned char* gKeyboard = mDirectInput->GetKeyboardPress();

    if(gKeyboard[DIK_LALT] & 0x80)
    {
        if (ImGui::GetIO().WantCaptureKeyboard || ImGui::GetIO().WantCaptureMouse)
        {
            return;
        }
    }

    if (bLmbPressed && gKeyboard[DIK_LALT] & 0x80)
    {
        mDirectInput->GetMousePosition(mPickPoint.x, mPickPoint.y);
        mbPickingEnabled = mPickPoint.x >= 0 && mPickPoint.y >= 0;
    }

    if (!(mDirectInput->GetControlMode() & static_cast<uint32_t>(core::eControlFlags::KEYBOARD_MOVEMENT_MODE)))
    {
        int mouseX = 0;
        int mouseY = 0;
        mDirectInput->GetMouseDeltaPosition(mouseX, mouseY);
        if (!(mouseX == 0 && mouseY == 0))
        {
            constexpr float KEYBOARD_SPEED = 0.1f;
            mCamera->RotateAxis(XMConvertToRadians(static_cast<float>(mouseX)) * static_cast<float>(deltaTime) * KEYBOARD_SPEED, XMConvertToRadians(static_cast<float>(mouseY)) * static_cast<float>(deltaTime) * KEYBOARD_SPEED);
        }
    }
    else
    {
        constexpr float MOUSE_SPEED = 10.0f;
        if (gKeyboard[DIK_W] & 0x80)
        {
            mCamera->RotateAxis(0.0f, XMConvertToRadians(-(MOUSE_SPEED * static_cast<float>(deltaTime))));
        }

        if (gKeyboard[DIK_S] & 0x80)
        {
            mCamera->RotateAxis(0.0f, XMConvertToRadians(MOUSE_SPEED * static_cast<float>(deltaTime)));
        }
        if (gKeyboard[DIK_A] & 0x80)
        {
            mCamera->RotateAxis(XMConvertToRadians(-(MOUSE_SPEED * static_cast<float>(deltaTime))), 0.0f);
        }

        if (gKeyboard[DIK_D] & 0x80)
        {
            mCamera->RotateAxis(XMConvertToRadians(MOUSE_SPEED * static_cast<float>(deltaTime)), 0.0f);
        }
    }

    // 마우스 휠 처리 이전에 임시용.
    // 카메라와 물체간의 거리 조절(구체 크기 확대/축소)
    constexpr float MOVEMENT_SPEED = 0.01f;
    if (gKeyboard[DIK_Q] & 0x80)
    {
        mCamera->AddRadiusSphere(static_cast<float>(deltaTime * MOVEMENT_SPEED));
    }

    if (gKeyboard[DIK_E] & 0x80)
    {
        mCamera->AddRadiusSphere(static_cast<float>(-deltaTime * MOVEMENT_SPEED));
    }

    // 키보드<-> 마우스 조작 전환
    static bool bPressCKey = false;
    if (!(gKeyboard[DIK_C] & 0x80) && bPressCKey)
    {
        mDirectInput->SetControlMode(static_cast<uint32_t>(core::eControlFlags::KEYBOARD_MOVEMENT_MODE));
    }
    bPressCKey = gKeyboard[DIK_C] & 0x80;

    if (gKeyboard[DIK_Z] & 0x80)
    {
        mCamera->AddHeight(static_cast<float>(-deltaTime) * MOVEMENT_SPEED);
    }

    if (gKeyboard[DIK_X] & 0x80)
    {
        mCamera->AddHeight(static_cast<float>(deltaTime) * MOVEMENT_SPEED);
    }

    if (gKeyboard[DIK_ESCAPE] & 0x80)
    {
        SendMessage(mWindow->GetHandle(), WM_DESTROY, 0, 0);
    }

    if(mResolutionIndex != mPrevResolutionIndex)
    {
        const int32_t width = static_cast<int32_t>(sResolutionValues[mResolutionIndex]) >> 16;
        const int32_t height = static_cast<int32_t>(sResolutionValues[mResolutionIndex] & 0xffff);
        (void)SetWindowPos(mWindow->GetHandle(), nullptr, 0, 0, width, height, SWP_NOMOVE | SWP_NOZORDER);
        mPrevResolutionIndex = mResolutionIndex;
        mWindowWidth = static_cast<int16_t>(width);
        mWindowHeight = static_cast<int16_t>(height);
    }
}

void Application::updateScene()
{
    const XMINT2 resolution = mVkRenderer->GetSwapchainExtent();
    mCamera->ChangeResolution(resolution);
    mCamera->Update();
    renderer::PerFrameUniformBlock perFrameUniformBlock{};
    perFrameUniformBlock.MatViewProj = XMMatrixTranspose(mCamera->GetViewProjectionMatrix());
    perFrameUniformBlock.MatLightViewProj = XMMatrixTranspose(mLight->GetViewProjMatrix());
    perFrameUniformBlock.CameraPosition = mCamera->GetCameraPositionFloat();
    perFrameUniformBlock.vLightColor = mLight->GetColor();
    perFrameUniformBlock.vLightDir= mLight->GetDirection();

    const XMMATRIX uiProjMat = mCamera->GetOrthographicMatrix();
    perFrameUniformBlock.MatOrthographic = XMMatrixTranspose(uiProjMat);

    mVkRenderer->UpdateScene(perFrameUniformBlock);
    const XMFLOAT3 cameraPosition = mCamera->GetCameraPositionFloat();
    const XMMATRIX cameraViewMatrix = mCamera->GetViewMatrix();
    const XMFLOAT3 lightPosition = mLight->GetPosition();
    const scene::UpdateParam updateParam
    {
        &cameraPosition,
        &cameraViewMatrix,
        &lightPosition,
    };
    mObjectManager->UpdateObjects(updateParam);

    if(mbPickingEnabled)
    {
        uint32_t objectId = 0;
        mObjectManager->PickObject(mPickPoint, resolution, mCamera->GetEye(), mCamera->GetViewProjectionMatrixInverse(), objectId);
        mbPickingEnabled = false;
    }
}

void Application::renderScene()
{
    mVkRenderer->RenderScene();
    mVkRenderer->BeginShadowPass();
    mObjectManager->SubmitCommands(*mVkRenderer, true);
    mVkRenderer->EndShadowPass();

    mVkRenderer->BeginMainPass();
    mObjectManager->SubmitCommands(*mVkRenderer, false);
    mVkRenderer->EndMainPass();

    mVkRenderer->BeginUiPass();
    ImGui::Begin("FpsCounter", nullptr,ImGuiWindowFlags_AlwaysAutoResize);
    ImGui::Text("FPS(%hd)", mAppFPS);
    ImGui::End();
    
    ImGui::Begin("Resolutions", nullptr, ImGuiWindowFlags_AlwaysAutoResize);
    ImGui::Combo("Resolutions", &mResolutionIndex, sResolutionStrings, std::size(sResolutionStrings), 2);
    ImGui::End();
    mVkRenderer->EndUiPass();
}
