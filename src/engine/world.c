#include "world.h"
#include "hud.h"
#include "smw_level_105.h"
#include "smw105_assets.h"
#include "items.h"
#include "smw105_runtime_gfx.h"
#include "smw105_runtime_level_map.h"
#include "smw_flashing_palette.h"
#include "smw_turnblock_anim.h"
#include "../generated/smw105_slope_tables.h"

#define TILE_BASE TILE_USER_INDEX
static const u8 smw105SnesPaletteToGenesis[8] = {0, 1, 2, 1, 0, 1, 2, 0};

/* Layer 1 uses SMW's real 16x16 Map16 IDs.  Rendering and collision both
 * consume this same map; the previous color/type grid diverged from the ROM. */
#define WORLD_MAP16_WIDTH (WORLD_WIDTH_TILES / 2)
#define WORLD_MAP16_HEIGHT (WORLD_HEIGHT_TILES / 2)
static u16 levelMap16[WORLD_MAP16_WIDTH * WORLD_MAP16_HEIGHT];
static u16 cameraX;
static u16 cameraY;
static u16 cameraTileX;
static u16 goalSpriteX;
static u16 goalSpriteY;
static bool hasGoalSprite;
static bool s_camera_first_update = TRUE;

static u16 *World_map16At(u16 x, u16 y)
{
    return &levelMap16[y * WORLD_MAP16_WIDTH + x];
}

static bool World_map16IsSolidAt(u16 tile, s16 pixelX, s16 pixelY)
{
    u8 low = (u8)tile;

    /* InitializeLevelData_Hi/Lo fills unused cells with Map16 $025. */
    if (tile == 0x025)
        return FALSE;

    /* WRAM at the first playable frame has Mario grounded at (16,352)
     * immediately above Map16 $100 (row 24); preserve that observed source
     * contact while applying the source ID rules to the remaining cells. */
    if (tile == 0x100)
        return TRUE;

    /* RunPlayerBlockCode_EB77 uses the Map16 high/low bytes as an acts-like
     * code. Ordinary solid codes are $11-$6D. Codes $6E-$D7 select the
     * grassland slope tables; $D8-$FA redirect the lookup one Map16 row down
     * and are not solid rectangles by themselves. */
    if (low >= 0x11 && low < 0x6E)
        return TRUE;

    if ((tile >> 8) != 0 && low >= 0xD8 && low < 0xFB)
    {
        const u16 belowX = (u16)pixelX / 16;
        const u16 belowY = (u16)pixelY / 16 + 1;
        u16 below;

        if (belowX >= WORLD_MAP16_WIDTH || belowY >= WORLD_MAP16_HEIGHT)
            return FALSE;
        below = *World_map16At(belowX, belowY);
        if ((below >> 8) == 0 || (u8)below < 0x6E || (u8)below >= 0xD8)
            return FALSE;
        tile = below;
        low = (u8)below;
    }

    if ((tile >> 8) != 0 && low >= 0x6E && low < 0xD8)
    {
        const u8 steepness = kSlopeSteepness_e55e[low - 0x6E];
        const u8 surfaceY = kSlopeDataTables_ShapeOfSlope[
            ((u16)steepness << 4) | ((u16)pixelX & 0x0F)];

        if (surfaceY >= 0x10)
            return FALSE;
        return ((u16)pixelY & 0x0F) >= surfaceY;
    }

    return FALSE;
}

static u16 World_makeTileAttributes(u16 descriptor)
{
    const u16 snesTile = descriptor & 0x03FF;
    const u16 palette = (descriptor >> 10) & 7;
    u16 genesisTile = TILE_BASE + 256;

    /* The uploader stores source table entries 0..3 at SNES tile ranges
     * $000/$080/$100/$180. Keep those ranges aligned with the converted
     * asset array. Unplaced Map16 cells use transparent SNES tile zero. */
    if (snesTile < 0x400)
    {
        const u16 variant = smw105PaletteVariantLookup[palette * 1024 + snesTile];
        if (variant != 0xFFFF)
            genesisTile += variant;
    }

    /* Each SNES (pattern, palette) pair has already been remapped to one of
     * Genesis's four CRAM banks by the offline converter. */
    return TILE_ATTR_FULL(smw105SnesPaletteToGenesis[palette], (descriptor & 0x2000) != 0,
                          (descriptor & 0x8000) != 0, (descriptor & 0x4000) != 0,
                          genesisTile);
}

/* Atributo VDP de un cuarto (0-3: arriba-izq, abajo-izq, arriba-der, abajo-der) de un Map16 */
static u16 World_cellAttr(u16 map16, u8 quadrant)
{
    if (map16 == 0xFFFF || map16 == 0x0025)
        return TILE_ATTR_FULL(PAL0, FALSE, FALSE, FALSE, 0);
    return World_makeTileAttributes(smw105Map16[(map16 & 0x1FF) * 4 + quadrant]);
}

static void World_drawLayer2Background(void)
{
    u16 y;

    /* The decomp's captured PPU map is the exact visible BG2 arrangement.
     * Use it as the initial Genesis plane; the decoded RLE Map16 remains the
     * source for later streaming once the camera leaves the captured window. */
    for (y = 0; y < 64; y++)
    {
        u16 x;
        for (x = 0; x < 64; x++)
        {
            VDP_setTileMapXY(BG_B, smw105RuntimeLayer2Map[y * 64 + x], x, y);
        }
    }
}

