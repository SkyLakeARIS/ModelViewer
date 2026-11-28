#pragma once
#include "../Core/MathPrerequisites.h"
#include <vector>

namespace renderer
{
    class Renderer;
}

namespace scene
{
    enum class eObjectType;
    struct UpdateParam;
    class ObjectBase;

    class ObjectManager
    {
    public:
        ObjectManager(renderer::Renderer* const renderer);
        ~ObjectManager();

        void UpdateObjects(const UpdateParam& updateInfo) const;
        void SubmitCommands(renderer::Renderer& renderer, bool bShadowPass) const;

        void CreateObject(ObjectBase** const outObject, eObjectType type);
        void AddObject(ObjectBase* const object);
        void RemoveObject(uint32_t id);
        void RemovePendingObjects();

        void PickObject(const XMINT2& pickPoint, const XMINT2& resolution, const XMFLOAT3& cameraPosition, const XMMATRIX& viewProjMatrixInv, uint32_t& outObjectId);
    private:
        void removeObjects();
    private:
        static uint32_t sObjectIdCounter;
    private:
        std::vector<ObjectBase*> mObjects;
        std::vector<ObjectBase*> mFreeObjects;
        std::vector<std::vector<ObjectBase*>> mPendingObjects;
        renderer::Renderer* mRenderer;
    };
}
