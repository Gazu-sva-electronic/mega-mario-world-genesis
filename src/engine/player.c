#include "player.h"
#include "world.h"
#include "smw_player.h"

#define PLAYER_TILE_BASE (TILE_USER_INDEX + 16)
#define PLAYER_EXTRA_TILE (TILE_USER_INDEX + 168) /* manos y pies de 8x8 de Mario grande */

/* kPlayerGFXRt_PowerupTilesetIndex: pequeño, grande, capa (aún sin dibujos: como grande), fuego */
static const u8 kGfxBase[4] = { 0x00, 0x46, 0x46, 0x46 };
/* kPlayerGFXRt_DATA_00E292: parpadeo tras perder el poder (timer_player_hurt) */
static const u8 kHurtBlink[16] = { 1, 1, 1, 1, 2, 2, 2, 2, 4, 4, 4, 4, 8, 8, 8, 8 };

static u8 s_last_gfx = 0xFF;
static u8 s_last_palette = 0xFF;

void Player_init(Player *player)
{
    PhysicsAdapter_init(&player->adapter);
    player->animationFrame = 0;

    VDP_loadTileData(smwPlayerPoseTiles[0], PLAYER_TILE_BASE, 8, DMA);
    VDP_loadTileData(smwPlayerExtraTiles, PLAYER_EXTRA_TILE, SMW_PLAYER_EXTRA_COUNT, DMA);
    PAL_setColors(48, smwPlayerPalette, 16, DMA);
    s_last_gfx = 0xFF;
    s_last_palette = 0;
}

void Player_update(Player *player, const InputState *input)
{
    player->animationFrame++;
    PhysicsAdapter_update(&player->adapter, input);
}

/* La paleta de Mario (kPlayerGFXRt_PalettePointers): normal, fuego o la que parpadea al coger la flor */
void Player_setPalette(u8 index)
{
    if (index == s_last_palette)
        return;
    s_last_palette = index;
    PAL_setColors(48, smwPlayerPalettes[index & 7], 16, DMA_QUEUE);
}

/* PlayerGFXRt (00e2bd): dos piezas de 16x16 (cabeza y cuerpo) y hasta dos de 8x8 */
u16 Player_render(const Player *player, u16 firstSprite, u16 cameraX, u16 cameraY)
{
    const PlayerCore *p = &player->adapter.core;
    const u8 pose = p->pose;
    const u8 facing = p->facing;
    const u8 gfx = pose < 0x3D ? (u8)(kGfxBase[p->powerup & 3] + pose) : pose;
    const u8 xyPose = pose < SMW_PLAYER_POSE_XY_COUNT ? pose : SMW_PLAYER_POSE_XY_COUNT - 1;
    const bool locked = p->state == PLAYER_STATE_DEATH || p->state == PLAYER_STATE_POWERUP;
    const bool hflip = (facing == 1); /* los dibujos miran a la izquierda */
    s16 screenX = PhysicsAdapter_get_screen_x(&player->adapter, cameraX);
    s16 screenY = PhysicsAdapter_get_screen_y(&player->adapter, cameraY);
    u16 n = firstSprite;
    u8 part;

    /* Las teselas se suben solo al cambiar de dibujo */
    if (gfx != s_last_gfx && gfx < SMW_PLAYER_GFX_COUNT)
    {
        VDP_loadTileData(smwPlayerPoseTiles[gfx], PLAYER_TILE_BASE, 8, DMA);
        s_last_gfx = gfx;
    }

    /* Fuera de la pantalla no se dibuja: las coordenadas de sprite del VDP dan la vuelta cada 512 px
     * y Mario, al caer muerto por debajo, volvía a salir por arriba */
    if (screenY < -48 || screenY > 240 || screenX < -48 || screenX > 336)
        return 0;
    /* Parpadeo de timer_player_hurt (no mientras todo está parado) */
    if (p->hurt_timer && !locked && !(p->hurt_timer & kHurtBlink[p->hurt_timer >> 3]))
        return 0;

    /* El SNES sube 1 px a Mario pequeño y 1 más en los pasos de andar (player_walking_frame) */
    if (p->powerup)
        screenY++;
    if (pose < 0x0A && p->anim_frame > (p->powerup ? 1 : 0))
        screenY--;

    for (part = 0; part < 4; part++)
    {
        const u8 t = smwPlayerGfxParts[gfx][part];
        const s16 x = screenX + smwPlayerPoseXY[xyPose][facing][part][0];
        const s16 y = screenY + smwPlayerPoseXY[xyPose][facing][part][1];
        if (t == SMW_PLAYER_PART_NONE)
            continue;
        if (part < 2)
            VDP_setSpriteFull(n, x, y, SPRITE_SIZE(2, 2),
                              TILE_ATTR_FULL(PAL3, FALSE, FALSE, hflip, PLAYER_TILE_BASE + t * 4), (u8)(n + 1));
        else
            VDP_setSpriteFull(n, x, y, SPRITE_SIZE(1, 1),
                              TILE_ATTR_FULL(PAL3, FALSE, FALSE, hflip,
                                             t == SMW_PLAYER_PART_BODY_TILE ? PLAYER_TILE_BASE + 4 : PLAYER_EXTRA_TILE + t),
                              (u8)(n + 1));
        n++;
    }
    return n - firstSprite; /* main.c cierra la lista tras los demás sprites */
}