static void World_updateLayer2Scroll(void)
{
    u16 scrollX = 0;
    u16 scrollY = 0;

    if (SMW105_LAYER2_HSCROLL == 1)
        scrollX = cameraX;
    else if (SMW105_LAYER2_HSCROLL > 1)
        scrollX = cameraX >> 1;

    if (SMW105_LAYER2_VSCROLL == 1)
        scrollY = cameraY + SMW105_LAYER2_Y_OFFSET;
    else if (SMW105_LAYER2_VSCROLL == 2)
        scrollY = (cameraY >> 1) + SMW105_LAYER2_Y_OFFSET;
    else if (SMW105_LAYER2_VSCROLL == 3)
        scrollY = (cameraY >> 3) + SMW105_LAYER2_Y_OFFSET;

    VDP_setHorizontalScroll(BG_B, -(s16)(scrollX % (WORLD_PLANE_WIDTH_TILES * WORLD_TILE_SIZE)));
    VDP_setVerticalScroll(BG_B, (s16)scrollY);
}

static void World_setMap16(u16 x, u16 y, u16 tile)
{
    if (x < WORLD_MAP16_WIDTH && y < WORLD_MAP16_HEIGHT)
    {
        *World_map16At(x, y) = tile;
    }
}

static void World_buildStandardLedge(const SmwLevelObject *object)
{
    u16 width = (object->size & 0x0F) + 1;
    u16 height = (object->size >> 4) + 1;
    u16 row;
    u16 column;

    /* StdObj21_WideScaleGroundLedge_StandardLedgeEntry writes one page-01
     * cap row followed by Map16 $3F rows, with both counters inclusive. */
    for (column = 0; column < width; column++)
        World_setMap16(object->x + column, object->y, 0x100);
    for (row = 1; row < height; row++)
        for (column = 0; column < width; column++)
            World_setMap16(object->x + column, object->y + row, 0x03F);
}

static void World_buildGroundEdge(const SmwLevelObject *object)
{
    static const u8 top[15] = {0x40, 0x41, 0x06, 0x45, 0x4B, 0x48, 0x4C, 0x01,
                               0x03, 0xB6, 0xB7, 0x45, 0x4B, 0x48, 0x4C};
    static const u8 middle[15] = {0x40, 0x41, 0x06, 0x4B, 0x4B, 0x4C, 0x4C, 0x40,
                                  0x41, 0x4B, 0x4C, 0x4B, 0x4B, 0x4C, 0x4C};
    static const u8 bottom[15] = {0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF,
                                  0xFF, 0xFF, 0xFF, 0xE2, 0xE2, 0xE4, 0xE4};
    const u8 kind = object->size & 0x0F;
    const u16 height = object->size >> 4;
    const u16 topPage = (kind >= 3) ? 0x100 : 0;
    const u16 middlePage = (kind >= 9 || (kind >= 3 && kind < 7)) ? 0x100 : 0;
    u16 row;

    if (kind >= 15 || height == 0)
        return;
    World_setMap16(object->x, object->y, topPage | top[kind]);
    /* The source handler draws the top tile and then `height` middle rows. */
    for (row = 1; row <= height; row++)
        World_setMap16(object->x, object->y + row, middlePage | middle[kind]);
    if (kind >= 11)
        World_setMap16(object->x, object->y + height, 0x100 | bottom[kind]);
}

static void World_buildSmallBush(const SmwLevelObject *object)
{
    static const u8 left[5] = {0x73, 0x7A, 0x85, 0x88, 0xC3};
    static const u8 middle[5] = {0x74, 0x7B, 0x86, 0x89, 0xC3};
    static const u8 right[5] = {0x79, 0x80, 0x87, 0x8E, 0xC3};
    const u8 type = object->size >> 4;
    const u16 width = (object->size & 0x0F) + 1;
    u16 column;

    /* GrassObj3F_SmallBushes writes one source Map16 row: left cap,
     * repeated middle, then right cap.  Bushes are decorative/non-solid. */
    if (type >= 5)
        return;
    World_setMap16(object->x, object->y, left[type]);
    for (column = 1; column + 1 < width; column++)
        World_setMap16(object->x + column, object->y, middle[type]);
    if (width > 1)
        World_setMap16(object->x + width - 1, object->y, right[type]);
}

static void World_buildVerticalPipe(const SmwLevelObject *object)
{
    static const u8 topLeft[3] = {0x33, 0x37, 0x39};
    static const u8 topRight[3] = {0x34, 0x38, 0x3A};
    const u8 height = object->size >> 4;
    const u8 kind = object->size & 0x0F;
    u8 row;

    /* Port of StdObj0F_VerticalPipes for the normal narrow/wide pipe styles
     * present in this level.  The handler writes Map16 page 1 throughout. */
    if (kind > 1 || height == 0)
        return;
    World_setMap16(object->x, object->y, topLeft[kind]);
    World_setMap16(object->x + 1, object->y, topRight[kind]);
    for (row = 1; row <= height; row++)
    {
        World_setMap16(object->x, object->y + row, 0x35);
        World_setMap16(object->x + 1, object->y + row, 0x36);
    }
}

static void World_buildSkinnyVerticalObject(const SmwLevelObject *object)
{
    const u8 height = object->size >> 4;
    u8 row;

    /* StdObj1F_SkinnyVerticalPipeBoneLog uses Map16 $153 for the first
     * column segment, $154 for repeats, and $155 for the foot. */
    if (height == 0)
        return;
    for (row = 0; row < height; row++)
        World_setMap16(object->x, object->y + row, row ? 0x154 : 0x153);
    World_setMap16(object->x, object->y + height, 0x155);
}

static void World_buildRopeOrCloudLine(const SmwLevelObject *object)
{
    const u16 tile = (object->size >> 4) ? 0x006 : 0x005;
    const u16 length = (object->size & 0x0F) + 1;
    u16 column;

    /* StdObj17 writes the selected Map16 tile on page 1, inclusive length. */
    for (column = 0; column < length; column++)
        World_setMap16(object->x + column, object->y, tile);
}

