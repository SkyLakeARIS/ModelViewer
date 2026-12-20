#include "ModelImporter.h"
#include <filesystem>
#include <map>
#include <set>
#include "ImportedModelData.h"
#include "../../Util/Macro.h"
#include "../../Util/Util.h"
#include "../Resources/VertexType.h"
#include <Windows.h>
namespace renderer
{

    const int8_t* const ModelImporter::TEXTURE_FILE_PATH_A = reinterpret_cast<const int8_t*>("../../../SampleAssets/Textures/");
    const int8_t* const ModelImporter::TEXTURE_FILE_EXTENSION_A = reinterpret_cast<const int8_t*>(".png");
    const int8_t ModelImporter::NORMAL_TEXTURE_FILE_SUFFIX_A = ('N');

    ModelImporter::ModelImporter()
        : mFbxManager(nullptr)
        , mImporter(nullptr)
        , mFbxScene(nullptr)
        , mSetting(nullptr)
    {
    }

    ModelImporter::~ModelImporter()
    {
        Release();
    }

    void ModelImporter::Initialize()
    {
        mFbxManager = FbxManager::Create();

        mSetting = FbxIOSettings::Create(mFbxManager, IOSROOT);
        mFbxManager->SetIOSettings(mSetting);

        mImporter = FbxImporter::Create(mFbxManager, "myImporter");
    }

    void ModelImporter::Release()
    {
        if (mFbxManager)
        {
            mFbxManager->Destroy();
        }
        mFbxScene = nullptr;
        mImporter = nullptr;
        mSetting = nullptr;
        mFbxManager = nullptr;
    }

    void ModelImporter::LoadFbxModel(const int8_t* const fileName, HashID& outModelHash, ImportedModelContainer& outModelContainer)
    {
        if (!mImporter->Initialize(reinterpret_cast<const char*>(fileName), -1, mFbxManager->GetIOSettings()))
        {
            int8_t str[util::MAX_STRING_LENGTH] = {};
            sprintf_s(reinterpret_cast<char*>(str), util::MAX_STRING_LENGTH, "\n\n\n\nERROR : %s\n\n\n\n", mImporter->GetStatus().GetErrorString());
            OutputDebugStringA(reinterpret_cast<LPCSTR>(str));
            ASSERT(false, "fbxImporter file initialization failed. fileName(%hs)", fileName);
            return;
        }

        const HashID modelHash = util::GetDjb2Hash(fileName);
        ImportedModelContainer modelContainer = {};
        mFbxScene = FbxScene::Create(mFbxManager, "myScene");

        mImporter->Import(mFbxScene);

        FbxNode* rootNode = mFbxScene->GetRootNode();

        std::vector<FbxNode*> nodes;
        nodes.reserve(16);
        preprocess(nullptr, rootNode, nodes);

        modelContainer.SubMeshes.reserve(nodes.size());
        modelContainer.SubMeshesUpload.reserve(nodes.size());

        // MEMO: parseMesh에서 SubModelHash를 구할 때 ModelHash를 사용하므로 먼저 세팅
        modelContainer.ModelHash = modelHash;
        const int32_t fileNameLength = static_cast<int32_t>(strlen(reinterpret_cast<const char*>(fileName)));
        ASSERT(fileNameLength < util::MAX_NAME_LENGTH, "파일 이름이 버퍼 사이즈보다 큽니다. 파일 이름을 줄이거나, util의 Length 상수 조정이 필요합니다. fileNameLength(%d)", fileNameLength);
        (void)memcpy(modelContainer.MeshName, fileName, fileNameLength + 1);

        parseMesh(nodes, modelContainer);

        parseTextureInfo(nodes, modelContainer);

        parseMaterial(nodes, modelContainer);

        outModelContainer = std::move(modelContainer);
        outModelHash = modelHash;
        mImporter->Destroy();
    }

    void ModelImporter::preprocess(FbxNode* parent, FbxNode* current, std::vector<FbxNode*>& outNodes)
    {
        if (current->GetCamera() || current->GetLight())
        {
            return;
        }

        if (current->GetMesh())
        {
            bool bExist = false;
            for (const FbxNode* const node : outNodes)
            {
                if (node == current)
                {
                    bExist = true;
                }
            }

            if (!bExist)
            {
                outNodes.push_back(current);
            }
        }

        size_t numChild = current->GetChildCount();
        for (size_t child = 0; child < numChild; ++child)
        {
            preprocess(current, current->GetChild(child), outNodes);
        }
    }

