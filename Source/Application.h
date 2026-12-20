#pragma once
#include "Renderer/Resources/Mesh.h"
#include "framework.h"
#include "Scene/ObjectBase.h"

namespace core
{
    class DirectInput;
}

class Window;

namespace scene
{
    class ObjectManager;
    class Light;
    class Camera;
}

namespace renderer
{
    class ResourceManager;
    class Loader;
    class Renderer;
    class ModelImporter;
}

class Application
{
public:

    Application();
    ~Application();

    bool InitializeWithWindows(_In_ HINSTANCE hInstance, _In_opt_ HINSTANCE hPrevInstance, _In_ LPWSTR lpCmdLine, _In_ int32_t nCmdShow);
    void Run();

private:
    bool initializeScene();
    bool initializeManagers();

    void processInput(double deltaTime);
    void updateScene();

    void renderScene();

    void addObject(const int8_t* const filePath, scene::eObjectType objectType);
private:
    static const uint32_t sResolutionValues[];
    static const char* sResolutionStrings[];
private:

    int16_t mWindowWidth;
    int16_t mWindowHeight;
    int32_t mResolutionIndex;
    int32_t mPrevResolutionIndex;
    int16_t mAppFrameRate;
    int16_t mAppFPS;
    XMINT2 mPickPoint;
    bool mbPickingEnabled;

    Window* mWindow;
    renderer::Mesh mNdcMeshDeferred;
    renderer::Loader* mLoader;
    int32_t mCurSubMeshIndexFocusModel;
    renderer::Renderer* mVkRenderer;
    renderer::ModelImporter* mImporter;
    scene::Camera* mCamera;
    scene::Light* mLight;
    scene::ObjectManager* mObjectManager;
    core::DirectInput* mDirectInput;
};
