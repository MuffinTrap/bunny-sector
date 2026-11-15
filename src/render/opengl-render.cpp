
#include "opengl-render.h"
#include "render-settings.h"
#include "../gameplay/actor.h"
#include "../bunny-sector-math.h"
#include "../tinyxml2/tinyxml2.h"
#include "../bunny-sector_main.h"
#include "../bunny-sector-map.h"
#include "../map/tesselatorbuffer.h"
#include "../map/polytesselator.h"
#include "../map/obj-export.h"


// Used when drawing grass materials
static ShellGrass* m_grass = nullptr;

// Used when drawing skybox
static Mesh* skyboxIcosa;
static Gradient skyGradient;
static bool skyboxEnabled = false;

// Used to set normals when drawing floors and ceilings
static GLfloat floorNormal[3];
static GLfloat ceilingNormal[3];

// Store wall vertices of each wall to buffer
// This buffer needs to hold all the walls
static GLfloat* wallBuffer = nullptr; // All vertices of all walls: 3 position
static const u16 WALL_BUFFER_VERTEX_SIZE = 3; ///< How many floats per vertex
static u16 wallBufferSizeVertices = 0;
static u32 wallBufferVertexIndex = 0;

static GLushort* wallIndexBuffer = nullptr; // All indices of all walls
static u32 wallIndexBufferSize = 0;
static u32 wallIndexBufferIndex = 0;


// Arrays for storing sprite pointers and matching MaterialId to Sprites
#define RENDERER_MATERIAL_ARRAY_SIZE 128
#define RENDERER_MATERIALID_TO_MATERIAL_ARRAY_SIZE 2048
static sizetype nextFreeMaterialSlot = 0;
static MapMaterial** materialPtrArray = nullptr;
static MaterialId* materialIdToMaterialArray = nullptr;

// Default texture
// Animation variables for animating sprites
int animationFrame = 0;
float animationRate = 0.05f;
float animationTimer = 0;

// Buffer for drawing vertices of the walls and sprites
// 3 position + 2 texture coordinates
#define FULL_VERTEX_SIZE_FLOATS (3 + 2)
#define VERTEX_BUFFER_SIZE_VERTICES 16 // This will always contain a quad
#define VERTEX_BUFFER_SIZE_BYTES (FULL_VERTEX_SIZE_FLOATS * sizeof(float) * VERTEX_BUFFER_SIZE_VERTICES)
static GLfloat* vertexBuffer = nullptr;
#define VERTEX_INDEX_BUFFER_SIZE_INDICES 6
static int vertexBufferIndexVertices = 0;
static GLushort vertexIndexBuffer[VERTEX_INDEX_BUFFER_SIZE_INDICES];

// What uv limits are active
static RectF polygonUVLimits;
static RectF zeroOffset;

// What OpenGL settings are active

static float unitsPerMeterHorizontal = 1.0f;
static float unitsPerMeterVertical = 1.0f;
static float unitsPerMeterUV = 112.0f; // Note this depends on texture dimensions?

// NOTE New way to tesselate
PolyTesselator* polytess;
 // #define TESS_DEBUG



FogParameters fog;

void OpenGLRender_SetFogEnabled(bool enabled)
{
    if (enabled)
    {
        glEnable(GL_FOG);
        glFogi(GL_FOG_MODE, GL_EXP);
    }
    else
    {
        glDisable(GL_FOG);
    }
}

void OpenGLRender_SetFogLimits(float start, float end)
{

    glFogf(GL_FOG_START, start);
    glFogf(GL_FOG_END, end);
}

void OpenGLRender_SetFogColor(color32 color)
{
    static float colorRGBA[4];
    fog.color = color;
    
    RGBAf foggis =  Color_HexToFloats(fog.color);
    colorRGBA[0] = foggis.red;
    colorRGBA[1] = foggis.green;
    colorRGBA[2] = foggis.blue;
    colorRGBA[3] = foggis.alpha;
    // TODO Make RGBAf an union that can be given to gl
    glFogfv(GL_FOG_COLOR, colorRGBA);
}
void OpenGLRender_SetFogDensityPercent(int opacity)
{
    glFogf(GL_FOG_DENSITY, (float)opacity / 100.0f);
}

void OpenGLRender_SetSkyboxEnabled(bool enabled)
{
    skyboxEnabled = enabled;
    if (skyboxIcosa == nullptr)
    {
        skyboxIcosa = Mesh_CreateIcosahedron(FlagColors);
        
    }
}
void OpenGLRender_SetSkyboxColors(color32 zenith, color32 horizon, color32 nadir)
{
    skyGradient = Gradient_CreateEmpty(GradientVertical, GradientLoopRepeat);
    Gradient_PushColor(&skyGradient, nadir, 0.0f);
    Gradient_PushColor(&skyGradient, nadir, 0.25f);
    Gradient_PushColor(&skyGradient, horizon, 0.5f);
    Gradient_PushColor(&skyGradient, zenith, 0.75f);
    Gradient_PushColor(&skyGradient, zenith, 1.0f);
    if (skyboxIcosa != nullptr)
    {
        Mesh_SetColorsFromGradient(skyboxIcosa, &skyGradient);
    }
}


void OpenGLRender_SetUnitsToMeter(float unitsToMeterHorizontal, float unitsToMeterVertical)
{
    unitsPerMeterHorizontal = unitsToMeterHorizontal;
    unitsPerMeterVertical = unitsToMeterVertical;
}
void OpenGLRender_SetTextureScale(float scale)
{
    unitsPerMeterUV = scale;
}
/**
 * @brief Sets OpenGL to draw from vertexBuffer
 */