    void ModelImporter::parseMesh(std::vector<FbxNode*>& outNodes, ImportedModelContainer& outModelContainer)
    {
        std::set<int> vertexDuplicationCheck;
        std::map<int, int> indexMap;
        FbxVector4 minBound = {DBL_MAX, DBL_MAX , DBL_MAX , DBL_MAX };
        FbxVector4 maxBound = { -DBL_MAX, -DBL_MAX , -DBL_MAX ,-DBL_MAX };

        // 이전에 구성한 메시를 가지는 노드들을 순회.
        for (size_t nodeIndex = 0; nodeIndex < outNodes.size(); ++nodeIndex)
        {
            vertexDuplicationCheck.clear();
            indexMap.clear();
            FbxMesh* currentMesh = outNodes[nodeIndex]->GetMesh(); // mesh
            ImportedMeshData newMeshData = {};
            ImportedMeshDataUpload newMeshDataUpload = {};

            FbxVector4 minMeshBound;
            FbxVector4 maxMeshBound;
            FbxVector4 center;
            FbxTime time;
            outNodes[nodeIndex]->EvaluateGlobalBoundingBoxMinMaxCenter(minMeshBound, maxMeshBound, center, time);
            minBound[0] = std::min<double>(minBound[0], minMeshBound[0]);
            minBound[1] = std::min<double>(minBound[1], minMeshBound[2]);
            minBound[2] = std::min<double>(minBound[2], minMeshBound[1]);

            maxBound[0] = std::max<double>(maxBound[0], maxMeshBound[0]);
            maxBound[1] = std::max<double>(maxBound[1], maxMeshBound[2]);
            maxBound[2] = std::max<double>(maxBound[2], maxMeshBound[1]);
#ifdef _DEBUG
            size_t numConverted = 0;
            const int32_t meshNameLengthDebug = static_cast<int32_t>(strlen(currentMesh->GetName()));
            wchar_t* meshNameDebugOutput = new wchar_t[meshNameLengthDebug+1];

            (void)mbstowcs_s(&numConverted, meshNameDebugOutput, meshNameLengthDebug+1, currentMesh->GetName(), meshNameLengthDebug);

            OutputDebugStringW(meshNameDebugOutput);

            delete[] meshNameDebugOutput;
            meshNameDebugOutput = nullptr;

            ASSERT(numConverted <= meshNameLengthDebug + 1, "버퍼 초과");
            ASSERT(numConverted > 0, "복사된 문자가 없음.");
#endif
            const int32_t meshNameLength = static_cast<int32_t>(strlen(currentMesh->GetName()));
            ASSERT(meshNameLength < util::MAX_NAME_LENGTH, "MeshName too long.");
            memcpy(newMeshData.MeshName, currentMesh->GetName(), meshNameLength + 1);
            memcpy(newMeshDataUpload.SubMeshName, currentMesh->GetName(), meshNameLength + 1);

            newMeshData.SubModelHash = util::GetDjb2Hash(newMeshData.MeshName, outModelContainer.ModelHash);
            newMeshDataUpload.SubModelHash = newMeshData.SubModelHash;
            newMeshDataUpload.VertexFormatSize = sizeof(VertexPTN);
            newMeshDataUpload.IndexFormatSize = sizeof(uint32_t);

            // 메시가 가지는 모든 정점들의 위치 배열
            FbxVector4* allVertexPos = currentMesh->GetControlPoints();

            const int32_t indexCount = currentMesh->GetPolygonVertexCount();
            ASSERT(indexCount > 0, "indexCount is not over 0  indexCount(%d)", indexCount);
            newMeshDataUpload.IndexBuffer = new uint8_t[indexCount * sizeof(uint32_t)];
            const int32_t vertexCount = currentMesh->GetControlPointsCount();
            ASSERT(vertexCount > 0, "vertexCount is not over 0  vertexCount(%d)", vertexCount);
            newMeshDataUpload.VertexBuffer = new uint8_t[vertexCount * sizeof(VertexPTN)];

            // 메시가 가지는 폴리곤 수.
            size_t numPoly = currentMesh->GetPolygonCount();
            for (size_t polyIndex = 0; polyIndex < numPoly; ++polyIndex)
            {

                // 폴리곤의 구성단위 수(삼각형 || 사각형)
                size_t numVertexInPoly = currentMesh->GetPolygonSize(polyIndex);

                // 폴리곤을 구성하는 삼각형의 개수를 구함.
                // 폴리곤의 구성은 삼각형뿐만 아니라 사각형 등과 같은 형태도 될 수 있음.
                // 따라서 사각형인 경우(==삼각형 두개)도 대응할 수 있도록 한다.
                // 삼각형으로 분해한다고도 볼 수 있을 듯.
                size_t numFaceInPoly = numVertexInPoly - 2;
                for (size_t faceIndex = 0; faceIndex < numFaceInPoly; ++faceIndex)
                {
                    // 이 부분. 참고 자료에는 max와 dx는 서로 다른 방향으로 인덱스가 배치된다 했는데,
                    // 현재 가지고 있는 fbx파일은 어느 모델링 툴을 사용했는지 불분명하기 때문에 특정시켜 구현 불가.
                    // 하지만 일단 구현은 참고자료와 동일하게 했다.
                    // 만약에 파일에 좌표계의 형식이 기록되어 있고, sdk가 읽을 수 있다면 한번 해보는 것도 좋을 듯.
                    // 참고: https://dlemrcnd.tistory.com/85
                    size_t indexListOfTriangle[3] = { 0, faceIndex + 2, faceIndex + 1 };

                    // indexListOfTriangle에 따른 삼각형 하나의 인덱스를 돌면서 정점의 필요한 정보들을 얻어온다.
                    // 한번에 3개의 점 -> for문으로 하나씩
                    int indexOfVertex = 0;
                    FbxVector4 normalIndex;
                    renderer::VertexPTN vertexInfo = {};
                    for (size_t index = 0; index < 3; ++index)
                    {
                        indexOfVertex = currentMesh->GetPolygonVertex(polyIndex, indexListOfTriangle[index]);

                        // 폴리곤 기준으로 진행하므로 인덱스 리스트를 사용하려면 중복처리를 해야한다.
                        // 이미 처리한 버텍스이면 건너뛴다.
                        if (vertexDuplicationCheck.find(indexOfVertex) == vertexDuplicationCheck.end())
                        {
                            vertexDuplicationCheck.insert(indexOfVertex);

                            currentMesh->GetPolygonVertexNormal(polyIndex, indexListOfTriangle[index], normalIndex);

                            /*
                             *  position
                             */
                            FbxVector4 position = allVertexPos[indexOfVertex].mData;
                            vertexInfo.Position.x = position[0];
                            vertexInfo.Position.y = position[2];
                            vertexInfo.Position.z = position[1];

                            /*
                             *  normal
                             */
                            FbxVector4 normal = normalIndex.mData;
                            vertexInfo.Normal.x = normal[0];
                            vertexInfo.Normal.y = normal[2];
                            vertexInfo.Normal.z = normal[1];

                            /*
                             *  texture coord
                             */
                            double* uv = nullptr;
                            // 텍스처를 가진 메시만
                            vertexInfo.TexCoord.x = 0.0f;
                            vertexInfo.TexCoord.y = 0.0f;
                            if (currentMesh->GetElementUVCount() > 0)
                            {
                                FbxGeometryElementUV* texture = currentMesh->GetElementUV(0);

                                uv = texture->GetDirectArray().GetAt(indexOfVertex).mData;

                                vertexInfo.TexCoord.x = uv[0];
                                vertexInfo.TexCoord.y = 1.0f - uv[1];
                            }
                            // indexlist 구성을 위한 vertexCount와 통합 버퍼로 인한 CursorIndex 가 다르게 동작해야 하는 문제.
                            indexMap.insert(std::make_pair(indexOfVertex, newMeshDataUpload.VertexCount));
                            (void)memcpy(newMeshDataUpload.VertexBuffer + (newMeshDataUpload.VertexCount * sizeof(VertexPTN)), &vertexInfo, sizeof(VertexPTN));
                            ++newMeshDataUpload.VertexCount;
                        } // if end
                    }

                }
            }  // object set end

            /*
            *  index list
            */
            for (size_t polyIndex = 0; polyIndex < numPoly; ++polyIndex)
            {
                size_t numVertexInPoly = currentMesh->GetPolygonSize(polyIndex);
                size_t numFaceInPoly = numVertexInPoly - 2;
                for (size_t faceIndex = 0; faceIndex < numFaceInPoly; ++faceIndex)
                {
                    size_t indexListOfTriangle[3] = { 0, faceIndex + 2, faceIndex + 1 };

                    // MAP과 비교하여 실제 버텍스에 따른 벡터내의 순서를 얻어와 인덱스 리스트 구성.
                    for (size_t index = 0; index < 3; ++index)
                    {
                        int indexOfVertex = currentMesh->GetPolygonVertex(polyIndex, indexListOfTriangle[index]);
                        auto resultIter = indexMap.find(indexOfVertex);
                        if (resultIter == indexMap.end())
                        {
                            ASSERT(false, "map 구성 과정에 누락된 버텍스가 있음.");
                        }
                        const uint32_t vertexIndex = resultIter->second;
                        (void)memcpy(newMeshDataUpload.IndexBuffer + (newMeshDataUpload.IndexCount * sizeof(uint32_t)), &vertexIndex, sizeof(uint32_t));
                        ++newMeshDataUpload.IndexCount;
                    }
                }
            }

            newMeshData.MinBound = XMFLOAT3(minBound.mData[0], minBound.mData[1], minBound.mData[2]);
            newMeshData.MaxBound = XMFLOAT3(maxBound.mData[0], maxBound.mData[1], maxBound.mData[2]);
            outModelContainer.SubMeshes.emplace_back(std::move(newMeshData));
            outModelContainer.SubMeshesUpload.emplace_back(std::move(newMeshDataUpload));
        }
    }

