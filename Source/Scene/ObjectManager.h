#pragma once
#include <map>
#include <vector>
#include "../Renderer/Renderer.h"
#include "../Renderer/Importer/ImportedModelData.h"


namespace scene
{
    class ObjectManager;

    class ObjectUploadListener : public renderer::IObjectUploadListener
    {
    public:
        ObjectUploadListener(ObjectManager* const objectManager, ObjectID objectID);
        ~ObjectUploadListener() override;

        void OnCompleteUpload(std::vector<renderer::MeshDataUploadResult>& uploadResults) const override;
    private:
        ObjectID mObjectID;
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
        ObjectManager();
        ~ObjectManager();

        void UpdateObjects(const UpdateParam& updateInfo) const;
        void SubmitCommands(renderer::Renderer& renderer, bool bShadowPass) const;
        void SubmitCommands(std::vector<renderer::RenderPacket>& outRenderPackets) const;

        void CreateObject(eObjectType type, renderer::ImportedModelContainer& importedMeshes, ObjectID& outId);
        void AddObject(ObjectID objectID, std::vector<renderer::MeshDataUploadResult>& uploadResults);
        void RemoveObject(ObjectID id);

        void PickObject(const XMINT2& pickPoint, const XMINT2& resolution, const XMFLOAT3& cameraPosition, const XMMATRIX& viewProjMatrixInv, ObjectID& outObjectId);
    private:
        void createObject(ObjectBase** const outObject, eObjectType type);
    private:
        static ObjectID sObjectIdCounter;
    private:
        std::vector<ObjectBase*> mObjects;
        std::map<eObjectType, std::vector<ObjectBase*>> mFreeObjects;
        std::map<ObjectID, PendingAddObjectEntry> mPendingAddObjects;
    };
}
