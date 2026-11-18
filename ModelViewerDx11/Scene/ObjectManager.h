#pragma once
#include <vector>

namespace renderer
{
    class DescriptorAllocator;
    class ResourceManager;
}

namespace scene
{
    struct UpdateParam;
    class ObjectBase;

    class ObjectManager
    {
    public:
        ObjectManager(renderer::Renderer* const renderer);
        ~ObjectManager();

        void UpdateObjects(const UpdateParam& updateInfo) const;
        void SubmitCommands(renderer::Renderer& renderer, bool bShadowPass) const;

        void AddObject(ObjectBase* const object);
        // FIXME: 아직은 각 object들을 식별할 수단이 없으므로 전체 제거 테스트하고, 식별자 만들기.
        void AddPendingObjects();
        void RemoveObjects();
    private:
        void removeObjects();
    private:
        std::vector<ObjectBase*> mObjects;
        std::vector<ObjectBase*> mFreeObjects;
        std::vector<std::vector<ObjectBase*>> mPendingObjects;
        renderer::Renderer* mRenderer;
        renderer::ResourceManager* mResourceManager;
        renderer::DescriptorAllocator* mDescriptorAllocator;
    };
}