static void World_buildMidwayOrGoalPost(const SmwLevelObject *object)
{
    static const u8 midway[3][3] = {{0x2F, 0x25, 0x32}, {0x30, 0x25, 0x33}, {0x31, 0x25, 0x34}};
    static const u8 goal[3][3] = {{0x39, 0x25, 0x3C}, {0x3A, 0x25, 0x3D}, {0x3B, 0x25, 0x3E}};
    const u8 height = (object->size >> 4) + 1;
    const u8 isGoal = object->size & 0x0F;
    u8 col;
    u8 row;

    /* StdObj15 lays out three columns, each with a cap, repeated shaft,
     * and foot.  The height nibble is the inclusive vertical extent. */
    for (col = 0; col < 3; col++)
    {
        World_setMap16(object->x + col, object->y, isGoal ? goal[0][col] : midway[0][col]);
        for (row = 1; row + 1 < height; row++)
            World_setMap16(object->x + col, object->y + row, isGoal ? goal[1][col] : midway[1][col]);
        if (height > 1)
            World_setMap16(object->x + col, object->y + height - 1, isGoal ? goal[2][col] : midway[2][col]);
    }
}

static void World_buildDiagonalPipe(const SmwLevelObject *object)
{
    static const u8 tiles[16] = {0xC4,0xC5,0xC7,0xEC,0xED,0xC6,0xC7,0xEE,
                                 0x59,0x5A,0xEF,0xC7,0xEE,0x59,0x5B,0x5C};
    const u8 rows = (object->size >> 4) + 1;
    u8 row;
    u8 tileIndex = 0;
    u8 width = 1;

    /* GrassObj39 grows each row while descending one cell left; after the
     * first three strips the source repeats its middle six-tile pattern. */
    for (row = 0; row < rows; row++)
    {
        u8 col;
        for (col = 0; col < width; col++)
        {
            World_setMap16(object->x - (s16)row + col, object->y + row,
                           tiles[tileIndex < 16 ? tileIndex : 11]);
            if (tileIndex < 16) tileIndex++;
            if (tileIndex == 16) tileIndex = 11;
        }
        width += 2;
        if (row == 2) width--;
    }
    World_setMap16(object->x - rows, object->y + rows, 0x1EB);
}

static void World_buildDiagonalLedge(const SmwLevelObject *object)
{
    const u8 width = (object->size & 0x0F) + 1;
    const u8 depth = (object->size >> 4) + 1;
    u8 row;

    /* GrassObjXX builds a descending left-facing dirt bank.  Keep the
     * source Map16 edge pieces and fill the intervening dirt cells. */
    for (row = 0; row < width; row++)
    {
        const u16 x = object->x - row;
        World_setMap16(x, object->y + row, 0x1AA);
        World_setMap16(x + 1, object->y + row, 0x1A1);
        if (row > 0)
        {
            u8 fill;
            for (fill = 1; fill < row; fill++)
                World_setMap16(x + 1 + fill, object->y + row, 0x03F);
            World_setMap16(object->x + 1, object->y + row, 0x1A6);
        }
    }
    for (row = 0; row < depth; row++)
    {
        const u16 y = object->y + width + row;
        World_setMap16(object->x - width + row, y, 0x1F7);
        World_setMap16(object->x - width + row + 1, y, 0x1A6);
    }
}

static void World_buildSteepRightSlope(const SmwLevelObject *object)
{
    const u8 rows = (object->size >> 4) + 1;
    u8 row;

    /* StdObj12 dispatches type 4 (0x54) to SteepRightSlope.  Its Map16
     * writes alternate the source AF ramp face with E4 at the lower edge. */
    for (row = 0; row < rows; row++)
    {
        World_setMap16(object->x + row, object->y + row, 0x1AF);
        World_setMap16(object->x + row, object->y + row + 1, 0x1E4);
    }
}

static void World_buildLevel105(void)
{
    u16 i;

    memset(levelMap16, 0xFF, sizeof(levelMap16));
    for (i = 0; i < SMW_LEVEL_OBJECT_COUNT; i++)
    {
        const SmwLevelObject *object = &smwLevelObjects[i];
        /* Grassland dispatch: $13 is GroundEdgesAndVine; $14 and $21 are
         * StandardLedgeEntry.  These mappings come from smw_0d.c. */
        if (object->id == 0x13)
            World_buildGroundEdge(object);
        else if (object->id == 0x14 || object->id == 0x21)
            World_buildStandardLedge(object);
        else if (object->id == 0x3F)
            World_buildSmallBush(object);
        else if (object->id == 0x0F)
            World_buildVerticalPipe(object);
        else if (object->id == 0x1F)
            World_buildSkinnyVerticalObject(object);
        else if (object->id == 0x12)
            World_buildSteepRightSlope(object);
        else if (object->id == 0x15)
            World_buildMidwayOrGoalPost(object);
        else if (object->id == 0x17)
            World_buildRopeOrCloudLine(object);
        else if (object->id == 0x39)
            World_buildDiagonalPipe(object);
        else if (object->id == 0x3A)
            World_buildDiagonalLedge(object);
    }
}

