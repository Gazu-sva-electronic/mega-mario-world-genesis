#include <genesis.h>

#include "input.h"
#include "player.h"
#include "world.h"
#include "enemies.h"
#include "smw_mario_start.h"
#include "title.h"
#include "hud.h"
#include "intro.h"
#include "overworld.h"
#include "items.h"
#include "goal.h"
#include "message.h"

/* Debug telemetry: one 8 KiB VRAM window copied to work RAM on a button chord.
 * The emulator frontend can inspect md_vram_chunk in a trace build. */
#ifdef MD_VDP_TRACE
volatile u16 md_vram_chunk[4096];
volatile u16 md_vram_chunk_address;
static void traceVramChunk(u16 address)
{
    u16 i;
    volatile u16 *data = (volatile u16 *)VDP_DATA_PORT;
    volatile u32 *control = (volatile u32 *)VDP_CTRL_PORT;
    md_vram_chunk_address = address;
    *control = VDP_READ_VRAM_ADDR(address);
    for (i = 0; i < 4096; i++)
        md_vram_chunk[i] = *data;
}
#endif



/* Mario delante, luego los bloques que rebotan y los enemigos, en una sola lista de sprites */
static u16 drawSprites(const Player *player, u16 cameraX, u16 cameraY)
{
    u16 count = Message_render(0); /* la caja del mensaje tapa todo lo demás */
    count += Player_render(player, count, cameraX, cameraY);
    count += World_renderBlocks(count);
    count += Items_render(count, cameraX, cameraY);
    count += Enemies_render(count, cameraX, cameraY);
    count += Hud_render(count, cameraX, cameraY);
    count += Goal_render(count);
    if (count == 0)
    {
        VDP_setSpriteFull(0, -32, -32, SPRITE_SIZE(1, 1), 0, 0); /* lista vacía: un sprite fuera */
        return 1;
    }
    VDP_setSpriteLink(count - 1, 0);
    return count;
}

#define MARIO_START_TILE (TILE_USER_INDEX + 64)
#define TEXT_PALETTE 3
static u16 s_levelPalette[64];

static void waitFrames(u16 frames)
{
    while (frames--)
        SYS_doVBlankProcess();
}

/* El letrero "MARIO START !" centrado como en el SNES (en 320 px, 32 más a la derecha) */
static void showMarioStartText(void)
{
    const s16 x0 = SMW_MARIO_START_SNES_X + (VDP_getScreenWidth() == 320 ? 32 : 0);
    u16 col = 0, n = 0;
    while (col < SMW_MARIO_START_COLS)
    {
        const u16 w = (SMW_MARIO_START_COLS - col) >= 4 ? 4 : (SMW_MARIO_START_COLS - col);
        VDP_setSpriteFull(n, x0 + col * 8, SMW_MARIO_START_Y,
                          SPRITE_SIZE(w, SMW_MARIO_START_ROWS),
                          TILE_ATTR_FULL(TEXT_PALETTE, TRUE, FALSE, FALSE, MARIO_START_TILE + col * SMW_MARIO_START_ROWS),
                          (u8)(n + 1));
        col += w;
        n++;
    }
    VDP_setSpriteLink(n - 1, 0);
    VDP_updateSprites(n, DMA);
}

/* Prepara el nivel con la pantalla apagada: el mapa del mundo usa otra VRAM y 256 px de ancho */
static void loadLevel(Player *player)
{
    VDP_setEnable(FALSE); /* que no se vea el nivel mientras se carga */
    VDP_setScreenWidth320();
    World_init();
    Player_init(player);
    Enemies_init();
    Items_init();
    Hud_setLayout(FALSE);
    VDP_loadTileData(smwMarioStartTiles, MARIO_START_TILE, SMW_MARIO_START_COLS * SMW_MARIO_START_ROWS, DMA);
    PAL_getColors(0, s_levelPalette, 64); /* colores del nivel, para los fundidos */
    PAL_setColors(0, palette_black, 64, DMA);
    VDP_setBackgroundColor(0);
    VDP_setEnable(TRUE);
}

