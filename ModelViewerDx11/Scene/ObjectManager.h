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
        void RemoveObjects();

    private:
        std::vector<ObjectBase*> mObjects;
        std::vector<ObjectBase*> mRecyclePool;
        renderer::ResourceManager* mResourceManager;
        renderer::DescriptorAllocator* mDescriptorAllocator;
    };
}