static void ActivateVertexBuffer()
{
    glEnableClientState(GL_VERTEX_ARRAY);
    glEnableClientState(GL_TEXTURE_COORD_ARRAY);
    glVertexPointer(3, GL_FLOAT, sizeof(float) * FULL_VERTEX_SIZE_FLOATS, &vertexBuffer[0]);
    glTexCoordPointer(2, GL_FLOAT, sizeof(float) * FULL_VERTEX_SIZE_FLOATS, &vertexBuffer[3]);
}


/**
 * @brief Sets OpenGL to draw from floorbuffer at given index
 */
static void ActivateFloorOrCeilingBuffer(u32 index, const GLfloat* floorBuffer, const GLfloat* uvBuffer, bool floor)
{
    glVertexPointer(3, GL_FLOAT, sizeof(float) * VERTEX_BUFFER_VERTEX_SIZE, &floorBuffer[index]);
    int uvStartOffset = 0;
    if (floor)
    {
        uvStartOffset = 0;
    }
    else
    {
        uvStartOffset = 2;
    }
    // NOTE Stride is 4 because  floor uv, ceiling uv, floor uv etc...
    glTexCoordPointer(2, GL_FLOAT, sizeof(float) * UV_BUFFER_UV_SIZE, &uvBuffer[index + uvStartOffset]);
}

MapMaterial* OpenGLRender_GetMaterialForMaterialId(MaterialId picnum)
{
    if (picnum >= 0 && picnum < RENDERER_MATERIALID_TO_MATERIAL_ARRAY_SIZE)
    {
        u16 materialIndex = materialIdToMaterialArray[picnum];
        if (materialIndex >= 0 && materialIndex <= RENDERER_MATERIAL_ARRAY_SIZE)
        {
            MapMaterial* material = materialPtrArray[materialIndex];
            return material;
        }
    }
    return materialPtrArray[RENDERER_DEFAULT_MATERIAL_ID];
}

void OpenGLRender_SetShellGrass(ShellGrass* grass)
{
    m_grass = grass;
}

void OpenGLRender_SetColor(color32 oc)
{
    mgdl_glColor32(oc);
}

void OpenGLRender_Line2(int x1, int z1, int x2, int z2)
{
    glVertex2i(x1, z1);
    glVertex2i(x2, z2);
}

void OpenGLRender_Line3(Vector3 start, Vector3 end)
{
	glVertex3f(start.x, start.y, start.z);
	glVertex3f(end.x, end.y, end.z);
}

/**
 * @brief Changes Duke shade value to grayscale
 * brightness. Used to color the vertices
 * @param brightnessOffset 0 is black, 160 is normal 255 is full white?
 */
static float BrightnessToColor(u8 lightlevel)
{
    static const float brightnessStep = 1.0/255.0f;
    return clampF( 0.0f + ((lightlevel* brightnessStep)), 0.0f, 1.0f);
}

/**
 * @brief Sets up opengl state to draw a polygon from vertex buffer
 */
static void BeginVertexBufferPolygon(const Vector3 normal, const float brightness)
{
    glNormal3f(normal.x, normal.y, normal.z);
    glColor3f(brightness, brightness, brightness);
    vertexBufferIndexVertices = 0;
}
static void EndVertexBufferPolygon()
{
    // Flush all written vertices
    mgdl_CacheFlushRange(vertexBuffer, VERTEX_BUFFER_SIZE_VERTICES * FULL_VERTEX_SIZE_FLOATS * sizeof(float));
    glDrawElements(GL_TRIANGLES, VERTEX_INDEX_BUFFER_SIZE_INDICES, GL_UNSIGNED_SHORT, vertexIndexBuffer);
    //glDrawArrays(GL_TRIANGLES, 0, vertexBufferIndexVertices);
}
static void DrawBufferWithMaterial(MapMaterial* material, Vector3 normal, BufferDrawFunction drawFunction)
{
    Material_Apply(material->mgdlMaterial);
    switch(material->type)
    {
        case Material_Texture:
            drawFunction();
            break;
        case Material_Grass:
        {
            color32 materialColor = Color_Create4f(
                material->mgdlMaterial->diffuseColor[0],
                material->mgdlMaterial->diffuseColor[1],
                material->mgdlMaterial->diffuseColor[2],
                material->mgdlMaterial->diffuseColor[3]);
            DrawGrassOnPolygonBuffer(m_grass,
                                     materialColor, normal,
                                     m_grass->height, 0.1f,
                                     drawFunction, 1.0f/unitsPerMeterHorizontal);
        }
            break;
        case Material_Function:
            // TODO

            break;
        default:
            mgdl_assert_printf(false, "Invalid material type on material %s\n", zstr_cstr(&material->mgdlMaterial->name));
        break;
    }

}
static void DrawVertexBufferWithMaterial(MapMaterial* material, Vector3 normal)
{
    DrawBufferWithMaterial(material, normal, EndVertexBufferPolygon);
}

static Tesselator_BufferIndices bufferedFloorIndices;
static MapFloorVertexData* bufferedFloorData;
static void DrawFloorBuffer()
{
    glDrawElements(GL_TRIANGLES,
                    bufferedFloorIndices.indexCount,
                    GL_UNSIGNED_SHORT,
                    &bufferedFloorData->floorIndexBuffer[bufferedFloorIndices.indexIndex]);
}

static void DrawFloorBufferWithMaterial(MapMaterial* material, Vector3 normal, MapFloorVertexData* floorData, Tesselator_BufferIndices indices)
{
    bufferedFloorData = floorData;
    bufferedFloorIndices = indices;
    DrawBufferWithMaterial(material, normal, DrawFloorBuffer);
}


/**
 * @brief Stores a vertex to vertexbuffer
 */