static void World_drawColumn(u16 worldX)
{
    u16 y;
    const u16 planeX = worldX % WORLD_PLANE_WIDTH_TILES;
    const u16 mapX = worldX / 2;

    /* Todo sale del Map16 del nivel (antes las 64 primeras columnas venían de una captura de VRAM
     * del SNES incompleta: faltaba el suelo entre x=390 y 515). Map16 guarda los cuartos en orden
     * arriba-izq, abajo-izq, arriba-der, abajo-der. */
    for (y = 0; y < WORLD_HEIGHT_TILES; y++)
    {
        const u16 mapY = y / 2;
        const u16 map16 = (worldX < WORLD_WIDTH_TILES && mapY < WORLD_MAP16_HEIGHT)
                              ? *World_map16At(mapX, mapY)
                              : 0xFFFF;
        VDP_setTileMapXY(BG_A, World_cellAttr(map16, (u8)(((worldX & 1) * 2) + (y & 1))), planeX, y);
    }
}

static void World_loadLevelMap(void)
{
    u16 i;
    for (i = 0; i < WORLD_MAP16_WIDTH * WORLD_MAP16_HEIGHT; i++)
    {
        const u16 t = smw105RuntimeLevelMap16[i];
        levelMap16[i] = (t == 0x0025) ? 0xFFFF : t;
    }
}

void World_init(void)
{
    u16 x;
    u16 paletteColors[64];

    hasGoalSprite = FALSE;
    World_buildLevel105();
    /* El mapa reconstruido desde los objetos aún no tiene todos los tipos (faltaba la colina con
     * cuesta 1AA y el suelo pasado x=256). Se usa el mapa Map16 real que deja LoadLevel en la WRAM
     * del SNES (tools/extract_smw105_runtime_map.py); el bloque vacío $025 pasa a 0xFFFF, que es
     * lo que World_drawColumn trata como transparente. */
    World_loadLevelMap();
    for (x = 0; x < SMW_LEVEL_SPRITE_COUNT; x++)
    {
        if (smwLevelSprites[x].id == 0x7B)
        {
            goalSpriteX = smwLevelSprites[x].x;
            goalSpriteY = smwLevelSprites[x].y;
            hasGoalSprite = TRUE;
            break;
        }
    }
    VDP_setPlaneSize(64, 64, TRUE);
    /* Use the decomp's actual level-105 VRAM after all source uploads. This
     * preserves runtime-modified patterns while keeping SNES tile indices. */
    VDP_loadTileData(smw105PaletteVariantTiles,
                     TILE_BASE + 256,
                     SMW105_PALETTE_VARIANT_COUNT, DMA);
    memcpy(paletteColors, smw105GenesisPalettes, sizeof(paletteColors));
    paletteColors[0] = smw105PaletteSky[SMW105_BG_COLOR_SETTING & 0x0F];
    PAL_setColors(0, paletteColors, 64, DMA);
    /* Con la pantalla apagada la Genesis enseña el color de fondo: mientras se carga, uno negro
     * (el 0 de la paleta 1, que nunca se dibuja); main pone el del cielo (0) cuando ya está todo negro */
    VDP_setBackgroundColor(16);
    VDP_clearPlane(BG_A, TRUE);
    VDP_clearPlane(BG_B, TRUE);
    World_drawLayer2Background();
    for (x = 0; x < WORLD_PLANE_WIDTH_TILES; x++)
        World_drawColumn(x);

    cameraX = 0;
    cameraY = SMW_LEVEL_CAMERA_Y;
    cameraTileX = 0;
    VDP_setHorizontalScroll(BG_A, 0);
    /* SGDK defines positive V scroll as moving the plane up.  Player screen
     * coordinates use worldY-cameraY, so the BG must receive +cameraY. */
    VDP_setVerticalScroll(BG_A, (s16)cameraY);
    World_updateLayer2Scroll();
}

bool World_isSolid(s16 pixelX, s16 pixelY)
{
    s16 tileX;
    s16 tileY;

    if (pixelX < 0 || pixelX >= WORLD_WIDTH_TILES * WORLD_TILE_SIZE)
    {
        return TRUE;
    }
    if (pixelY < 0 || pixelY >= WORLD_HEIGHT_TILES * WORLD_TILE_SIZE)
    {
        return FALSE;
    }

    tileX = pixelX / WORLD_TILE_SIZE;
    tileY = pixelY / WORLD_TILE_SIZE;
    return World_map16IsSolidAt(*World_map16At((u16)tileX / 2, (u16)tileY / 2),
                                pixelX, pixelY);
}

/* Equivalent to the Map16 pair returned by GetPlayerLevelCollisionMap16ID_Entry2
 * for the horizontal level layout used by level 105. */
u16 World_getMap16AtPixel(s16 pixelX, s16 pixelY)
{
    const u16 mapX = (u16)pixelX / 16;
    const u16 mapY = (u16)pixelY / 16;

    if (pixelX < 0 || pixelY < 0 || mapX >= WORLD_MAP16_WIDTH || mapY >= WORLD_MAP16_HEIGHT)
        return 0x0025;
    return *World_map16At(mapX, mapY);
}


void World_resetCamera(void)
{
    s_camera_first_update = TRUE;
}

/* Scroll vertical de HandleStandardLevelCameraScroll_00F7F4 (00f7f4). playerTop es player_ypos (arriba
 * de la caja de 32 px). En el nivel 105 el ajuste de scroll vertical ($1412) es 2: la cámara solo
 * sube si Mario vuela, trepa, etc. (nada de eso existe aún), así que se queda abajo en $C0 aunque
 * salte; ese es el comportamiento del original (comprobado en el SNES: $1C = $C0 todo el nivel). */
#define LEVEL_VERT_SCROLL_SETTING 2
#define CAMERA_Y_BOTTOM 0xC0
static u8 s_scroll_up_to_player; /* flag_scroll_up_to_player ($1404) */
static u8 s_enable_vert_scroll;  /* flag_enable_vert_scroll ($13F1) */