    void ModelImporter::parseTextureInfo(std::vector<FbxNode*>& outNodes, ImportedModelContainer& outModelContainer)
    {
        OutputDebugStringA("========== Texture Info Extraction start ==========\n");

        for (size_t nodeIndex = 0; nodeIndex < outNodes.size(); ++nodeIndex)
        {
            FbxNode* const currentNode = outNodes[nodeIndex];

            for (size_t materialIndex = 0; materialIndex < currentNode->GetSrcObjectCount<FbxSurfaceMaterial>(); ++materialIndex)
            {
                FbxSurfaceMaterial* const material = currentNode->GetSrcObject<FbxSurfaceMaterial>(materialIndex);

                if (material == nullptr)
                {
                    OutputDebugStringA("material is nullptr");
                    continue;
                }

                FbxProperty property = material->FindProperty(FbxSurfaceMaterial::sDiffuse);

                size_t layerTextureCount = property.GetSrcObjectCount<FbxLayeredTexture>();
                if (layerTextureCount > 0)
                {
                    OutputDebugStringA("Get Texture from layered\n");

                    for (size_t layerIndex = 0; layerIndex < layerTextureCount; ++layerIndex)
                    {
                        FbxLayeredTexture* const layeredTexture = FbxCast<FbxLayeredTexture>(property.GetSrcObject<FbxLayeredTexture>(layerIndex));

                        for (size_t textureIndex = 0; textureIndex < layeredTexture->GetSrcObjectCount<FbxTexture>(); ++textureIndex)
                        {
                            FbxFileTexture* const texture = FbxCast<FbxFileTexture>(layeredTexture->GetSrcObject< FbxFileTexture>(textureIndex));
                            OutputDebugStringA(texture->GetName());
                            OutputDebugStringA("\n");
                        }
                    }
                }
                else
                {
                    OutputDebugStringA("Get Texture Direct\n");

                    const int textureCount = property.GetSrcObjectCount<FbxTexture>();
                    ASSERT(textureCount == 1, "다중 텍스처 대응 필요");

                    for (int j = 0; j < textureCount; j++)
                    {
                        FbxFileTexture* const texture = FbxCast<FbxFileTexture>(property.GetSrcObject<FbxFileTexture>(j));

                        if (texture)
                        {
                            OutputDebugStringA(texture->GetName());
                            OutputDebugStringA("\n");

                            FbxString fileNameWithoutExtension = FbxPathUtils::GetFileName(texture->GetName(), false);

                            // MEMO: 직접 작업하지 않는 이상 로드한 텍스쳐를 diffuse/normal/... 종류를 구분할 수 없음.
                            // 우선 가지고 있는 fbx 기준으로 하드코드한다.
                            if (fileNameWithoutExtension.Find("_D") > 0)
                            {
                                int8_t filePath[util::MAX_PATH_LENGTH] = {};
                                (void)sprintf_s(reinterpret_cast<char* const>(filePath), util::MAX_PATH_LENGTH, "%s%s%s", reinterpret_cast<const char*>(TEXTURE_FILE_PATH_A), fileNameWithoutExtension.Buffer(), reinterpret_cast<const char*>(TEXTURE_FILE_EXTENSION_A));

                                std::filesystem::path fileChecker(reinterpret_cast<const char*>(filePath));
                                if(std::filesystem::exists(fileChecker))
                                {
                                    memcpy(outModelContainer.SubMeshesUpload[nodeIndex].Textures[static_cast<int32_t>(eTextureType::Diffuse)].FilePath, filePath, util::MAX_PATH_LENGTH);
                                    outModelContainer.SubMeshesUpload[nodeIndex].Textures[static_cast<int32_t>(eTextureType::Diffuse)].TextureType = eTextureType::Diffuse;
                                }
                            }

                            int8_t nameNormalTex[util::MAX_PATH_LENGTH] = {};
                            const int32_t srcFileNameLen = fileNameWithoutExtension.GetLen();

                            ASSERT(srcFileNameLen < util::MAX_PATH_LENGTH, "srcFileNameLen too long. srcFileNameLen(%d)", srcFileNameLen);

                            memcpy(nameNormalTex, fileNameWithoutExtension.Buffer(), srcFileNameLen);
                            nameNormalTex[srcFileNameLen - 1] = NORMAL_TEXTURE_FILE_SUFFIX_A;

                            int8_t pathNormalTex[util::MAX_PATH_LENGTH] = {};
                            (void)sprintf_s(reinterpret_cast<char* const>(pathNormalTex), util::MAX_PATH_LENGTH, "%s%s%s", reinterpret_cast<const char*>(TEXTURE_FILE_PATH_A), nameNormalTex, reinterpret_cast<const char*>(TEXTURE_FILE_EXTENSION_A));

                            std::filesystem::path fileChecker(reinterpret_cast<const char*>(pathNormalTex));
                            if (std::filesystem::exists(fileChecker))
                            {
                                outModelContainer.SubMeshesUpload[nodeIndex].Textures[static_cast<int32_t>(eTextureType::Normal)].TextureType = eTextureType::Normal;

                                memcpy(outModelContainer.SubMeshesUpload[nodeIndex].Textures[static_cast<int32_t>(eTextureType::Normal)].FilePath, pathNormalTex, util::MAX_PATH_LENGTH);
                            }
                        }
                        else
                        {
                            OutputDebugStringA("texture not found : set default texture");
                            OutputDebugStringA("\n");
                            ASSERT(false, "default texture에 대한 처리를 하지 않음.");
                        }

                        /* FbxProperty p = texture1->RootProperty.Find("Filename");
                         OutputDebugStringA(p.Get<FbxString>());*/
                    }
                }
            }
        }

        OutputDebugStringA("========== Texture Info Extraction end==========\n");
    }