static void BufferVertex(const float x, const float y, const float z, const float u, const float v)
{
    GLfloat* vertex = &vertexBuffer[vertexBufferIndexVertices * FULL_VERTEX_SIZE_FLOATS];
    vertex[0] = x;
    vertex[1] = y;
    vertex[2] = z;

    vertex[3] = u;
    vertex[4] = v;

    vertexBufferIndexVertices += 1;

    // if buffer becomes full, render the contents and start from beginning
    if (vertexBufferIndexVertices >= VERTEX_BUFFER_SIZE_VERTICES)
    {
        // Flush all written vertices
        EndVertexBufferPolygon();
        vertexBufferIndexVertices = 0;
    }
}

void DrawMeshOnSprite(Actor* actor, MapMaterial* material, Vector3 position, float angleYRadians)
{
    Model* mod = AssetManager_GetModel(actor->model);
    Mesh* mesh = mod->m_mesh;
    float yplus = (mesh->maxPoint.y - mesh->minPoint.y)/2.0f;
    Material_Apply(material->mgdlMaterial);
    glPushMatrix();
        glTranslatef(position.x, position.y, position.z);
        glRotatef(Rad2Deg(angleYRadians) * mgdl_GetElapsedSeconds()/10.0f, WORLD_UP.x, WORLD_UP.y, WORLD_UP.z);
        float antiScaleH = unitsPerMeterHorizontal;
        float antiScaleV = unitsPerMeterVertical;
        glScalef(antiScaleH, antiScaleV, antiScaleH);
        glPushMatrix();
            glTranslatef(0.0f, yplus * actor->renderHeight, 0.0f);
            glScalef(actor->renderWidth, actor->renderHeight, actor->renderWidth);
            glColor3f(1.0f, 1.0f, 1.0f);
            Mesh_DrawElements(mesh, mesh->indexCount);
        glPopMatrix();
    glPopMatrix();

}

// Public functions
// //////////////////////////////////////////////

void OpenGLRender_StartDrawingPolygons()
{
    glEnableClientState(GL_VERTEX_ARRAY);
    glEnableClientState(GL_TEXTURE_COORD_ARRAY);
    glEnable(GL_TEXTURE_2D);
    glPushMatrix();
    mgdl_glSetAlphaTest(true);
    float scaleXZ = 1.0f / unitsPerMeterHorizontal;
    float scaleY = 1.0f / unitsPerMeterVertical;
    glScalef(scaleXZ, scaleY, scaleXZ);
}

void OpenGLRender_EndDrawingPolygons()
{
    glPopMatrix();
    glDisableClientState(GL_VERTEX_ARRAY);
    glDisableClientState(GL_TEXTURE_COORD_ARRAY);

    glColor3f(1.0f, 1.0f, 1.0f);

    glBindTexture(GL_TEXTURE_2D, 0);
    glDisable(GL_TEXTURE_2D);
    mgdl_glSetAlphaTest(false);

}

void OpenGLRender_DrawActors(BunnySector_Map* map, Vector2 cameraPosition)
{
    mgdl_glSetAlphaTest(true);
    for (int i = 0; i < map->GetActorAmount(); i++)
    {
        Actor* actor = map->GetActorByIndex(i);

        // TODO Check if this actor is in sector that was drawn
        if (actor->texture < 0)
        {
            continue;

        }
        // TODO don't draw player for himself

        // TODO Get this!
        // u8 lightlevel = map->GetSectorShade(actor->subSectorNumber)

        if (Handle_IsValid(actor->model))
        {
            MapMaterial* material = OpenGLRender_GetMaterialForMaterialId(actor->texture);
            Viewpoint vp = actor->GetViewpoint();
            DrawMeshOnSprite(actor, material, vp.position, actor->yawRad);
        }
        else
        {
            // Draw a sprite representing this actor
            OpenGLRender_DrawSprite(
                Vector3New( actor->position.vectorPosition.x, actor->elevation, actor->position.vectorPosition.y),
                                    actor->renderWidth, actor->renderHeight,
                                    actor->yawRad, cameraPosition,
                                    SpriteAlignment::Sprite_FACE, Sprite_PivotFoot,
                                    actor->texture, // TODO Depends on facing
                                    255); // Get from sector
        }
    }

    mgdl_glSetAlphaTest(false);
}



void SetWrap(GLuint textureName)
{
    glEnable(GL_TEXTURE_2D);
    glBindTexture(GL_TEXTURE_2D, textureName);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_REPEAT);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_REPEAT);
    glDisable(GL_TEXTURE_2D);
}

void OpenGLRender_Init()
{
    // TODO This needs to depend on material somehow
    zeroOffset.x = 0.0f;
    zeroOffset.y = 0.0f;
    zeroOffset.w = 1.0f;
    zeroOffset.h = 1.0f;

    floorNormal[0] = 0;
    floorNormal[1] = 1;
    floorNormal[2] = 0;
    ceilingNormal[0] = 0;
    ceilingNormal[1] = -1;
    ceilingNormal[2] = 0;


    if (vertexBuffer == nullptr)
    {
        vertexBuffer = (GLfloat*)mgdl_AllocateGraphicsMemory(VERTEX_BUFFER_SIZE_BYTES);
    }
    vertexIndexBuffer[0] = 0;
    vertexIndexBuffer[1] = 1;
    vertexIndexBuffer[2] = 2;
    vertexIndexBuffer[3] = 2;
    vertexIndexBuffer[4] = 3;
    vertexIndexBuffer[5] = 0;

    if (materialIdToMaterialArray == nullptr)
    {
        materialIdToMaterialArray = (MaterialId*)mgdl_AllocateGeneralMemory(RENDERER_MATERIALID_TO_MATERIAL_ARRAY_SIZE * sizeof(MaterialId));
        for (int i = 0; i < RENDERER_MATERIALID_TO_MATERIAL_ARRAY_SIZE; i++)
        {
            materialIdToMaterialArray[i] = 0;
        }
    }
    if (materialPtrArray == nullptr)
    {
        nextFreeMaterialSlot = 0;
        materialPtrArray = (MapMaterial**)mgdl_AllocateGeneralMemory(RENDERER_MATERIAL_ARRAY_SIZE * sizeof(MapMaterial*));
        for (int i = 0; i < RENDERER_MATERIAL_ARRAY_SIZE; i++)
        {
            materialPtrArray[i] = nullptr;
        }
    }
    
}