static void World_verticalScroll(s16 playerTop, bool inAir)
{
    static const s16 kDeadZone[2] = { 0x64, 0x7C };   /* DATA_00F69F */
    static const s16 kMaxStep[3] = { -3, 5, -6 };     /* DATA_00F6A7 */
    static const s16 kMinY[3] = { 0, 0, CAMERA_Y_BOTTOM }; /* DATA_00F6AD */
    const s16 rel = (s16)(playerTop - (s16)cameraY);
    u8 v = rel >= 112 ? 1 : 0;
    s16 step = (s16)(rel - kDeadZone[v]);
    s16 y;

    if ((v == 0 && step >= 0) || (v == 1 && step < 0))
    {
        v = 1; /* dentro de la zona muerta */
        step = 0;
    }
    if (step < 0)
    {
        if (LEVEL_VERT_SCROLL_SETTING != 1 && !s_enable_vert_scroll)
            v = 2; /* sin vuelo ni enredadera: no puede subir de $C0 */
        else if (!s_scroll_up_to_player)
        {
            if (inAir)
                return; /* en el aire no sube; espera a que Mario aterrice */
            s_scroll_up_to_player = 1;
        }
    }
    else
        s_scroll_up_to_player = 0;

    if (v == 1 ? step > kMaxStep[v] : step < kMaxStep[v])
        step = kMaxStep[v];
    y = (s16)((s16)cameraY + step);
    if (y < kMinY[v])
        y = kMinY[v];
    if (y > CAMERA_Y_BOTTOM)
    {
        y = CAMERA_Y_BOTTOM;
        s_enable_vert_scroll = 0;
    }
    cameraY = (u16)y;
}

void World_updateCamera(s16 playerWorldX, s16 playerWorldY, bool playerInAir)
{
    s16 targetX = playerWorldX - 160;
    const s16 maxCameraX = WORLD_WIDTH_TILES * WORLD_TILE_SIZE - 320;
    u16 nextCameraTileX;

    if (targetX < 0)
    {
        targetX = 0;
    }
    if (targetX > maxCameraX)
    {
        targetX = maxCameraX;
    }

    if (s_camera_first_update)
    {
        /* LoadLevel coloca la capa 1 en la Y inicial del nivel (LevelInfo: 192 en el 105) */
        cameraY = SMW_LEVEL_CAMERA_Y;
        s_scroll_up_to_player = 0;
        s_enable_vert_scroll = 0;
        s_camera_first_update = FALSE;
    }
    else
        World_verticalScroll(playerWorldY, playerInAir);

    cameraX = (u16)targetX;
    nextCameraTileX = cameraX / WORLD_TILE_SIZE;

    if (nextCameraTileX > cameraTileX + WORLD_PLANE_WIDTH_TILES ||
        cameraTileX > nextCameraTileX + WORLD_PLANE_WIDTH_TILES)
    {
        u16 worldX;
        for (worldX = nextCameraTileX; worldX < nextCameraTileX + WORLD_PLANE_WIDTH_TILES; worldX++)
        {
            if (worldX < WORLD_WIDTH_TILES)
                World_drawColumn(worldX);
        }
    }
    else if (nextCameraTileX > cameraTileX)
    {
        u16 worldX;
        for (worldX = (u16)(cameraTileX + WORLD_PLANE_WIDTH_TILES);
             worldX <= (u16)(nextCameraTileX + WORLD_PLANE_WIDTH_TILES - 1) && worldX < WORLD_WIDTH_TILES;
             worldX++)
            World_drawColumn(worldX);
    }
    else if (nextCameraTileX < cameraTileX)
    {
        s16 worldX;
        for (worldX = (s16)cameraTileX - 1; worldX >= (s16)nextCameraTileX; worldX--)
            World_drawColumn((u16)worldX);
    }

    cameraTileX = nextCameraTileX;
    VDP_setHorizontalScroll(BG_A, -(s16)(cameraX % (WORLD_PLANE_WIDTH_TILES * WORLD_TILE_SIZE)));
    VDP_setVerticalScroll(BG_A, (s16)cameraY);
    World_updateLayer2Scroll();
}

u16 World_getCameraX(void)
{
    return cameraX;
}

u16 World_getCameraY(void)
{
    return cameraY;
}

bool World_touchGoal(s16 playerWorldX, s16 playerWorldY)
{
    u16 relativeX;
    u16 playerYPage;

    if (!hasGoalSprite)
    {
        return FALSE;
    }

    /* Spr07B_GoalTape initializes its horizontal test origin at sprite X - 8. */
    relativeX = (u16)(playerWorldX - (s16)(goalSpriteX - 8));
    if (relativeX >= 16)
    {
        return FALSE;
    }

    /* The decomp compares the player's high byte plus a low-byte carry. */
    playerYPage = (u16)playerWorldY >> 8;
    if ((goalSpriteY & 0x00FF) < ((u16)playerWorldY & 0x00FF))
    {
        playerYPage++;
    }

    /* Horizontal and vertical bounds from Spr07B_GoalTape in the decomp. */
    return ((goalSpriteY >> 8) & 1) >= playerYPage;
}

/* UploadLevelAnimations_YellowFlash: CGRAM $64 = kGlobalPalettes_Flashing[(counter_local_frames &
 * 0x1C) >> 2] every frame. The captured palettes hold only the placeholder (magenta) of that colour,
 * so coins, ? blocks and Yoshi coins need this to look right. Queued for the next VBlank. */