    const FbxImplementation* ModelImporter::LookForImplementation(FbxSurfaceMaterial* pMaterial)
    {
        const FbxImplementation* lImplementation = nullptr;
        if (!lImplementation) lImplementation = GetImplementation(pMaterial, FBXSDK_IMPLEMENTATION_CGFX);
        if (!lImplementation) lImplementation = GetImplementation(pMaterial, FBXSDK_IMPLEMENTATION_HLSL);
        if (!lImplementation) lImplementation = GetImplementation(pMaterial, FBXSDK_IMPLEMENTATION_SFX);
        if (!lImplementation) lImplementation = GetImplementation(pMaterial, FBXSDK_IMPLEMENTATION_OGS);
        if (!lImplementation) lImplementation = GetImplementation(pMaterial, FBXSDK_IMPLEMENTATION_SSSL);
        return lImplementation;
    }

    void ModelImporter::parseMaterial(std::vector<FbxNode*>& outNodes, ImportedModelContainer& outModelContainer)
    {
        for (size_t nodeIndex = 0; nodeIndex < outNodes.size(); ++nodeIndex)
        {
            FbxNode* const lNode = outNodes[nodeIndex];
            int lMaterialCount = lNode->GetMaterialCount();

            if (lMaterialCount > 0)
            {
                FbxPropertyT<FbxDouble3> lKFbxDouble3;
                FbxPropertyT<FbxDouble> lKFbxDouble1;
                FbxColor theColor;
                for (int lCount = 0; lCount < lMaterialCount; lCount++)
                {
                    DisplayInt("        Material ", lCount);
                    FbxSurfaceMaterial* lMaterial = lNode->GetMaterial(lCount);
                    //Get the implementation to see if it's a hardware shader.
                    DisplayString("            Name: \"", (char*)lMaterial->GetName(), "\"");
                    const FbxImplementation* lImplementation = LookForImplementation(lMaterial);
                    if (lImplementation)
                    {
                        const FbxBindingTable* lRootTable = lImplementation->GetRootTable();
                        FbxString lFileName = lRootTable->DescAbsoluteURL.Get();
                        FbxString lTechniqueName = lRootTable->DescTAG.Get();
                        const FbxBindingTable* lTable = lImplementation->GetRootTable();
                        size_t lEntryNum = lTable->GetEntryCount();
                        for (int i = 0; i < (int)lEntryNum; ++i)
                        {
                            const FbxBindingTableEntry& lEntry = lTable->GetEntry(i);
                            const char* lEntrySrcType = lEntry.GetEntryType(true);
                            FbxProperty lFbxProp;
                            FbxString lTest = lEntry.GetSource();
                            DisplayString("            Entry: ", lTest.Buffer());
                            if (strcmp(FbxPropertyEntryView::sEntryType, lEntrySrcType) == 0)
                            {
                                lFbxProp = lMaterial->FindPropertyHierarchical(lEntry.GetSource());
                                if (!lFbxProp.IsValid())
                                {
                                    lFbxProp = lMaterial->RootProperty.FindHierarchical(lEntry.GetSource());
                                }
                            }
                            else if (strcmp(FbxConstantEntryView::sEntryType, lEntrySrcType) == 0)
                            {
                                lFbxProp = lImplementation->GetConstants().FindHierarchical(lEntry.GetSource());
                            }
                            if (lFbxProp.IsValid())
                            {
                                if (lFbxProp.GetSrcObjectCount<FbxTexture>() > 0)
                                {
                                    //do what you want with the textures
                                    for (int j = 0; j < lFbxProp.GetSrcObjectCount<FbxFileTexture>(); ++j)
                                    {
                                        FbxFileTexture* lTex = lFbxProp.GetSrcObject<FbxFileTexture>(j);
                                        DisplayString("           File Texture: ", lTex->GetFileName());
                                    }
                                    for (int j = 0; j < lFbxProp.GetSrcObjectCount<FbxLayeredTexture>(); ++j)
                                    {
                                        FbxLayeredTexture* lTex = lFbxProp.GetSrcObject<FbxLayeredTexture>(j);
                                        DisplayString("        Layered Texture: ", lTex->GetName());
                                    }
                                    for (int j = 0; j < lFbxProp.GetSrcObjectCount<FbxProceduralTexture>(); ++j)
                                    {
                                        FbxProceduralTexture* lTex = lFbxProp.GetSrcObject<FbxProceduralTexture>(j);
                                        DisplayString("     Procedural Texture: ", lTex->GetName());
                                    }
                                }
                                else
                                {
                                    FbxDataType lFbxType = lFbxProp.GetPropertyDataType();
                                    FbxString blah = lFbxType.GetName();
                                    if (FbxBoolDT == lFbxType)
                                    {
                                        DisplayBool("                Bool: ", lFbxProp.Get<FbxBool>());
                                    }
                                    else if (FbxIntDT == lFbxType || FbxEnumDT == lFbxType)
                                    {
                                        DisplayInt("                Int: ", lFbxProp.Get<FbxInt>());
                                    }
                                    else if (FbxFloatDT == lFbxType)
                                    {
                                        DisplayDouble("                Float: ", lFbxProp.Get<FbxFloat>());
                                    }
                                    else if (FbxDoubleDT == lFbxType)
                                    {
                                        DisplayDouble("                Double: ", lFbxProp.Get<FbxDouble>());
                                    }
                                    else if (FbxStringDT == lFbxType
                                        || FbxUrlDT == lFbxType
                                        || FbxXRefUrlDT == lFbxType)
                                    {
                                        DisplayString("                String: ", lFbxProp.Get<FbxString>().Buffer());
                                    }
                                    else if (FbxDouble2DT == lFbxType)
                                    {
                                        FbxDouble2 lDouble2 = lFbxProp.Get<FbxDouble2>();
                                        FbxVector2 lVect;
                                        lVect[0] = lDouble2[0];
                                        lVect[1] = lDouble2[1];
                                        Display2DVector("                2D vector: ", lVect);
                                    }
                                    else if (FbxDouble3DT == lFbxType || FbxColor3DT == lFbxType)
                                    {
                                        FbxDouble3 lDouble3 = lFbxProp.Get<FbxDouble3>();
                                        FbxVector4 lVect;
                                        lVect[0] = lDouble3[0];
                                        lVect[1] = lDouble3[1];
                                        lVect[2] = lDouble3[2];
                                        Display3DVector("                3D vector: ", lVect);
                                    }
                                    else if (FbxDouble4DT == lFbxType || FbxColor4DT == lFbxType)
                                    {
                                        FbxDouble4 lDouble4 = lFbxProp.Get<FbxDouble4>();
                                        FbxVector4 lVect;
                                        lVect[0] = lDouble4[0];
                                        lVect[1] = lDouble4[1];
                                        lVect[2] = lDouble4[2];
                                        lVect[3] = lDouble4[3];
                                        Display4DVector("                4D vector: ", lVect);
                                    }
                                    else if (FbxDouble4x4DT == lFbxType)
                                    {
                                        FbxDouble4x4 lDouble44 = lFbxProp.Get<FbxDouble4x4>();
                                        for (int j = 0; j < 4; ++j)
                                        {
                                            FbxVector4 lVect;
                                            lVect[0] = lDouble44[j][0];
                                            lVect[1] = lDouble44[j][1];
                                            lVect[2] = lDouble44[j][2];
                                            lVect[3] = lDouble44[j][3];
                                            Display4DVector("                4x4D vector: ", lVect);
                                        }
                                    }
                                }
                            }
                        }
                    }
                    else if (lMaterial->GetClassId().Is(FbxSurfacePhong::ClassId))
                    {
                        // We found a Phong material.  Display its properties.
                        // Display the Ambient Color
                        lKFbxDouble3 = ((FbxSurfacePhong*)lMaterial)->Diffuse;
                        outModelContainer.SubMeshes[nodeIndex].MaterialParam.Diffuse.x = lKFbxDouble3.Get()[0];
                        outModelContainer.SubMeshes[nodeIndex].MaterialParam.Diffuse.y = lKFbxDouble3.Get()[1];
                        outModelContainer.SubMeshes[nodeIndex].MaterialParam.Diffuse.z = lKFbxDouble3.Get()[2];

                        lKFbxDouble3 = ((FbxSurfacePhong*)lMaterial)->Ambient;
                        outModelContainer.SubMeshes[nodeIndex].MaterialParam.Ambient.x = lKFbxDouble3.Get()[0];
                        outModelContainer.SubMeshes[nodeIndex].MaterialParam.Ambient.y = lKFbxDouble3.Get()[1];
                        outModelContainer.SubMeshes[nodeIndex].MaterialParam.Ambient.z = lKFbxDouble3.Get()[2];

                        lKFbxDouble3 = ((FbxSurfacePhong*)lMaterial)->Specular;
                        outModelContainer.SubMeshes[nodeIndex].MaterialParam.Specular.x = lKFbxDouble3.Get()[0];
                        outModelContainer.SubMeshes[nodeIndex].MaterialParam.Specular.y = lKFbxDouble3.Get()[1];
                        outModelContainer.SubMeshes[nodeIndex].MaterialParam.Specular.z = lKFbxDouble3.Get()[2];

                        lKFbxDouble3 = ((FbxSurfacePhong*)lMaterial)->Emissive;
                        outModelContainer.SubMeshes[nodeIndex].MaterialParam.Emissive.x = lKFbxDouble3.Get()[0];
                        outModelContainer.SubMeshes[nodeIndex].MaterialParam.Emissive.y = lKFbxDouble3.Get()[1];
                        outModelContainer.SubMeshes[nodeIndex].MaterialParam.Emissive.z = lKFbxDouble3.Get()[2];

                        //Opacity is Transparency factor now
                        lKFbxDouble1 = ((FbxSurfacePhong*)lMaterial)->TransparencyFactor;
                        outModelContainer.SubMeshes[nodeIndex].MaterialParam.Opacity = 1.0 - lKFbxDouble1.Get();

                        lKFbxDouble1 = ((FbxSurfacePhong*)lMaterial)->Shininess;
                        outModelContainer.SubMeshes[nodeIndex].MaterialParam.Shininess = lKFbxDouble1.Get();

                        //// Display the Reflectivity
                        lKFbxDouble1 = ((FbxSurfacePhong*)lMaterial)->ReflectionFactor;
                        outModelContainer.SubMeshes[nodeIndex].MaterialParam.Reflectivity = lKFbxDouble1.Get();

                    }
                    else if (lMaterial->GetClassId().Is(FbxSurfaceLambert::ClassId))
                    {
                        // We found a Lambert material. Display its properties.
                        // Display the Ambient Color
                        lKFbxDouble3 = ((FbxSurfaceLambert*)lMaterial)->Ambient;
                        theColor.Set(lKFbxDouble3.Get()[0], lKFbxDouble3.Get()[1], lKFbxDouble3.Get()[2]);
                        DisplayColor("            Ambient: ", theColor);
                        // Display the Diffuse Color
                        lKFbxDouble3 = ((FbxSurfaceLambert*)lMaterial)->Diffuse;
                        theColor.Set(lKFbxDouble3.Get()[0], lKFbxDouble3.Get()[1], lKFbxDouble3.Get()[2]);
                        DisplayColor("            Diffuse: ", theColor);
                        // Display the Emissive
                        lKFbxDouble3 = ((FbxSurfaceLambert*)lMaterial)->Emissive;
                        theColor.Set(lKFbxDouble3.Get()[0], lKFbxDouble3.Get()[1], lKFbxDouble3.Get()[2]);
                        DisplayColor("            Emissive: ", theColor);
                        // Display the Opacity
                        lKFbxDouble1 = ((FbxSurfaceLambert*)lMaterial)->TransparencyFactor;
                        DisplayDouble("            Opacity: ", 1.0 - lKFbxDouble1.Get());
                    }
                    else
                        DisplayString("Unknown type of Material");
                    FbxPropertyT<FbxString> lString;
                    lString = lMaterial->ShadingModel;
                    DisplayString("            Shading Model: ", lString.Get().Buffer());
                    DisplayString("");
                }
            }
        }
    }