void OpenGLRender_Deinit()
{
    for (int i = 0; i < RENDERER_MATERIAL_ARRAY_SIZE; i++)
    {
        if (i < nextFreeMaterialSlot)
        {
            if (materialPtrArray[i] != nullptr)
            {
                mgdl_FreeGraphicsMemory(materialPtrArray[i]);
            }
        }
    }
    mgdl_FreeGeneralMemory(materialPtrArray);
    mgdl_FreeGeneralMemory(materialIdToMaterialArray);
}

MaterialId OpenGLRender_RegisterTexture(Texture* texture)
{
    if (nextFreeMaterialSlot < RENDERER_MATERIAL_ARRAY_SIZE)
    {
        Material* addMaterial = Material_Load("", texture, Diffuse);
        addMaterial->diffuseColor[0] = 1.0f;
        addMaterial->diffuseColor[1] = 1.0f;
        addMaterial->diffuseColor[2] = 1.0f;
        addMaterial->diffuseColor[3] = 1.0f;
        MaterialId mi = OpenGLRender_RegisterMaterial(addMaterial, Material_Texture);
        if (mi == MATERIAL_ID_INVALID)
        {
            Material_Free(addMaterial);
        }
        return mi;
    }
    else
    {
        return MATERIAL_ID_INVALID;
    }
}

// TODO Grass and Function types
MaterialId OpenGLRender_RegisterMaterial(Material* material, MapMaterialType materialType)
{
    if (nextFreeMaterialSlot < RENDERER_MATERIAL_ARRAY_SIZE)
    {
        MapMaterial* mapMaterial = (MapMaterial*)mgdl_AllocateGraphicsMemory(sizeof(MapMaterial));
        mapMaterial->mgdlMaterial = material;
        mapMaterial->type = materialType;
        return OpenGLRender_RegisterMapMaterial(mapMaterial);
    }
    return false;
}

MaterialId OpenGLRender_RegisterMapMaterial(MapMaterial* material)
{
    if (nextFreeMaterialSlot < RENDERER_MATERIAL_ARRAY_SIZE)
    {
        materialPtrArray[nextFreeMaterialSlot] = material;
        materialIdToMaterialArray[nextFreeMaterialSlot] = nextFreeMaterialSlot;
        MaterialId storedId = (MaterialId)nextFreeMaterialSlot;
        nextFreeMaterialSlot += 1;
        SetWrap(material->mgdlMaterial->texture->textureId);
        return storedId;
    }
    return MATERIAL_ID_INVALID;
}

MaterialId OpenGLRender_GetMapMaterialId(MapMaterial* material)
{
    for(int i = 0; i < nextFreeMaterialSlot; i++)
    {
        if (materialPtrArray[i] == material)
        {
            return MaterialId(i);
        }
    }
    return MATERIAL_ID_INVALID;
}

/** TODO remove settings3D. Scale should be set globally already
 */
void DrawQuad(Vector2 start, Vector2 end, const Vector2 normalXZ, float bottomY, float topY, MapMaterial* material, u8 brightnessOffset, Vector2 bottomLeftUV, Vector2 topRightUV)
{
    Vector3 normal = Vector3New(normalXZ.x, 0.0f, normalXZ.y);

    ActivateVertexBuffer();

    BeginVertexBufferPolygon(normal, BrightnessToColor(brightnessOffset));

        // Build Triangles for wall
        BufferVertex(start.x, bottomY, start.y, bottomLeftUV.x, bottomLeftUV.y); // 0
        BufferVertex(end.x, bottomY, end.y, topRightUV.x, bottomLeftUV.y);
        BufferVertex(end.x, topY, end.y, topRightUV.x, topRightUV.y);
        BufferVertex(start.x, topY, start.y, bottomLeftUV.x, topRightUV.y);

    DrawVertexBufferWithMaterial(material, normal);

}

void OpenGLRender_DrawWallV(Vector2 start, Vector2 end, s32 floorY, s32 ceilingY, MapMaterial* material, u8 lightlevel, Vector2 startFloorUV, Vector2 endCeilingUV)
{
	Vector2 wallNormal = Vector2RightNormal(start, end);
    // printf("DrawVallV %.2f %.2f -> %.2f %.2f, f : %d c: %d\n", start.x, start.y, end.x, end.y, floorY, ceilingY);
    // Calculate offsets and pegs here
    DrawQuad(start, end, wallNormal, floorY, ceilingY, material, lightlevel, startFloorUV, endCeilingUV);
}