void World_updatePaletteAnimation(u16 frameCounter)
{
    static u16 lastStep = 0xFFFF;
    const u16 step = (frameCounter & 0x1C) >> 2;

    /* HandleLevelTileAnimations: el bloque giratorio ($048, teselas $EA-$ED) cambia de dibujo
     * cuando (contador & 7) == 1, con el dibujo (contador & $18) >> 3 */
    if ((frameCounter & 7) == 1)
    {
        const u16 phase = (frameCounter & 0x18) >> 3;
        VDP_loadTileData(&smwTurnBlockAnimTiles[phase * SMW_TURNBLOCK_ANIM_TILES * 8],
                         TILE_BASE + 256 + smwTurnBlockAnimVariant[0], SMW_TURNBLOCK_ANIM_TILES, DMA_QUEUE);
    }

    if (step == lastStep)
        return;
    lastStep = step;
    PAL_setColors(SMW_FLASH_CRAM_INDEX, &smwFlashingYellow[step], 1, DMA_QUEUE);
}

/* ======== Bloques que cambian durante el juego ========
 * Traducido de smw_00.c (RunPlayerBlockCode_00F309, CheckIfBlockWasHit, GenerateTile) y smw_02.c
 * (SpawnBounceSprite, BounceSpr01_TurnBlock, BounceSpr07_SpinningTurnBlock). */

/* kGenerateTile: número de "tile a generar" -> Map16 (1-8 página 0, 9-23 página 1) */
static const u8 kGenTilePage0[9] = { 0x25, 0x25, 0x25, 0x25, 0x06, 0x49, 0x48, 0x2B, 0xA2 };
static const u8 kGenTilePage1[15] = { 0x52, 0x1B, 0x23, 0x1E, 0x32, 0x13, 0x15, 0x16, 0x2B, 0x2C, 0x12, 0x68, 0x69, 0x32, 0x5E };
/* kCheckIfBlockWasHit_DATA_00F05C / F0A4 / F0C8, por Map16 $111-$12D */
static const u8 kHitBounce[29] = { 0x1, 0x5, 0x1, 0x2, 0x1, 0x1, 0x0, 0x0, 0x0, 0x0, 0x0, 0x0, 0x0, 0x6, 0x2, 0x2, 0x2, 0x2, 0x2, 0x2, 0x2, 0x2, 0x2, 0x2, 0x2, 0x3, 0x3, 0x4, 0x2 };
static const u8 kHitSides[29] = { 0xc, 0x8, 0xc, 0x8, 0xc, 0xf, 0x8, 0x8, 0x8, 0x8, 0x8, 0x8, 0x8, 0x8, 0x8, 0x8, 0x8, 0x8, 0x8, 0x8, 0x8, 0x8, 0x8, 0x8, 0x8, 0x3, 0x3, 0x8, 0x8 };
static const u8 kHitTileAfter[29] = { 0xe, 0x13, 0xe, 0xd, 0xe, 0x10, 0xd, 0xd, 0xd, 0xd, 0xa, 0xd, 0xd, 0xc, 0xd, 0xd, 0xd, 0xd, 0xb, 0xd, 0xd, 0x16, 0xd, 0xd, 0xd, 0x11, 0x11, 0x12, 0xd };

#define BOUNCE_SLOTS 4
#define BOUNCE_SPINNING 7
typedef struct {
    u8 id;        /* bounce_spr_spriteid: 1-6 rebote normal, 7 bloque giratorio */
    u8 status;
    u8 timer;
    u8 despawn;   /* bounce_spr07_spinning_turn_block_despawn_timer */
    u8 endTile;   /* bounce_spr_map16_tile_to_spawn */
    u16 mx, my;   /* celda Map16 */
    s16 y;        /* desplazamiento vertical en 1/16 px */
    s8 vy;
    u16 look;     /* Map16 que se dibuja mientras rebota */
} BounceBlock;

static BounceBlock s_bounce[BOUNCE_SLOTS];
static u8 s_bounceOverwrite;
static u16 s_coins;
static u8 s_yoshiCoins;

static void World_setCell(u16 mx, u16 my, u16 tile)
{
    const u16 col = mx * 2;
    u8 dx;

    if (mx >= WORLD_MAP16_WIDTH || my >= WORLD_MAP16_HEIGHT)
        return;
    *World_map16At(mx, my) = (tile == 0x0025) ? 0xFFFF : tile;
    for (dx = 0; dx < 2; dx++)
    {
        const u16 x = col + dx;
        u8 dy;
        if (x < cameraTileX || x >= cameraTileX + WORLD_PLANE_WIDTH_TILES)
            continue; /* columna aún no dibujada: ya saldrá bien cuando entre */
        for (dy = 0; dy < 2; dy++)
            VDP_setTileMapXY(BG_A, World_cellAttr(tile, (u8)(dx * 2 + dy)), x % WORLD_PLANE_WIDTH_TILES, my * 2 + dy);
    }
}

static u16 World_genTileMap16(u8 gen)
{
    if (gen < 9)
        return kGenTilePage0[gen];
    return 0x100 | kGenTilePage1[gen - 9];
}

static bool s_gotMidpoint;     /* flag_got_midpoint */
static bool s_midwayEntrance;  /* ow_level_tile_settings[$105] & $40 */
/* LoadLevel (smw_05.c, 05d796): entrada de la cabecera ($05F000/$05F200 del 105: x $010, y $160) y,
 * con el punto de control, la pantalla de $05F400 >> 4 (9) en el byte alto de la x: $910 */
#define MIDWAY_SCREEN 9

void World_levelEnded(bool died)
{
    s_midwayEntrance = died ? (s_midwayEntrance || s_gotMidpoint) : FALSE;
}

void World_forgetMidway(void)
{
    s_midwayEntrance = FALSE;
}

s16 World_getStartX(void)
{
    return s_midwayEntrance ? (s16)((MIDWAY_SCREEN << 8) | (SMW_LEVEL_START_X & 0xFF)) : SMW_LEVEL_START_X;
}

