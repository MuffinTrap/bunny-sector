#pragma once

#define MAP_ACTOR_AMOUNT 128
#define MAP_ACTOR_COLLISION_LIST_SIZE 64
#define MAP_ACTOR_COLLISION_ENTRY_AMOUNT 32
#define BUNNY_SECTOR_MAX_PLAYERS 4

#include <mgdl.h>

// NOTE This is to make AngelScript code easier to port to C++

enum ActorType
{
    actor_player,
    actor_monster,
	actor_item,
    actor_projectile,
    actor_decoration,
    actor_particle_emitter,
	actor_none // Things that are not actors, such as sector special things
};

enum ActorActionBit
{
	action_use = 0,
	action_shoot,
	action_jump
};

enum MoveResultBit
{
    Move_Ok = 0,
    Move_HitWall = 1,
    Move_HitPortal = 2,
    Move_OnGround = 3, // Set when actor is standing on floor
    Move_Cancel = 4,
	Move_Collision = 5, // Set when actor collided with other actor
	Move_Dead = 6 // Set when actor should be removed
};
typedef enum MoveResultBit MoveResultBit;


/**
 * @brief When map is updated it will use one of these to tell the
 * engine what happened
 */
enum MapUpdateResult
{
	mapupdate_continue,
	mapupdate_exit_normal
};
typedef enum MapUpdateResult MapUpdateResult;

/**
 * @brief Status of the game. What is going on.
 */
enum GameStatus
{
	status_menu,
	status_map_preview,
	status_map_playing,
	status_player_dead,
	status_map_exit_normal
};
typedef enum GameStatus GameStatus;

enum MapMaterialType
{
	Material_Texture = 0, // Normal texture material
	Material_Grass = 1,  // Draw multiple shells of grass
	Material_Function = 2, // Use a custom function to draw on the area
};
typedef enum MapMaterialType MapMaterialType;

enum MapMaterialSource
{
	Material_SourceFile,
	Material_SourceFilePtr
};
typedef enum MapMaterialSource MapMaterialSource;

// Extension of normal material
struct MapMaterial
{
	Material* mgdlMaterial;
	MapMaterialType type;
	MapMaterialSource source;

	// Only used if from source
	zstr filename;
	sizetype offsetToFile;

	union MaterialData
	{
		s32 functionName; // If type is function, frame index if type is Animated sprite
		s32 spriteFrame;
	};

	union MaterialParameter
	{
		float grassLength; // If type is grass
		float frameDuration; // If type is Animated sprite
	};

	MaterialData data;
	MaterialParameter parameter;
};
typedef struct MapMaterial MapMaterial;

typedef int MaterialId;
#define MATERIAL_ID_INVALID -2 //< Id is invalid, this is an error
#define MATERIAL_ID_NO_MATERIAL -1 //< Do not draw any material
#define MATERIAL_ID_DEFAULT_MATERIAL 0 //< Use the default material


struct WallInfo
{
	Vector2 start;
	Vector2 end;
	Vector2 normal;
};
typedef struct WallInfo WallInfo;

struct Viewpoint
{
    Vector3 position;
    float yawRad;
    float pitchRad;
    s16 sector;
};
typedef struct Viewpoint Viewpoint;

zstr ActorTypeToString(ActorType aType);

struct BunnyV2
{
	float x;
	float y;
};
typedef struct BunnyV2 BunnyV2;

#if defined(USE_ANGEL_AS_CPP)
// NOTE Should we do typedef BunnyV2 Vector2 ?

#endif

enum Tesselator_ContourType
{
	contour_outline,
	contour_hole
};
typedef enum Tesselator_ContourType Tesselator_ContourType;

// Map tesselation
struct Tesselator_BufferIndices
{
	u16 indexIndex; //<< Where the indices start
	u16 indexCount; //<< How many of them

	// Needed for obj export
	u16 vertexIndex;
	u16 vertexCount;
};
typedef struct Tesselator_BufferIndices Tesselator_BufferIndices;

enum SpriteAlignment
{
    Sprite_FACE, ///< Billboard
    Sprite_WALL, ///< Not billboard, drawn like wall
    Sprite_FLOOR ///< Flat on floor or ceiling
};
typedef enum SpriteAlignment SpriteAlignment;

enum SpritePivot
{
    Sprite_PivotCenter, // Center is position
    Sprite_PivotFoot    // center is position + height/2
};
typedef enum SpritePivot SpritePivot;

struct Rayhit
{
	bool hit;
	int wallIndex;
	Vector2 floorPosition;
	Vector2 wallNormal;
	float elevation;
	float distanceTravelled;
};