void OpenGLRender_DrawFloorOrCeiling(BunnySector_Map* map, int sectorIndex, u8 shade, float ycoord, MaterialId materialId, bool floor)
{
    glPushMatrix();
    MapMaterial* material = nullptr;
    Vector3 normal;

    // Set translation offset, normal and color for the whole polygon
    if (floor)
    {
        glTranslatef(0.0f, ycoord, 0.0f);
        float color = BrightnessToColor(shade);
        material = OpenGLRender_GetMaterialForMaterialId(materialId);
        glNormal3f(floorNormal[0], floorNormal[1], floorNormal[2]);
        normal = Vector3New(floorNormal[0], floorNormal[1], floorNormal[2]);
        glColor3f(color, color, color);
    }
    else
    {
        glTranslatef(0.0f, ycoord, 0.0f);
        float color = BrightnessToColor(shade);
        material = OpenGLRender_GetMaterialForMaterialId(materialId);
        glNormal3f(ceilingNormal[0], ceilingNormal[1], ceilingNormal[2]);
        normal = Vector3New(ceilingNormal[0], ceilingNormal[1], ceilingNormal[2]);
        glColor3f(color, color, color);
    }
    if (material == nullptr)
    {
        // TODO Use the default material
        glPopMatrix();
        return;
    }

    if (floor)
    {
        // Cull the ceiling faces the other way around
        glCullFace(GL_FRONT);
    }
    else
    {
        glCullFace(GL_BACK);
    }
        MapFloorVertexData* floorData = &map->floorVertexData;
        Tesselator_BufferIndices indices = floorData->floorStartIndices[sectorIndex];

        //Log_InfoF("Draw %d count vertices\n", count);
        // Set element pointers to floor buffer
        ActivateFloorOrCeilingBuffer(0, floorData->floorBuffer, floorData->uvBuffer, floor);
        DrawFloorBufferWithMaterial(material, normal, floorData, indices);

        // Reset face culling
        if (floor)
        {
            glCullFace(GL_BACK);
        }
    glPopMatrix();
}

// TODO Precalcuate different pivots and aligments
// Only change UV when rendering
// Use Ambient light to do brightness on the whole sector simultaneously
void OpenGLRender_DrawSprite(Vector3 position, float width, float height, float spriteAngle, Vector2 playerPosition, SpriteAlignment alignment, SpritePivot pivot, s16 picnum, u8 lightlevel)
{
    if (picnum < 0)
    {
        return;
    }

    //picnum = RENDERER_DEFAULT_MATERIAL_ID;
    MapMaterial* material = OpenGLRender_GetMaterialForMaterialId(picnum);

    glPushMatrix();
        glTranslatef(position.x, position.y, position.z);


        if (alignment == Sprite_FACE)
        {
            // Sprite points towards player
            Vector2 toPlayer = Vector2Subtract(playerPosition, Vector2New(position.x, position.z));
            spriteAngle = atan2(toPlayer.y, -toPlayer.x); // NOTE Our world is Y down
            float spriteAngleDeg = Rad2Deg(spriteAngle);


            glRotatef(spriteAngleDeg, 0.0f,1.0f, 0.0f);
        }
        else
        {
            glRotatef(Rad2Deg(spriteAngle), 0.0f,1.0f, 0.0f);
        }

        // From here on the world is centered on position
        position.x =0.0f;
        position.y =0.0f;
        position.z =0.0f;

        // TODO Precalculate these
        static const float pushOut = unitsPerMeterHorizontal * 0.08f;

        Vector3 spriteForward = WORLD_RIGHT;
        Vector3 spriteRight = Vector3RotateY(spriteForward, -M_PI_2);
        // Sprite right is on the left side when looking
        // from the player
        Vector3 toRight = Vector3Scale(spriteRight, width/2);

    // These are from player's point of view
        // TODO Precalcuate these and use glTranslatef
        Vector3 bottomRight, bottomLeft, topLeft, topRight;
        if (alignment == Sprite_FLOOR)
        {
            // Raise up to avoid Z fighting
            position.y += pushOut;

            // Calculate four carpet corners
            bottomLeft = Vector3Add(position, Vector3Add( Vector3Scale(spriteRight, -width/2), Vector3Scale(spriteForward, -width/2)));
            bottomRight = Vector3Add(position, Vector3Add( Vector3Scale(spriteRight, width/2), Vector3Scale(spriteForward, -width/2)));
            topLeft = Vector3Add(position, Vector3Add( Vector3Scale(spriteRight, -width/2), Vector3Scale(spriteForward, width/2)));
            topRight = Vector3Add(position, Vector3Add( Vector3Scale(spriteRight, width/2), Vector3Scale(spriteForward, width/2)));
            // Change forward to up
            spriteForward = WORLD_UP;
        }
        else
        {
            if (alignment == Sprite_WALL)
            {
                // Push out of wall to avoid Z fight
                position = Vector3Add(position, Vector3Scale(spriteForward, pushOut));
            }
            if (pivot == Sprite_PivotCenter)
            {
                bottomRight = Vector3Subtract(position, toRight);
                bottomRight = Vector3Add(bottomRight, Vector3Scale(WORLD_UP, -height / 2));
                bottomLeft = Vector3Add(position, toRight);
                bottomLeft = Vector3Add(bottomLeft, Vector3Scale(WORLD_UP, -height / 2));
                topLeft = Vector3Add(bottomLeft, Vector3Scale(WORLD_UP, height));
                topRight = Vector3Add(bottomRight, Vector3Scale(WORLD_UP, height));
            }
            else
            {
                bottomRight = Vector3Subtract(position, toRight);
                bottomLeft = Vector3Add(position, toRight);
                topLeft = Vector3Add(bottomLeft, Vector3Scale(WORLD_UP, height));
                topRight = Vector3Add(bottomRight, Vector3Scale(WORLD_UP, height));
            }
        }

        BeginVertexBufferPolygon(spriteForward, BrightnessToColor(lightlevel));

        float U = 1.0f;
        float V = 1.0f;
        BufferVertex(bottomLeft.x, bottomLeft.y, bottomLeft.z, 0.0f, 0.0f);
        BufferVertex(bottomRight.x, bottomRight.y, bottomRight.z, U, 0.0f);
        BufferVertex(topRight.x, topRight.y, topRight.z, U, V);
        BufferVertex(topLeft.x, topLeft.y, topLeft.z, 0.0f, V);

        ActivateVertexBuffer();
        DrawVertexBufferWithMaterial(material, spriteForward);
    glPopMatrix();
}

