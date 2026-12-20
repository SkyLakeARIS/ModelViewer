#pragma once
#include <map>
#include "../Core/MathPrerequisites.h"
#include <vector>
#include "../Renderer/Renderer.h"
#include "../Renderer/Importer/ImportedModelData.h"
#include "../Renderer/Resources/Mesh.h"

namespace renderer
{
    struct MeshDataUploadResult;
    class Renderer;
}

namespace scene
{
    class ObjectManager;

    class ObjectUploadListener : public renderer::IObjectUploadListener
    {
    public:
        ObjectUploadListener(ObjectManager* const objectManager, HashID objectID);
        ~ObjectUploadListener() override;

        void OnCompleteUpload(std::vector<renderer::MeshDataUploadResult>& uploadResults) const override;
    private:
        HashID mObjectID;
        ObjectManager * mObjectManager;
    };
    enum class eObjectType;
    struct UpdateParam;
    class ObjectBase;

    class ObjectManager
    {
    private:
        struct PendingAddObjectEntry
        {
            renderer::Mesh Mesh;
            ObjectBase* Object;
        };
    public:
        ObjectManager(renderer::Renderer* const renderer);
        ~ObjectManager();

        void UpdateObjects(const UpdateParam& updateInfo) const;
        void SubmitCommands(renderer::Renderer& renderer, bool bShadowPass) const;

        void CreateObject(ObjectBase** const outObject, eObjectType type);
        void CreateObject(eObjectType type, const renderer::ImportedModelContainer& importedMeshes, HashID& outId);
        void AddObject(HashID objectID, std::vector<renderer::MeshDataUploadResult>& uploadResults);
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
        std::map<HashID, PendingAddObjectEntry> mPendingAddObjects;
        renderer::Renderer* mRenderer;
    };
}