/* Lo que hace el SNES al entrar en un nivel desde el mapa (que ya acaba en negro): negro
 * (GameMode10, 8 cuadros), "MARIO START !" (GameMode11, 40), negro mientras prepara el nivel
 * (GameMode12, 55; aquí se carga entonces) y el nivel aparece con un fundido (GameMode13, 30; el SNES
 * además usa mosaico). */
static void marioStart(Player *player)
{
    u32 start;
    PAL_setColors(0, palette_black, 64, DMA);
    VDP_setSpriteFull(0, -32, -32, SPRITE_SIZE(1, 1), 0, 0);
    VDP_updateSprites(1, DMA);
    waitFrames(8);

    PAL_setColors(TEXT_PALETTE * 16, smwMarioStartPalette, SMW_MARIO_START_COLORS, DMA);
    showMarioStartText();
    waitFrames(40);
    PAL_setColors(0, palette_black, 64, DMA);
    VDP_setSpriteFull(0, -32, -32, SPRITE_SIZE(1, 1), 0, 0); /* fuera el letrero antes de recargar */
    VDP_updateSprites(1, DMA);
    SYS_doVBlankProcess();
    start = vtimer;
    loadLevel(player);

    /* El nivel vuelve a empezar: Mario, enemigos, monedas y bloques como al cargarlo */
    Player_init(player);
    Enemies_reset();
    Items_reset();
    Goal_init();
    Message_init();
    World_resetLevel();
    World_updateCamera(Player_get_world_x(player), Player_get_world_y(player), FALSE);
    Hud_startLevel(300); /* tiempo de la cabecera del nivel 105 */
    PAL_setColors(0, palette_black, 64, DMA); /* Player_init vuelve a poner la paleta de Mario */
    VDP_updateSprites(drawSprites(player, World_getCameraX(), World_getCameraY()), DMA);
    while (vtimer - start < 55)
        SYS_doVBlankProcess();
    PAL_fadeInAll(s_levelPalette, 30, FALSE);
}