    void ModelImporter::DisplayString(const char* pHeader, const char* pValue /* = "" */, const char* pSuffix /* = "" */)
    {
        FbxString lString;
        lString = pHeader;
        lString += pValue;
        lString += pSuffix;
        lString += "\n";
        PrintString(lString);
    }

    void ModelImporter::DisplayBool(const char* pHeader, bool pValue, const char* pSuffix /* = "" */)
    {
        FbxString lString;
        lString = pHeader;
        lString += pValue ? "true" : "false";
        lString += pSuffix;
        lString += "\n";
        PrintString(lString);
    }

    void ModelImporter::DisplayInt(const char* pHeader, int pValue, const char* pSuffix /* = "" */)
    {
        FbxString lString;
        lString = pHeader;
        lString += pValue;
        lString += pSuffix;
        lString += "\n";
        PrintString(lString);
    }

    void ModelImporter::DisplayDouble(const char* pHeader, double pValue, const char* pSuffix /* = "" */)
    {
        FbxString lString;
        FbxString lFloatValue = (float)pValue;
        lFloatValue = pValue <= -HUGE_VAL ? "-INFINITY" : lFloatValue.Buffer();
        lFloatValue = pValue >= HUGE_VAL ? "INFINITY" : lFloatValue.Buffer();
        lString = pHeader;
        lString += lFloatValue;
        lString += pSuffix;
        lString += "\n";
        PrintString(lString);
    }