s16 World_getStartY(void)
{
    return SMW_LEVEL_START_Y;
}

bool World_touchPoint(s16 pixelX, s16 pixelY, s16 playerX, s16 playerY)
{
    u16 mx, my, t;
    if (pixelX < 0 || pixelY < 0)
        return FALSE;
    mx = (u16)pixelX >> 4;
    my = (u16)pixelY >> 4;
    if (mx >= WORLD_MAP16_WIDTH || my >= WORLD_MAP16_HEIGHT)
        return FALSE;
    t = *World_map16At(mx, my);
    if (t >> 8)
        return FALSE; /* solo página 0 (y 0xFFFF = vacío) */
    switch ((u8)t)
    {
    case 0x2B:
    case 0x2C: /* moneda: GiveCoins_OneCoin y GenerateTile(1) */
        s_coins++;
        Hud_giveCoins(1);
        World_setCell(mx, my, 0x0025);
        Items_spawnGlitter(pixelX & ~0xF, pixelY & ~0xF);
        break;
    case 0x2D: /* moneda Yoshi, mitad de arriba: EraseYoshiCoin borra esta y la de abajo */
    case 0x2E: /* mitad de abajo: primero sube 16 px */
        if ((u8)t == 0x2E && my)
            my--;
        s_yoshiCoins++;
        s_coins++;
        Hud_collectYoshiCoin(playerX, playerY); /* puntos (1000, 2000...) en Mario y una moneda */
        World_setCell(mx, my, 0x0025);
        World_setCell(mx, my + 1, 0x0025);
        break;
    case 0x38: /* RunPlayerBlockCode_00F2C9: la barra de mitad de nivel */
        World_setCell(mx, my, 0x0025);
        Items_spawnGlitter(pixelX & ~0xF, pixelY & ~0xF); /* SpawnGlitterEffectForCoin */
        s_gotMidpoint = TRUE;
        return TRUE;
    default:
        break;
    }
    return FALSE;
}

/* CheckIfBlockWasHit con j = 0 (golpe desde abajo con la cabeza) */
/* CheckIfBlockWasHit_Entry3 (00f17f): qué suelta cada bloque. kCheckIfBlockWasHit_DATA_00F080 da el
 * objeto (r5) por dos (el bit 0 = "champiñón si Mario es pequeño"); los negativos lo toman de
 * kCheckIfBlockWasHit_DATA_00F100 según la x del golpe. r5: 1 champiñón, 2 flor, 3 estrella, 4 pluma,
 * 5 1UP, 6 moneda... (kSpawnBounceSprite_SpriteInBlock) */
static const u8 kBlockContents[29] = { 0x80, 0x0, 0x0, 0x1e, 0x0, 0x0, 0x5, 0x9, 0x6, 0x81, 0xe, 0xc, 0x14, 0x0, 0x5,
                                       0x9, 0x6, 0x7, 0xe, 0xc, 0x16, 0x18, 0x1a, 0x1a, 0x0, 0x9, 0x0, 0x0, 0xff };
static const u8 kBlockContentsByX[32] = { 0x5, 0x9, 0x6, 0x5, 0x9, 0x6, 0x5, 0x9, 0x6, 0x5, 0x9, 0x6, 0x5, 0x9, 0x6, 0x5,
                                          0x7, 0xa, 0x10, 0x7, 0xa, 0x10, 0x7, 0xa, 0x10, 0x7, 0xa, 0x10, 0x7, 0xa, 0x10, 0x7 };

static void World_spawnBlockItem(u8 a, s16 pixelX, u16 mx, u16 my, u8 powerup)
{
    u8 v2 = kBlockContents[a];
    u8 r5;
    if (v2 == 0xFF)
        return; /* bloque de la estrella verde: aún no */
    if (v2 & 0x80)
        v2 = kBlockContentsByX[(u8)((((u8)pixelX) >> 1) + ((v2 & 1) ? 0x80 : 0)) >> 3];
    r5 = v2 >> 1;
    if (v2 & 1) {
        if (r5 != 3) {
            if (!powerup)
                r5 = 1;
        } else {
            r5 = 6; /* sin estrella: moneda */
        }
    }
    switch (r5) {
    case 1: Items_spawnFromBlock(ITEM_MUSHROOM, (s16)(mx << 4), (s16)(my << 4)); break;
    case 2: Items_spawnFromBlock(ITEM_FLOWER, (s16)(mx << 4), (s16)(my << 4)); break;
    case 5: Items_spawnFromBlock(ITEM_ONEUP, (s16)(mx << 4), (s16)(my << 4)); break;
    default: break; /* estrella, pluma, monedas, enredadera: aún no */
    }
}

void World_setBlockPriority(u16 mx, u16 my, bool high)
{
    const u16 tile = mx < WORLD_MAP16_WIDTH && my < WORLD_MAP16_HEIGHT ? *World_map16At(mx, my) : 0xFFFF;
    u8 dx, dy;
    if (tile == 0xFFFF)
        return;
    for (dx = 0; dx < 2; dx++)
    {
        const u16 x = mx * 2 + dx;
        if (x < cameraTileX || x >= cameraTileX + WORLD_PLANE_WIDTH_TILES)
            continue;
        for (dy = 0; dy < 2; dy++)
        {
            u16 attr = World_cellAttr(tile, (u8)(dx * 2 + dy));
            if (high)
                attr |= TILE_ATTR_PRIORITY_MASK;
            VDP_setTileMapXY(BG_A, attr, x % WORLD_PLANE_WIDTH_TILES, my * 2 + dy);
        }
    }
}