int main(bool hardReset)
{
    Player player;
    InputState input;
    bool paused = FALSE;
    bool locked;
    u16 camera_x, camera_y;
    u16 frameCounter = 0;
#ifdef MD_VDP_TRACE
    bool traceCaptured = FALSE;
#endif

    (void)hardReset;
    input.held = 0;
    input.pressed = 0;

    /* Initialize VDP */
    VDP_setScreenWidth320();
    VDP_setTextPalette(PAL0);

    /* Como en el SNES: Nintendo Presents, título y menús */
    Title_run();
    Hud_init();
    Intro_run();    /* casa de Yoshi con el mensaje "Welcome!" (partida nueva) */
    /* el letrero se enseña antes de cargar el nivel: sus teselas no las toca el mapa */
    VDP_loadTileData(smwMarioStartTiles, MARIO_START_TILE, SMW_MARIO_START_COLS * SMW_MARIO_START_ROWS, DMA);

    /* El mapa del mundo; con A en Yoshi's Island 1, "MARIO START !" y el nivel 105 */
    Overworld_run(TRUE);
    marioStart(&player);

    while (TRUE)
    {
        /* Read Genesis controller via SGDK */
        Input_update(&input);

#ifdef MD_VDP_TRACE
        if (!traceCaptured && (input.held & (BUTTON_START | BUTTON_B)) == (BUTTON_START | BUTTON_B))
        {
            traceVramChunk(0x2200);
            traceCaptured = TRUE;
        }
        else if (!traceCaptured && (input.held & (BUTTON_START | BUTTON_A)) == (BUTTON_START | BUTTON_A))
        {
            traceVramChunk(0x4200);
            traceCaptured = TRUE;
        }
        else if (!traceCaptured && (input.held & (BUTTON_START | BUTTON_C)) == (BUTTON_START | BUTTON_C))
        {
            traceVramChunk(0x6200);
            traceCaptured = TRUE;
        }
        else if (!traceCaptured && (input.held & (BUTTON_START | BUTTON_X)) == (BUTTON_START | BUTTON_X))
        {
            traceVramChunk(0x8200);
            traceCaptured = TRUE;
        }
        else if ((input.held & (BUTTON_START | BUTTON_A | BUTTON_B | BUTTON_C | BUTTON_X)) == 0)
            traceCaptured = FALSE;
#endif

        /* Con un mensaje en pantalla el nivel está parado (GameMode14 solo llama a DisplayMessage) */
        if (Message_active())
        {
            Message_update(&input);
            VDP_updateSprites(drawSprites(&player, World_getCameraX(), World_getCameraY()), DMA);
            SYS_doVBlankProcess();
            continue;
        }

        /* START pausa; START con abajo suelta el objeto de la caja (el SELECT del SNES; MODE también) */
        if ((input.pressed & BUTTON_START) && player.adapter.core.state == PLAYER_STATE_NORMAL && !Goal_active())
        {
            if (input.held & BUTTON_DOWN)
                player.adapter.core.drop_reserve = 1;
            else
                paused = !paused;
        }
        if (paused)
        {
            SYS_doVBlankProcess();
            continue;
        }

        /* Update physics with input and real world (en la meta, Goal cambia los botones) */
        if (Goal_prePlayer(&player.adapter.core, &input))
            Player_update(&player, &input);

        /* Mario terminó de morir (PlayerState09_Death): el nivel vuelve a empezar */
        if (player.adapter.core.state == PLAYER_STATE_DEATH && player.adapter.core.timer_end_level == 0)
        {
            World_levelEnded(TRUE);
            if (Hud_loseLife())
            {
                Hud_newGame();
                World_forgetMidway();
            } /* GAME OVER: aún no hay pantalla, se vuelve a empezar con 5 vidas */
            PAL_fadeOutAll(30, FALSE); /* GameMode0B; luego el mapa, como en el SNES */
            Overworld_run(FALSE);
            marioStart(&player);
        }

        /* DropReservedItem: SELECT en el SNES (START + abajo, o MODE en el de 6 botones) o al recibir un golpe */
        if ((input.pressed & BUTTON_MODE) || player.adapter.core.drop_reserve)
        {
            player.adapter.core.drop_reserve = 0;
            Items_dropReserve(World_getCameraX(), World_getCameraY());
        }

        /* flag_sprites_locked: con Mario muriendo, creciendo o encogiéndose todo lo demás se para */
        locked = player.adapter.core.state == PLAYER_STATE_DEATH || player.adapter.core.state == PLAYER_STATE_POWERUP;

        /* Update camera FIRST based on new player position (al morir se queda quieta) */
        if (player.adapter.core.state != PLAYER_STATE_DEATH)
            World_updateCamera(Player_get_world_x(&player), Player_get_world_y(&player), player.adapter.core.in_air != 0);
        World_updateBlocks(locked);
        if (Hud_update(locked))
            PlayerSmw_kill(&player.adapter.core, FALSE); /* se acabó el tiempo */
        /* El SNES procesa los sprites del hueco 11 al 0 y los objetos de los bloques van a los más altos:
         * si Mario toca a la vez el champiñón y un enemigo, primero crece (y ya no le hacen daño) */
        Items_update(&player.adapter.core, World_getCameraX(), World_getCameraY(), locked);
        Enemies_update(&player.adapter.core, World_getCameraX());

        /* Paleta de Mario (PlayerDraw): parpadea 32 cuadros al coger la flor; luego la de fuego */
        if (player.adapter.core.state == PLAYER_STATE_POWERUP && player.adapter.core.powerup_anim == 4)
            Player_setPalette((u8)(((frameCounter >> 2) & 3) + 4));
        else
            Player_setPalette((u8)(player.adapter.core.powerup * 2));

        /* Get UPDATED camera position for rendering */
        camera_x = World_getCameraX();
        camera_y = World_getCameraY();

        /* Final del nivel (la cinta lo empieza): al acabar, al mapa */
        if (Goal_update(&player.adapter.core))
        {
            World_levelEnded(FALSE);
            Overworld_run(FALSE);
            marioStart(&player);
            continue;
        }

        /* Render player and enemies (uses real sprites) with new camera */
        VDP_updateSprites(drawSprites(&player, camera_x, camera_y), DMA);

        if (!Goal_active()) /* el fundido de la meta manda en los colores */
            World_updatePaletteAnimation(frameCounter++);

        /* Wait for VBlank (VDP_updateSprites already called in Player_render) */
        SYS_doVBlankProcess();
    }

    return 0;
}
