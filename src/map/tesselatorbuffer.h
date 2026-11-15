#pragma once

#define VERTEX_BUFFER_VERTEX_SIZE 3
#define UV_BUFFER_UV_SIZE 4 // Floor first then ceiling

class TesselatorBuffer
{
public:
	void Init(GLfloat* vertices, GLfloat* uvs, u32 verticesSize, GLushort* indices, u32 indicesSize, RectF uvLimits);
	void BufferVertex(const float x, const float y, const float z, const float flooru, const float floorv, const float ceilingu, const float ceilingv);
	bool IsValid();

	static Vector2 CalculateFloorOrCeilingUV(Vector2 textureScale, Vector2 vertex, float unitsPerMeterForUV);

	u32 GetVertexIndex();
	u32 GetIndexIndex();

private:

	// These are given as parameters
	GLfloat* vertexBuffer = nullptr;
	// TODO Separate UV buffer because floor and ceiling can have different scale and offset and rotations
	GLfloat* uvBuffer = nullptr;
	GLushort* indexBuffer = nullptr;
	u32 vertexBufferSize = 0;
	u32 indexBufferSize = 0;
	RectF activeUVLimits;

	// Tesselation counting
	u32 vertexBufferVertexIndex = 0;
	u32 indexBufferIndex = 0;

};