    void ModelImporter::Display2DVector(const char* pHeader, FbxVector2 pValue, const char* pSuffix  /* = "" */)
    {
        FbxString lString;
        FbxString lFloatValue1 = (float)pValue[0];
        FbxString lFloatValue2 = (float)pValue[1];
        lFloatValue1 = pValue[0] <= -HUGE_VAL ? "-INFINITY" : lFloatValue1.Buffer();
        lFloatValue1 = pValue[0] >= HUGE_VAL ? "INFINITY" : lFloatValue1.Buffer();
        lFloatValue2 = pValue[1] <= -HUGE_VAL ? "-INFINITY" : lFloatValue2.Buffer();
        lFloatValue2 = pValue[1] >= HUGE_VAL ? "INFINITY" : lFloatValue2.Buffer();
        lString = pHeader;
        lString += lFloatValue1;
        lString += ", ";
        lString += lFloatValue2;
        lString += pSuffix;
        lString += "\n";
        PrintString(lString);
    }

    void ModelImporter::Display3DVector(const char* pHeader, FbxVector4 pValue, const char* pSuffix /* = "" */)
    {
        FbxString lString;
        FbxString lFloatValue1 = (float)pValue[0];
        FbxString lFloatValue2 = (float)pValue[1];
        FbxString lFloatValue3 = (float)pValue[2];
        lFloatValue1 = pValue[0] <= -HUGE_VAL ? "-INFINITY" : lFloatValue1.Buffer();
        lFloatValue1 = pValue[0] >= HUGE_VAL ? "INFINITY" : lFloatValue1.Buffer();
        lFloatValue2 = pValue[1] <= -HUGE_VAL ? "-INFINITY" : lFloatValue2.Buffer();
        lFloatValue2 = pValue[1] >= HUGE_VAL ? "INFINITY" : lFloatValue2.Buffer();
        lFloatValue3 = pValue[2] <= -HUGE_VAL ? "-INFINITY" : lFloatValue3.Buffer();
        lFloatValue3 = pValue[2] >= HUGE_VAL ? "INFINITY" : lFloatValue3.Buffer();
        lString = pHeader;
        lString += lFloatValue1;
        lString += ", ";
        lString += lFloatValue2;
        lString += ", ";
        lString += lFloatValue3;
        lString += pSuffix;
        lString += "\n";
        PrintString(lString);
    }

