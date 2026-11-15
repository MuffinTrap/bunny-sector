#pragma once
#include "bunny-sector-types.h"
#include "bunny-sector-items.h"
#include <mgdl.h>

// Abstract map file
class Actor;
class ActorPool;

struct Tesselator_BufferIndices;
struct MapFloorVertexData
{
    // Store floor vertices of each sector to buffer
    // This buffer needs to hold all the vertices of every floor
    GLfloat* floorBuffer = nullptr; // All vertices of all floors: 3 position
    GLfloat* uvBuffer = nullptr; // 2 uv + 2uv
    static const u16 FLOOR_BUFFER_VERTEX_SIZE = 3; ///< How many floats per vertex
    static const u16 FLOOR_BUFFER_UV_SIZE = 4; ///< How many floats per vertex
    u16 floorBufferSizeVertices = 0;

    GLushort* floorIndexBuffer = nullptr; // All indices of all floors
    u32 floorIndexBufferSize = 0;

    Tesselator_BufferIndices* floorStartIndices = nullptr; // Buffer end indices of each floor in vertex and index buffers: NOTE First floor starts at indices (0,0)
};
typedef struct MapFloorVertexData MapFloorVertexData;

void MapFloorVertexData_AddPolygon(MapFloorVertexData* floorData, int sectorIndex, Tesselator_BufferIndices indicesBefore, Tesselator_BufferIndices indicesAfter);

enum BunnyMapType
{
	Map_Doom,
	Map_Invalid
};
typedef enum BunnyMapType BunnyMapType;



class BunnySector_Map
{
public:
	virtual int GetActorAmount();
	virtual int GetSectorAmount() = 0;
	virtual int GetWallVertexAmount() = 0;
	virtual int GetWallAmountInSector(int sectorIndex) = 0;
	virtual int GetNextWallVertexIndexInSector(int sectorIndex, int wallIndex) = 0;
	virtual Vector2 GetNextWallVertexInSector(int sectorIndex, int wallIndex) = 0;
	virtual Vector2 GetWallVertexInSector(int sectorIndex, int wallIndex) = 0;

	virtual Vector2 GetSectorSize(int sectorIndex) = 0;
	virtual Vector2 GetSectorMinTexCoord(int sectorIndex) = 0;
	virtual Vector2 GetSectorMaxTexCoord(int sectorIndex) = 0;
	virtual Vector2 GetSectorMinPoint(int sectorIndex) = 0;
	virtual Vector2 GetSectorFloorTextureScale(int sectorIndex) = 0;
	virtual Vector2 GetSectorCeilingTextureScale(int sectorIndex) = 0;

	virtual int GetSectorFirstWallIndex(int sectorIndex) = 0;
	virtual void SetActorToStart(Actor* actor) = 0;
	virtual int GetNeighbourOfWall(int sectorIndex, int wallIndex) = 0;
	virtual float GetFloory(int subSectorIndex) = 0;
	virtual float GetCeilingy(int subSectorIndex) = 0;

	virtual MaterialId GetSectorMaterial(int sectorIndex, bool floor) = 0;
	virtual u8 GetSectorShade(int sectorIndex, bool floor) = 0;

	virtual int FindSubSectorV2(int currentSubSector, Vector2 currentPosition) = 0;

	virtual int GetSpriteAmount() = 0;

	virtual u32 MoveActorInMapImpl(
	Vector2 start, Vector2 end, float radius, s16 sectorNumber,
	float elevationEnd, float maxElevationChange, float height, Actor* actor,
	Vector2* positionOut, s16* subSectorOut) = 0;

	/**
	 * @brief Return index of wall that was hit
	 * @param startSubsector Can be -1. That means the start place is found
	 */
	virtual Rayhit CastRayInMap(Vector2 start, Vector2 direction, float elevation, float length, int startSubSector) = 0;
	virtual void TryUseWall(Actor* user, int wallIndex) = 0;

	virtual void PrintInfo() = 0;

	virtual WallInfo GetWallInfo(int sectorIndex, int wallIndex);
	virtual MapUpdateResult UpdateActions(float delta) = 0;
	virtual void ClearActions() = 0;

	zstr* GetMapFile();
	void MoveActors(float delta);
	void MoveActorInMap(float delta,Actor* actor);
	virtual void CreateActors() = 0;

    virtual bool IsPointInsideWall(Vector2 point, Vector2 wallStart, Vector2 wallEnd) = 0;

	bool FindIntersectionWithWall(Vector2 moveStart, Vector2 moveEnd, Vector2 wallStart, Vector2 wallEnd, Vector2* pointOUT);

	bool FindIntersectionWithWallUT(
    float x1,
    float y1,
    float x2,
    float y2,
    float x3,
    float y3,
    float x4,
    float y4,
    Vector2* pointOUT);

	static Vector2 GetWallNormal(Vector2 wallStart, Vector2 wallEnd);
	static bool CircleCollidesWithWall(Vector2 center, float radius, Vector2 p1, Vector2 p2);
	static float GetDistanceToWall(Vector2 wallStart, Vector2 wallEnd, Vector2 point);

	// Accessed by OpenGLRenderer for tesselation and drawing
    MapFloorVertexData floorVertexData;
    float lowY;
    float highY;


	// All the actors in this map
	void SetActorPool(ActorPool* pool);
	ActorPool* actorPool;

	Actor* GetActorByTypeAndIndex(ActorType aType, int index);
	Actor* GetActorById(int actorId);
	Actor* GetActorByIndex(int actorIndex);
	void SortActorsBySubSector();
	void SortMovedActors();

	//
	BunnyMapType m_type;
    zstr mapfile;
	zstr mapname;
	int number;
	int gravity;
	bool useFog;
	int fogDensity;
	color32 fogColor;
	float fogNear;
	float fogFar;

	bool useSkybox;
	color32 skyZenithColor;
	color32 skyHorizonColor;
	color32 skyNadirColor;
};

