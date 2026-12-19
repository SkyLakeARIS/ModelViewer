#pragma once
#include <cstdint>
#include "../../Core/MathPrerequisites.h"

namespace renderer
{
    struct VertexPTN;
    struct VertexPT;
    struct VertexP;
    struct Mesh;

    class MeshGenerator
    {
    public:
        MeshGenerator() = delete;
        ~MeshGenerator() = delete;

        static void CreateSphere(uint16_t latLines, uint16_t lonLines, Mesh& outMesh, VertexP** const outVertices, uint32_t& outVertexCount, uint32_t** const outIndices, uint32_t& outIndexCount);
        static void CreateGrid(XMFLOAT2 startPoint, uint16_t horizontalLines, uint16_t verticalLines, float gapEachLine, Mesh& outMesh, VertexPTN** const outVertices, uint32_t& outVertexCount, uint32_t** const outIndices, uint32_t& outIndexCount);
        static void CreatePlane(Mesh& outMesh, VertexPT** const outVertices, uint32_t& outVertexCount, uint32_t** const outIndices, uint32_t& outIndexCount);
        // MEMO: origin is LeftTop of Rect(Screen)
        static void CreateScreenPlane(int16_t originX, int16_t originY, int16_t width, int16_t height, Mesh& outMesh);
        static void CreateNdcPlane(Mesh& outMesh);
    private:
        static void calcMeshBounds(const void* const vertices, uint32_t count, uint32_t stride, XMFLOAT3& outMinBound, XMFLOAT3& outMaxBound);
    public:
        static const int8_t* const VIRTUAL_ROOT_PATH;
    };
}