void OpenGLRender_AnimateSprites()
{
    animationTimer += mgdl_GetDeltaTime();
    if (animationTimer > animationRate)
    {
        animationFrame++;
        animationTimer = 0.0f;
    }
}

void OpenGLRender_DrawSkybox(BunnySector_Map* map)
{
    float skyscale = 10.0f;
    // TODO Read skybox texture or other properties from map
        glPushMatrix();
        glScalef(skyscale, skyscale, skyscale);
        Mesh_DrawElements(skyboxIcosa, skyboxIcosa->indexCount);
        glPopMatrix();
        mgdl_glColor32(Debug_White);
}

void OpenGLRender_DrawDot(Vector2 point, float size, color32 color)
{
    OpenGLRender_SetColor(color);

    glVertex2i(point.x,point.y - size);
    glVertex2i(point.x + size,point.y);

    glVertex2i(point.x + size,point.y);
    glVertex2i(point.x ,point.y + size);

    glVertex2i(point.x ,point.y + size);
    glVertex2i(point.x - size,point.y);

    glVertex2i(point.x - size,point.y);
    glVertex2i(point.x,point.y - size);
}

static void StartCountingFloorBufferSize(BunnySector_Map* map)
{
    MapFloorVertexData* floorData = &map->floorVertexData;
    const s16 sectorAmount = map->GetSectorAmount();

    s16 wallAmount = map->GetWallVertexAmount();
    mgdl_assert_test(wallAmount > 0);
    // Reserve all memory
    if (floorData->floorStartIndices == nullptr)
    {
        floorData->floorStartIndices = (Tesselator_BufferIndices*)mgdl_AllocateGraphicsMemory(sectorAmount * sizeof(Tesselator_BufferIndices));
    }

    if (floorData->floorBuffer == nullptr)
    {
        floorData->floorBuffer = (GLfloat*)mgdl_AllocateGraphicsMemory(wallAmount * floorData->FLOOR_BUFFER_VERTEX_SIZE * sizeof(GLfloat));
    }
    if (floorData->uvBuffer == nullptr)
    {
        floorData->uvBuffer = (GLfloat*)mgdl_AllocateGraphicsMemory(wallAmount * floorData->FLOOR_BUFFER_UV_SIZE * sizeof(GLfloat));
    }

    static const int wallsToIndicesMultiplier = 3;
    if (floorData->floorIndexBuffer == nullptr)
    {
        // DANGER Try to allocate enough : multiply wall amount by some number
        floorData->floorIndexBuffer = (GLushort*)mgdl_AllocateGraphicsMemory(wallAmount * wallsToIndicesMultiplier * sizeof(GLushort));
    }
    floorData->floorIndexBufferSize = wallAmount * wallsToIndicesMultiplier;
    floorData->floorBufferSizeVertices = wallAmount;

    // Start tesselator and send buffer adresses

        polytess = new PolyTesselator(floorData->floorBuffer, floorData->uvBuffer, floorData->floorBufferSizeVertices, floorData->floorIndexBuffer, floorData->floorIndexBufferSize);
}

static void TesselateFloor(BunnySector_Map* map, u16 sectorIndex, float unitsPerMeterForUV)
{
    int sectorWallNum = map->GetWallAmountInSector(sectorIndex);
    int sectorFirstWallIndex = map->GetSectorFirstWallIndex(sectorIndex);
    Vector2 sectorSize = map->GetSectorSize(sectorIndex);
    Vector2 sectorMinTexCoord = map->GetSectorMinTexCoord(sectorIndex);
    Vector2 sectorMaxTexCoord = map->GetSectorMaxTexCoord(sectorIndex);
    Vector2 sectorMinPoint = map->GetSectorMinPoint(sectorIndex);
    // NOTE TODO Floor and ceiling can have different scales
    Vector2 sectorFloorScale = map->GetSectorFloorTextureScale(sectorIndex);
    Vector2 sectorCeilingScale = map->GetSectorCeilingTextureScale(sectorIndex);
    // Set translation offset, normal and color for the whole polygon
    RectF uvOffset = zeroOffset;
    Tesselator_BufferIndices indicesBefore;
    // MapMaterial* material = OpenGLRender_GetMaterialForMaterialId(map->GetSectorMaterial(sectorIndex, true));
    indicesBefore = polytess->BeginPolygon(floorNormal, uvOffset, sectorWallNum);

    GLfloat vertex[3];
    Vector2 calculatedUV;
    GLfloat uv[2];


    polytess->BeginContour(contour_outline);

        // NOTE
        // In doom map's subsectors there are no islands
        // and points are stored in opposite winding order
        for (s16 wi = 0; wi < sectorWallNum; wi++)
        {
            Vector2 w = map->GetWallVertexInSector(sectorIndex, wi);

            vertex[0] = w.x;
            vertex[1] = 0.0f;
            vertex[2] = w.y;
            // TODO The parameters are always same except for w
            Vector2 textureScale = Vector2New(1,1);
            calculatedUV = TesselatorBuffer::CalculateFloorOrCeilingUV(textureScale, w, unitsPerMeterForUV);
            uv[0] = calculatedUV.x;
            uv[1] = calculatedUV.y;

            polytess->AddVertexToPoly(vertex, uv);
        }

        polytess->EndContour();


    Tesselator_BufferIndices indicesAfter;
    indicesAfter = polytess->EndPolygon(sectorFloorScale, sectorCeilingScale, unitsPerMeterForUV);

    MapFloorVertexData* floorData = &map->floorVertexData;
    MapFloorVertexData_AddPolygon(floorData, sectorIndex, indicesBefore, indicesAfter);

}