    void ModelImporter::Display4DVector(const char* pHeader, FbxVector4 pValue, const char* pSuffix /* = "" */)
    {
        FbxString lString;
        FbxString lFloatValue1 = (float)pValue[0];
        FbxString lFloatValue2 = (float)pValue[1];
        FbxString lFloatValue3 = (float)pValue[2];
        FbxString lFloatValue4 = (float)pValue[3];
        lFloatValue1 = pValue[0] <= -HUGE_VAL ? "-INFINITY" : lFloatValue1.Buffer();
        lFloatValue1 = pValue[0] >= HUGE_VAL ? "INFINITY" : lFloatValue1.Buffer();
        lFloatValue2 = pValue[1] <= -HUGE_VAL ? "-INFINITY" : lFloatValue2.Buffer();
        lFloatValue2 = pValue[1] >= HUGE_VAL ? "INFINITY" : lFloatValue2.Buffer();
        lFloatValue3 = pValue[2] <= -HUGE_VAL ? "-INFINITY" : lFloatValue3.Buffer();
        lFloatValue3 = pValue[2] >= HUGE_VAL ? "INFINITY" : lFloatValue3.Buffer();
        lFloatValue4 = pValue[3] <= -HUGE_VAL ? "-INFINITY" : lFloatValue4.Buffer();
        lFloatValue4 = pValue[3] >= HUGE_VAL ? "INFINITY" : lFloatValue4.Buffer();
        lString = pHeader;
        lString += lFloatValue1;
        lString += ", ";
        lString += lFloatValue2;
        lString += ", ";
        lString += lFloatValue3;
        lString += ", ";
        lString += lFloatValue4;
        lString += pSuffix;
        lString += "\n";
        PrintString(lString);
    }

    void ModelImporter::DisplayColor(const char* pHeader, FbxColor pValue, const char* pSuffix /* = "" */)
    {
        FbxString lString;
        lString = pHeader;
        lString += (float)pValue.mRed;
        lString += " (red), ";
        lString += (float)pValue.mGreen;
        lString += " (green), ";
        lString += (float)pValue.mBlue;
        lString += " (blue)";
        lString += pSuffix;
        lString += "\n";
        PrintString(lString);
    }

    void ModelImporter::PrintString(FbxString& pString)
    {
        bool lReplaced = pString.ReplaceAll("%", "%%");
        FBX_ASSERT(lReplaced == false);
        OutputDebugStringA(pString.Buffer());
    }
}