void World_hitBlock(s16 pixelX, s16 pixelY, u8 powerup)
{
    u16 mx, my, t;
    u8 a, slot;
    BounceBlock *b;

    if (pixelX < 0 || pixelY < 0)
        return;
    mx = (u16)pixelX >> 4;
    my = (u16)pixelY >> 4;
    if (mx >= WORLD_MAP16_WIDTH || my >= WORLD_MAP16_HEIGHT)
        return;
    t = *World_map16At(mx, my);
    if ((t >> 8) != 1)
        return;
    a = (u8)((u8)t - 0x11);
    if (a >= 29 || !(kHitSides[a] & 8))
        return;

    for (slot = 0; slot < BOUNCE_SLOTS && s_bounce[slot].id; slot++)
        ;
    if (slot == BOUNCE_SLOTS)
    {
        /* Todos ocupados: se pisa uno, dejando ya su bloque final */
        s_bounceOverwrite = (u8)((s_bounceOverwrite + BOUNCE_SLOTS - 1) % BOUNCE_SLOTS);
        slot = s_bounceOverwrite;
        World_setCell(s_bounce[slot].mx, s_bounce[slot].my, World_genTileMap16(s_bounce[slot].endTile));
    }
    b = &s_bounce[slot];
    memset(b, 0, sizeof(*b));
    b->id = (u8)(kHitBounce[a] + 1);
    b->endTile = kHitTileAfter[a];
    b->mx = mx;
    b->my = my;
    b->timer = 8;
    b->vy = -64; /* kSpawnBounceSprite_BlockBounceYSpeed[0] = $C0 */
    b->despawn = (b->id == BOUNCE_SPINNING) ? 0xFF : 0;
    /* Lo que se ve mientras rebota: el bloque giratorio sigue siendo el mismo; los "?" ya salen
     * como bloque usado (kBounceSpriteGFXRt_Tiles) */
    b->look = (b->id == BOUNCE_SPINNING || b->id == 1) ? t : World_genTileMap16(b->endTile);
    World_spawnBlockItem(a, pixelX, mx, my, powerup);
}

void World_updateBlocks(bool locked)
{
    u8 i;
    if (locked)
        return; /* flag_sprites_locked: con Mario muriendo todo se para */
    for (i = 0; i < BOUNCE_SLOTS; i++)
    {
        BounceBlock *b = &s_bounce[i];
        if (!b->id)
            continue;
        if (b->timer)
            b->timer--;
        if (!b->status)
        {
            b->status = 1;
            World_setCell(b->mx, b->my, 0x152); /* bloque invisible sólido mientras rebota */
        }
        if (b->id == BOUNCE_SPINNING)
        {
            if (b->timer == 1)
            {
                b->y = 0;
                World_setCell(b->mx, b->my, World_genTileMap16(6)); /* $048: girando, se atraviesa */
            }
            else if (b->timer)
            {
                b->y += b->vy;
                b->vy = (s8)(b->vy + 0x13); /* kBounceSpr07_SpinningTurnBlock_YAcceleration[0] */
            }
            if (b->despawn)
                b->despawn--;
            else
            {
                World_setCell(b->mx, b->my, World_genTileMap16(b->endTile));
                b->id = 0;
            }
        }
        else
        {
            b->y += b->vy;
            b->vy = (s8)(b->vy + 0x10); /* kBounceSpr01_TurnBlock_YAcceleration[0] */
            if (!b->timer)
            {
                World_setCell(b->mx, b->my, World_genTileMap16(b->endTile));
                b->id = 0;
            }
        }
    }
}

u16 World_renderBlocks(u16 firstSprite)
{
    u16 n = 0;
    u8 i;
    for (i = 0; i < BOUNCE_SLOTS; i++)
    {
        const BounceBlock *b = &s_bounce[i];
        u8 q;
        s16 sx, sy;
        if (!b->id || (b->id == BOUNCE_SPINNING && b->timer <= 1))
            continue;
        sx = (s16)(b->mx * 16 - cameraX);
        sy = (s16)(b->my * 16 + (b->y >> 4) - cameraY);
        if (sx < -16 || sx > 320 || sy < -16 || sy > 224)
            continue;
        for (q = 0; q < 4; q++)
        {
            VDP_setSpriteFull(firstSprite + n, sx + (q >> 1) * 8, sy + (q & 1) * 8, SPRITE_SIZE(1, 1),
                              World_cellAttr(b->look, q), (u8)(firstSprite + n + 1));
            n++;
        }
    }
    return n;
}

u16 World_getCoins(void) { return s_coins; }
u8 World_getYoshiCoins(void) { return s_yoshiCoins; }

/* Mario murió: el nivel vuelve a estar como al cargarlo (monedas, bloques) y la cámara al principio */
void World_resetLevel(void)
{
    u16 x;
    memset(s_bounce, 0, sizeof(s_bounce));
    s_coins = 0;
    s_yoshiCoins = 0;
    s_gotMidpoint = FALSE;
    World_loadLevelMap();
    if (s_midwayEntrance)
    {
        /* ExtObj46_MidwayBar no se dibuja: ni la barra ($38) ni su enganche ($35, queda el poste $30) */
        u16 i;
        for (i = 0; i < WORLD_MAP16_WIDTH * WORLD_MAP16_HEIGHT; i++)
            if (levelMap16[i] == 0x0038)
            {
                levelMap16[i] = 0xFFFF;
                if (i && levelMap16[i - 1] == 0x0035)
                    levelMap16[i - 1] = 0x0030;
            }
    }
    cameraX = 0;
    cameraTileX = 0;
    VDP_setHorizontalScroll(BG_A, 0);
    for (x = 0; x < WORLD_PLANE_WIDTH_TILES; x++)
        World_drawColumn(x);
    World_updateLayer2Scroll();
    s_camera_first_update = TRUE;
}