static void StopCountingFloorBufferSize(BunnySector_Map* map)
{
    MapFloorVertexData* floorData = &map->floorVertexData;
    Tesselator_BufferIndices lastIndices = floorData->floorStartIndices[map->GetSectorAmount()-1];
    // Allocate the needed amount of memory
    u16 lastIndex = lastIndices.indexIndex + lastIndices.indexCount;
    if (lastIndex < floorData->floorIndexBufferSize)
    {
        floorData->floorIndexBuffer = (GLushort*)realloc(floorData->floorIndexBuffer, lastIndex * sizeof(GLushort));
        floorData->floorIndexBufferSize = lastIndex;
    }

#ifdef TESS_DEBUG
    Log_InfoF("Tesselator created %d indices in total\n", floorData->floorIndexBufferSize);
#endif
    delete polytess;
    polytess = nullptr;

#ifdef TESS_DEBUG
    Log_Info("Floor Vertex buffer:\n");
    for (u32 v = 0; v < floorData->floorBufferSizeVertices; v++)
    {
        int i = v * MapFloorVertexData::FLOOR_BUFFER_VERTEX_SIZE;
        Log_InfoF("V %d: (%.1f, %.1f, %.1f)\n", v, floorData->floorBuffer[i+0], floorData->floorBuffer[i+1], floorData->floorBuffer[i+2]);
    }
    Log_Info("Floor Index buffer to triangles:\n");
    for (u32 v = 0; v < floorData->floorIndexBufferSize; v += 3)
    {
        Log_InfoF("F %d: (%d, %d, %d)\n", v/3, floorData->floorIndexBuffer[v+0], floorData->floorIndexBuffer[v+1], floorData->floorIndexBuffer[v+2]);
        Log_InfoF("       %d, %d, %d )\n",v+0, v+1, v+2);
    }
#endif
}

void OpenGLRender_CreateFloorBuffers(BunnySector_Map* map)
{

    StartCountingFloorBufferSize(map);
    for (int si = 0; si < map->GetSectorAmount(); si++)
    {
        TesselateFloor(map, si, unitsPerMeterUV);
    }
    StopCountingFloorBufferSize(map);
}

void OpenGLRender_StartDrawingFloorsFromBuffer(BunnySector_Map* map)
{
    const MapFloorVertexData* floorData = &map->floorVertexData;
    mgdl_CacheFlushRange(floorData->floorBuffer, floorData->floorBufferSizeVertices * floorData->FLOOR_BUFFER_VERTEX_SIZE * sizeof(GLfloat));
    mgdl_CacheFlushRange(floorData->floorIndexBuffer, floorData->floorIndexBufferSize * sizeof(GLushort));

}

// //////////////////////////////
// OBJ EXPORT FUNCTIONS NOTE TODO DANGER TEST WARNING BUG
// //////////////////////////////

void OpenGLRender_StartObjExport(BunnySector_Map* map, const char* filename, RenderSettingsOpenGL* settings)
{
    ObjExport_Start(filename, zstr_cstr(map->GetMapFile()), map->GetSectorAmount(), settings->scaleXY.x);
}
void OpenGLRender_StartFillingWallBuffer(BunnySector_Map* map)
{
    u32 drawnWalls = 0;
    for (int si = 0; si < map->GetSectorAmount(); si++)
    {
        int sectorWallAmount = map->GetWallAmountInSector(si);
        for(int wi = 0; wi < sectorWallAmount; wi++)
        {
            int n = map->GetNeighbourOfWall(si, wi);
            if (n >= 0)
            {
                // Create wall that goes down or up to adjacent sector: Note! both sectors dont need to do this. Only lower one
                int n_floorY = map->GetFloory(n);
                int n_ceilingY = map->GetCeilingy(n);

                // if this floor height is less than adjacent: Greate wall in between: goes up
                if (map->GetFloory(si) < n_floorY)
                {
                    drawnWalls += 1;
                }

                // Ceiling:
                // If this ceiling is higher than adjacent: Greate wall in between: goes down
                if (map->GetCeilingy(si) > n_ceilingY)
                {
                    drawnWalls += 1;
                }
            }
            else
            {
                drawnWalls += 1;
            }
        }
    }
    // These are not drawn, just written to obj and newer on Wii
    // Each wall has at least 4 vertices,
    // some have 12 : floor bit, wall, ceiling bit
    wallBufferSizeVertices = drawnWalls * 4;
    wallBuffer = (GLfloat*)mgdl_AllocateGraphicsMemory(wallBufferSizeVertices * WALL_BUFFER_VERTEX_SIZE * sizeof(GLfloat));

    wallIndexBufferSize = drawnWalls * 6;
    wallIndexBuffer = (GLushort*)mgdl_AllocateGraphicsMemory(wallIndexBufferSize * sizeof(GLushort));

    wallIndexBufferIndex = 0;
    wallBufferVertexIndex = 0;
}

