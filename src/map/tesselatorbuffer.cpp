#include <mgdl.h>
#include "tesselatorbuffer.h"

void TesselatorBuffer::Init(GLfloat* vertices, GLfloat* uvs, u32 verticesSize, GLushort* indices, u32 indicesSize, RectF uvLimits)
{

	vertexBuffer = vertices;
	indexBuffer = indices;
    uvBuffer = uvs;
	vertexBufferSize = verticesSize;
	indexBufferSize = indicesSize;
    uvBufferSize = verticesSize * 2;
    activeUVLimits = uvLimits;

    vertexBufferVertexIndex = 0;
    indexBufferIndex = 0;
    mgdl_assert_print(indexBuffer != nullptr && vertexBuffer != nullptr && uvBuffer != nullptr, "Tesselator received null pointers for buffer addresses");
}

u32 TesselatorBuffer::GetIndexIndex()
{
	return indexBufferIndex;
}
u32 TesselatorBuffer::GetVertexIndex()
{
	return vertexBufferVertexIndex;
}

bool TesselatorBuffer::IsValid()
{
    mgdl_assert_print(indexBuffer != nullptr && vertexBuffer != nullptr && uvBuffer != nullptr, "Tesselator has no buffers set, cannot start polygon");
	return true;
}

/**
 * @brief Put a vertex in the output buffer and set the indice of it in index buffer
 */
void TesselatorBuffer::BufferVertex(const float x, const float y, const float z, const float flooru, const float floorv, const float ceilingu, const float ceilingv)
{
#ifdef TESS_DEBUG
    Log_InfoF("Buffer vertex got C(%.2f %.2f, %.2f), TX(%.2f, %.2f)\n", x, y, z, flooru, floorv);
#endif
    static const float tolerance = 0.9f; // Duke units are integers, so this can be quite large
    static const float uvTolerance = 0.1f; // This is way smaller because values usually are under 10
    // Is this vertex already in the buffer?
    bool found = false;
    GLushort index = 0;
    // Incoming vertex
    Vector2 V = Vector2New(x,z);
    Vector2 floor_TX = Vector2New(flooru,floorv);
    Vector2 ceiling_TX = Vector2New(ceilingu,ceilingv);
    for (int i = 0; i < vertexBufferVertexIndex; i++)
    {
        GLfloat* vertex = &vertexBuffer[i * VERTEX_BUFFER_VERTEX_SIZE];
        GLfloat* uv = &uvBuffer[i * UV_BUFFER_UV_SIZE];

        // Existing vertex
        Vector2 ex = Vector2New(vertex[0], vertex[2]);
        float d = Vector2Length( Vector2Subtract(ex, V));
        if (d < tolerance)
        {
#               ifdef TESS_DEBUG
                    Log_InfoF("Vertex tolerance hit at index %d\n", i);
#               endif
            Vector2 exTx = Vector2New(uv[0], uv[1]);
            float dtx = Vector2Length( Vector2Subtract(exTx, floor_TX));
            if (dtx < uvTolerance)
            {
#               ifdef TESS_DEBUG
                    Log_InfoF("UV tolerance hit at index %d\n", i);
#               endif
                found = true;
                index = i;
                break;
            }
        }
    }
    if (found)
    {
        if (indexBufferIndex < indexBufferSize)
        {
            indexBuffer[indexBufferIndex] = index;
            indexBufferIndex++;
        }
        else
        {
            indexBufferIndex++;
            Log_ErrorF("Tesselator ran out of space in the index buffer, needs at least %d indices\n", indexBufferIndex);
        }
    }
    else
    {
        //Log_InfoF("New vertex to index %d\n", vertexBufferVertexIndex);
        mgdl_assert_printf(vertexBufferSize > vertexBufferVertexIndex, "Tesselator ran out of space in vertex buffer: %u <= %u", vertexBufferSize, vertexBufferVertexIndex);
        GLfloat* vertex = &vertexBuffer[vertexBufferVertexIndex * VERTEX_BUFFER_VERTEX_SIZE];
        vertex[0] = x;
        vertex[1] = y;
        vertex[2] = z;

        GLfloat* uv = &uvBuffer[vertexBufferVertexIndex * UV_BUFFER_UV_SIZE];
        uv[0] = activeUVLimits.x + flooru * activeUVLimits.w;
        uv[1] = activeUVLimits.y + floorv * activeUVLimits.h;
        uv[2] = activeUVLimits.x + ceilingu * activeUVLimits.w;
        uv[3] = activeUVLimits.y + ceilingv * activeUVLimits.h;


        if (indexBufferIndex < indexBufferSize)
        {
            indexBuffer[indexBufferIndex] = vertexBufferVertexIndex;
            indexBufferIndex++;
        }
        else
        {
            indexBufferIndex++;
            Log_ErrorF("Tesselator ran out of space in the index buffer, needs at least %d indices\n", indexBufferIndex);
        }
        vertexBufferVertexIndex += 1;
    }
}

/*
 * @brief Calculate the uv coordinates of a floor or ceiling vertex in a sector
 * @param textureScale The uv is multiplied by this.
 */
Vector2 TesselatorBuffer::CalculateFloorOrCeilingUV(Vector2 textureScale, Vector2 vertex, float unitsPerMeterForUV)
{
    //return Vector2New((minTexCoord.x + tx)/unitsPerMeterForUV, (minTexCoord.y + tz)/unitsPerMeterForUV);

    // The position is the UV directly
    // In DOOM the the floor and ceiling textures are treated as 64x64
    return Vector2New((vertex.x*textureScale.x)/unitsPerMeterForUV, (vertex.y*textureScale.y)/unitsPerMeterForUV);
}