void BufferWallVertex(float x, float y, float z)
{
    int v = wallBufferVertexIndex * WALL_BUFFER_VERTEX_SIZE;
    wallBuffer[v + 0] = x;
    wallBuffer[v + 1] = y;
    wallBuffer[v + 2] = z;
    wallBufferVertexIndex += 1;

}
void BufferQuad(Vector2 start, Vector2 end, float floorY, float ceilingY, u16 quad)
{

    BufferWallVertex(start.x, floorY, start.y);
    BufferWallVertex(end.x, floorY, end.y);
    BufferWallVertex(end.x, ceilingY, end.y);
    BufferWallVertex(start.x, ceilingY, start.y);

    wallIndexBuffer[wallIndexBufferIndex+ 0] = quad * 4 + 0;
    wallIndexBuffer[wallIndexBufferIndex+ 1] = quad * 4 + 1;
    wallIndexBuffer[wallIndexBufferIndex+ 2] = quad * 4 + 2;

    wallIndexBuffer[wallIndexBufferIndex+ 3] = quad * 4 + 2;
    wallIndexBuffer[wallIndexBufferIndex+ 4] = quad * 4 + 3;
    wallIndexBuffer[wallIndexBufferIndex+ 5] = quad * 4 + 0;
    wallIndexBufferIndex += 6;
}
void OpenGLRender_BufferWalls(BunnySector_Map* map)
{

    u16 quadCounter = 0;
    for (int si = 0; si < map->GetSectorAmount(); si++)
    {
        int sectorWallAmount = map->GetWallAmountInSector(si);
        for(int wi = 0; wi < sectorWallAmount; wi++)
        {
            Vector2 start = map->GetWallVertexInSector(si, wi);
            Vector2 end =  map->GetNextWallVertexInSector(si, wi);
            int n = map->GetNeighbourOfWall(si,wi);
            if (n >= 0)
            {
                // Create wall that goes down or up to adjacent sector: Note! both sectors dont need to do this. Only lower one
                int n_floorY = map->GetFloory(n);
                int n_ceilingY = map->GetCeilingy(n);

                // if this floor height is less than adjacent: Greate wall in between: goes up
                if (map->GetFloory(si) < n_floorY)
                {
                    BufferQuad(start, end, map->GetFloory(si), n_floorY, quadCounter);
                    quadCounter += 1;
                }

                // Ceiling:
                // If this ceiling is higher than adjacent: Greate wall in between: goes down
                if (map->GetCeilingy(si) > n_ceilingY)
                {
                    BufferQuad(start, end, n_ceilingY, map->GetCeilingy(si), quadCounter);
                    quadCounter += 1;
                }
            }
            else
            {
                // TODO Masked walls
                // Draw the wall
                BufferQuad(start, end, map->GetFloory(si), map->GetCeilingy(si), quadCounter);
                quadCounter += 1;
            }
        }
    }
}

void OpenGLRender_WriteToObj(BunnySector_Map* map, const char* filename, RenderSettingsOpenGL* settings)
{
    OpenGLRender_StartObjExport(map, filename, settings);
    OpenGLRender_StartFillingWallBuffer(map);
    OpenGLRender_BufferWalls(map);

    const MapFloorVertexData* floorData = &map->floorVertexData;

    // VERTICES
    // This will be buffer 0
    u16 wallBufferIndex = 0;
    s32 noYOffset = 0;
    ObjExport_WriteVertices(wallBuffer, wallBufferSizeVertices, WALL_BUFFER_VERTEX_SIZE,
                            noYOffset,
                            wallBufferIndex, mgdl_BufferPrintf("%s", "Wall buffer"));

    // Buffers 1 2, 3 4, 5 6 : Two buffers per sector. First is floor, second is ceiling
    // Write all floors in one big buffer
    u16 firstFloorBuffer = 1;
    u16 firstCeilingBuffer = 2;
    for (int si = 0; si < map->GetSectorAmount(); si++)
    {
        Tesselator_BufferIndices indices = floorData->floorStartIndices[si];

        ObjExport_WriteVertices(&floorData->floorBuffer[indices.vertexIndex * floorData->FLOOR_BUFFER_VERTEX_SIZE], indices.vertexCount, floorData->FLOOR_BUFFER_VERTEX_SIZE,
                                map->GetFloory(si), firstFloorBuffer,
                                mgdl_BufferPrintf("%s", "Floor buffer"));
    }
    for (int si = 0; si < map->GetSectorAmount(); si++)
    {
        Tesselator_BufferIndices indices = floorData->floorStartIndices[si];

        ObjExport_WriteVertices(&floorData->floorBuffer[indices.vertexIndex * floorData->FLOOR_BUFFER_VERTEX_SIZE], indices.vertexCount, floorData->FLOOR_BUFFER_VERTEX_SIZE,
                                map->GetCeilingy(si), firstCeilingBuffer,
                                mgdl_BufferPrintf("%s", "Ceiling buffer"));
    }

    // NOTE Why commented out?
//        ObjExport_WriteVertices(&floorBuffer[indices.vertexIndex * FLOOR_BUFFER_VERTEX_SIZE], indices.vertexCount, FLOOR_BUFFER_VERTEX_SIZE, sector->ceilingy, mgdl_BufferPrintf("Sector %d ceiling", si));
    // FACES
    u16 wallVertexBuffer = 0;
    ObjExport_WriteFaces(wallIndexBuffer, wallIndexBufferSize, wallVertexBuffer, Wind_CCW, mgdl_BufferPrintf("%s", "Wall faces"));
    for (int si = 0; si < map->GetSectorAmount(); si++)
    {
        Tesselator_BufferIndices indices = floorData->floorStartIndices[si];
        // These faces refer to earlier written floor and ceiling buffers
        ObjExport_WriteFaces(&floorData->floorIndexBuffer[indices.indexIndex], indices.indexCount,
                             firstFloorBuffer, Wind_CCW,
                             mgdl_BufferPrintf("Sector %d floor : refers to vb %d", si, firstFloorBuffer));
    }

    for (int si = 0; si < map->GetSectorAmount(); si++)
    {
        Tesselator_BufferIndices indices = floorData->floorStartIndices[si];
        ObjExport_WriteFaces(&floorData->floorIndexBuffer[indices.indexIndex], indices.indexCount,
                             firstCeilingBuffer, Wind_CW,
                             mgdl_BufferPrintf("Sector %d ceiling : refers to vb %d", si, firstCeilingBuffer));
    }

    ObjExport_Stop();
}


