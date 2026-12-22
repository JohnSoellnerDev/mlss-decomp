/* Starts the minigames, and the core of the mine cart game: Mario and Luigi ride through a dark mine, each
 * on his own track, and collect diamonds; Mario's light shows the way and shrinks until they pick up a
 * battery. The steps of the game and the smaller objects are in transition_states.c. */

#include "global.h"
#include "struct/dialog_window.h"
#include "struct/vec.h"
#include "struct/sprite.h"
#include "struct/cart_game.h"
#include "struct/cart_mode.h"
#include "struct/sys.h"
#include "system/ram_routines.h"
#include "minigame/jump_rope.h"
#include "minigame/slot_puzzle.h"
#include "minigame/stack_game.h"
#include "scene/digit_counter.h"
#include "scene/obj_blocks.h"
#include "scene/scene_obj.h"
#include "scene/scene_setup.h"
#include "scene/sprite_nodes.h"
#include "scene/transition_states.h"
#include "system/agb_main.h"
#include "text/text_window.h"
#include "actor/leaper.h"
#include "actor/light_chaser.h"
#include "scene/transition_scene.h"
#include "effect/banner_effects.h"
#include "effect/effect_scene.h"
#include "system/mt19937.h"
#include "agb/libagbsyscall.h"
#include "struct/obj_list_head.h"
#include "globals.h"
#include "struct/cart_obj.h"
#include "struct/task.h"

extern const u8 gCartGameClass[];
extern const u8 gHeapTagCartGame[];
extern const u8 gHeapTagMinigamePach[];
extern const u8 gHeapTagMinigameRope[];
extern const u8 gHeapTagMinigameKOr[];
extern const u8 gHeapTagMinigameKR4[];

/* Starts a minigame once the room before it is unloaded. The mine cart game begins with its tutorial or at
 * the level reached. */
void minigame_start(s32 minigame)
{
    void *state;

    switch (minigame)
    {
    case MINIGAME_CART:
        sprites_init(0, 0, 0, 0xBF);
        gCartMode.level = game_var_read(CART_VAR_MODE);
        if (CART_LEVEL != 0)
        {
            if (read_var(VAR_CART_LEVEL) == 0)
                gCartMode.level = 1;
            else
                gCartMode.level = read_var(VAR_CART_LEVEL);
        }
        gCartMode.bg2On = 1;
        gCartMode.lightMoves = 1;
        gCartMode.shade = 0;
        gCartMode.alpha = 8;
        gCartMode.keepBlend = 0;
        state = heap_new(sizeof(struct CartGame), 1, gHeapTagCartGame, 0);
        cart_game_init(state, 8, gHeapTagCartGame);
        break;
    case MINIGAME_STACK:
        sprites_init(0, 0, 0, 0);
        state = heap_new(0x70, 0, gHeapTagMinigamePach, 0);
        obj_scene_init(state, 8, gHeapTagMinigamePach);
        break;
    case MINIGAME_JUMP_ROPE:
        sprites_init(0, 0, 0, 0);
        state = heap_new(0x70, 0, gHeapTagMinigameRope, 0);
        scene_init_kind2(state, 8, gHeapTagMinigameRope);
        break;
    case MINIGAME_SLOT_PUZZLE:
        sprites_init(0, 0, 0, 0);
        state = heap_new(0x54, 0, gHeapTagMinigameKOr, 0);
        scene_build_hud(state, 8, gHeapTagMinigameKOr);
        break;
    case MINIGAME_RINGS:
        sprites_init(0, 0, 0, 0);
        state = heap_new(0x494, 0, gHeapTagMinigameKR4, 0);
        obj_init_screen(state, 8, gHeapTagMinigameKR4);
        break;
    }
}

void save_set_minigame_byte(s32 index, u8 value)
{
    gGameVars->roomVars8[index] = value;
}

/* Reads one of the first game variables by its number. */
u8 game_var_read(s32 index)
{
    return read_var(index + 0x1B90);
}

/* Sets one of the first game variables by its number. */
void game_var_write(s32 index, u8 value)
{
    write_var(index + 0x1B90, value);
}

/* Frees the sprite list of a minigame that ends. */
void minigame_free_sprites(void)
{
    sprites_free();
}

extern const u8 gHeapTagCartLightRows[];

/* Makes the light: full size, 100 pixels above Mario, still off. */
struct CartLight *cart_light_init(struct CartLight *light)
{
    s32 row;

    light->scroll.x = 0;
    light->scroll.y = 0;
    light->offset.x = 0;
    light->offset.y = -0x6400;
    light->wobbleX = 0;
    light->wobbleY = 0;
    light->wobblePhase = 0;
    light->unk20 = 0;
    light->unk24 = 0;
    light->sprite = NULL;
    light->flags = 0;
    light->radius = 0x50;
    light->scale = CART_LIGHT_FULL_SCALE;
    light->unk40 = 0;
    light->targetScale = CART_LIGHT_FULL_SCALE;
    light->rows = heap_new_array(CART_LINES * sizeof(u16), 1, gHeapTagCartLightRows, 0);
    for (row = 0; row < SCREEN_HEIGHT; row++)
        light->rows[row] = SCREEN_WIDTH - 1;
    return light;
}

/* Moves the light 4 pixels a frame with the held D-pad. */
static inline void light_move_by_keys(struct CartLight *light)
{
    if (gSys.keys[0].held & DPAD_RIGHT)
        light->offset.x += 0x400;
    if (gSys.keys[0].held & DPAD_LEFT)
        light->offset.x -= 0x400;
    if (gSys.keys[0].held & DPAD_DOWN)
        light->offset.y += 0x400;
    if (gSys.keys[0].held & DPAD_UP)
        light->offset.y -= 0x400;
}

/* Moves the light with the D-pad. While it may change, it grows to its target size or else shrinks a little
 * every frame, and the darkness inside it follows its size. */
void cart_light_update(struct CartLight *light, u32 unused)
{
    s32 evb;

    light_move_by_keys(light);
    if ((light->flags & CART_LIGHT_ON) && (light->flags & CART_LIGHT_CHANGING))
    {
        if (light->flags & CART_LIGHT_GROWING)
        {
            light->scale += light->scaleStep;
            if (light->scale >= light->targetScale)
            {
                light->scale = light->targetScale;
                light->flags &= ~CART_LIGHT_GROWING;
            }
        }
        else
        {
            light->scale -= 0x20;
            if (light->scale < 0)
                light->scale = 0;
        }
        evb = light->scale / 0x1000 + 1;
        REG_BUF_BLDALPHA = BLDALPHA_BLEND(8, evb);
    }
}

/* Keeps the light on the screen and around Mario, runs its wobble, and hands its edges to the HBlank
 * interrupt. */
void cart_light_follow_mario(struct CartLight *light, struct Vec2 *mario)
{
    s32 x = light->offset.x + mario->x;
    s32 y = light->offset.y + mario->y;
    s32 wobble;

    if (x > SCREEN_WIDTH << 8)
        light->offset.x = (SCREEN_WIDTH << 8) - mario->x;
    else if (x < 0)
        light->offset.x = -mario->x;
    if (y > SCREEN_HEIGHT << 8)
        light->offset.y = (SCREEN_HEIGHT << 8) - mario->y;
    else if (y < 0)
        light->offset.y = -mario->y;
    if (!(light->flags & CART_LIGHT_NO_WOBBLE) && light->wobblePhase > 0)
    {
        light->wobblePhase += 12;
        if (light->wobblePhase > 0xFF)
            light->wobblePhase = 0;
        wobble = gCosineTable[(u8)light->wobblePhase] / 64 * 3;
        light->unk20 = wobble;
        light->wobbleY = wobble;
        light->offset.x += light->wobbleX;
        light->offset.y += light->wobbleY;
    }
    light->scroll.x = -(mario->x + light->offset.x);
    light->scroll.y = -(mario->y + light->offset.y);
    cart_light_build_rows(light, mario);
    dma_copy_or_queue(light->rows, gCartLines->win0h, sizeof(gCartLines->win0h), 0x10, 1);
}

/* Computes the left and right edge of the light for every line, 0 where it does not reach. */
void cart_light_build_rows(struct CartLight *light, struct Vec2 *mario)
{
    s32 centerX;
    s32 centerY;
    s32 radius;
    s32 line;
    s32 dy;
    s32 halfWidth;
    s32 left;
    s32 right;
    s32 i;

    centerX = (mario->x + light->offset.x) >> 8;
    centerY = (mario->y + light->offset.y) >> 8;
    if (light->flags & CART_LIGHT_ON)
    {
        radius = light->radius;
        for (line = 0; line < CART_LINES; line++)
        {
            if (line <= centerY - radius || line >= centerY + radius)
                light->rows[line] = 0;
            else
            {
                dy = line - centerY;
                halfWidth = SQRT(radius * radius - dy * dy);
                left = centerX - halfWidth;
                if (left <= 0)
                    left = 1;
                else if (left > SCREEN_WIDTH - 1)
                    left = SCREEN_WIDTH - 1;
                right = centerX + halfWidth;
                if (right <= 0)
                    right = 1;
                else if (right > SCREEN_WIDTH - 1)
                    right = SCREEN_WIDTH - 1;
                light->rows[line] = (left << 8) | right;
            }
        }
    }
    else
    {
        for (i = 0; i < CART_LINES; i++)
            light->rows[i] = 0;
    }
}

/* Lets the light shrink and grow, or keeps its size. */
void cart_light_allow_change(struct CartLight *light, s32 on)
{
    if (on == 0)
        light->flags &= ~CART_LIGHT_CHANGING;
    else
        light->flags |= CART_LIGHT_CHANGING;
}

void cart_light_set_radius(struct CartLight *light, s32 radius)
{
    light->radius = radius;
}

s32 cart_light_get_scale(struct CartLight *light)
{
    return light->scale;
}

/* Lets the light grow to a size within ten frames. */
void cart_light_grow_to(struct CartLight *light, s32 scale)
{
    light->flags |= CART_LIGHT_GROWING;
    light->targetScale = scale;
    light->scaleStep = (scale - light->scale) / 10;
}

/* The edges for a Mario at the corner of the screen. */
void cart_light_build_rows_at_origin(struct CartLight *light)
{
    struct Vec2 origin;

    origin.x = origin.y = 0;
    cart_light_build_rows(light, &origin);
}

void cart_light_turn_off(struct CartLight *light)
{
    light->flags &= ~CART_LIGHT_ON;
}

void cart_light_turn_on(struct CartLight *light)
{
    light->flags |= CART_LIGHT_ON;
}

/* Makes the light wobble, when something heavy lands or Mario does. */
void cart_light_start_wobble(struct CartLight *light, s32 speedY)
{
    if (!(light->flags & CART_LIGHT_NO_WOBBLE))
    {
        light->wobblePhase = 1;
        light->wobbleY = speedY;
    }
}

/* 1 when a point is in the inner three quarters of the light. */
u32 cart_light_hits(struct CartLight *light, struct Vec2 *point, struct Vec2 *mario)
{
    s32 centreX = mario->x + light->offset.x;
    s32 centreY = mario->y + light->offset.y;
    s32 dx = point->x - centreX;
    s32 dy = point->y - centreY;
    s32 radius;
    s32 dist;

    dist = SQRT(dx * dx + dy * dy);
    radius = light->scale / 0x100 * light->radius;
    radius = radius * 3 / 4;
    if (dist < radius)
        return 1;
    return 0;
}

/* Puts the light with a radius around a point of the screen, seen from Mario. */
void cart_light_set(struct CartLight *light, struct Vec2 *centre, struct Vec2 *mario, s32 radius)
{
    light->radius = radius;
    light->offset = *mario;
    light->offset.x = centre->x - light->offset.x;
    light->offset.y = centre->y - light->offset.y;
    cart_light_build_rows(light, mario);
    cart_light_turn_on(light);
    cart_light_allow_change(light, 1);
}

struct Vec2 *cart_light_get_offset(struct CartLight *light)
{
    return &light->offset;
}

/* Only moves the light with the D-pad. */
void cart_light_move_by_keys(struct CartLight *light)
{
    light_move_by_keys(light);
}

/* Destructor. flags bit 0: free its memory too (so in the others below). */
void cart_light_destroy(struct CartLight *light, u32 flags)
{
    if (light->sprite != NULL)
        sprite_delete(light->sprite);
    if (light->rows != NULL)
        heap_delete_array(light->rows);
    if (flags & 1)
        heap_delete(light);
}

/* Saves the level reached and the diamonds, and the records when they are beaten. */
void cart_save_results(void)
{
    u16 level;

    if (gCartMode.level >= CART_LEVEL_ENDLESS)
    {
        write_var(VAR_CART_LEVEL, CART_LEVEL_ENDLESS);
    }
    else
    {
        write_var(VAR_CART_LEVEL, gCartGame->level);
    }
    level = read_var(VAR_CART_LEVEL);
    if (level > gCartGame->levelRecord)
    {
        write_var(VAR_CART_LEVEL_RECORD, level);
    }
    write_var(VAR_CART_DIAMONDS, cart_counter_get(gCartGame->counter));
    if (cart_counter_get(gCartGame->counter) > gCartGame->diamondRecord)
    {
        write_var(VAR_CART_DIAMOND_RECORD, cart_counter_get(gCartGame->counter));
    }
    game_var_write(CART_VAR_RESULT_LEVEL, gCartGame->level);
}

/* HBlank interrupt while black bars close the picture: darkens the lines of the bars, and between them shows
 * the light like cart_irq_hblank. */
void cart_irq_hblank_bars(void)
{
    u8 line = REG_VCOUNT;

    REG_BG2HOFS = 0;
    REG_BG2VOFS = 0x80 - line;
    if (line <= gCartLines->barLines)
    {
        REG_BLDCNT = BLDCNT_EFFECT_DARKEN | BLDCNT_TGT1_OBJ | BLDCNT_TGT1_BG_ALL;
        REG_BLDY = 0x1F;
        REG_WIN0H = 0;
        REG_DISPCNT &= ~DISPCNT_WIN0_ON;
    }
    else if (line > SCREEN_HEIGHT - gCartLines->barLines)
    {
        REG_BLDCNT = BLDCNT_EFFECT_DARKEN | BLDCNT_TGT1_OBJ | BLDCNT_TGT1_BG_ALL;
        REG_BLDY = 0x1F;
        REG_WIN0H = 0;
        REG_DISPCNT &= ~DISPCNT_WIN0_ON;
    }
    else
    {
        REG_DISPCNT |= DISPCNT_WIN0_ON;
        REG_BLDCNT = BLDCNT_TGT2_ALL | BLDCNT_EFFECT_BLEND | BLDCNT_TGT1_BG2;
        REG_WIN0H = gCartLines->win0h[line];
    }
    if (!(gCartGame->flags & CART_FLAG_BG0))
    {
        *(u16 *)BG_PLTT = gCartLines->color[line];
    }
}

/* 1 when the boxes of two objects touch. Each box is centred on its object. */
u32 cart_obj_overlap(struct CartObj *a, struct CartObj *b)
{
    s32 aHalfW = a->width >> 1;
    s32 aHalfH = a->height >> 1;
    s32 bHalfW = b->width >> 1;
    s32 bHalfH = b->height >> 1;
    s32 dx;
    s16 dy;
    s16 aTop;
    s16 bTop;

    dx = (u16)(CART_DISTANCE(a->pos.x, b->pos.x) >> 8);
    aTop = (a->pos.y >> 8) - aHalfH;
    bTop = (b->pos.y >> 8) - bHalfH;
    dy = CART_DISTANCE(aTop, bTop);
    if ((s16)dx > aHalfW + bHalfW)
        return 0;
    if (dy > aHalfH + bHalfH)
        return 0;
    return 1;
}

extern const struct CartLevel gCartLevels[];

extern void (*gRamDecompressRoutine)(const void *src, void *dst);
extern const u8 gCartPaletteBright[];
extern const u8 gHeapTagCartDrawTask[];
extern const u8 gHeapTagCartUnpack[];
extern const u8 gHeapTagCartLines[];
extern const u8 gHeapTagCartLight[];
extern const u8 gHeapTagCartStep[];

/* Makes a palette of the BG buffer brighter: num / 2 times every channel */
#define BRIGHTEN_PALETTE(pal, num)                                    \
    {                                                                 \
        s32 i;                                                        \
                                                                      \
        for (i = 0; i < 16; i++)                                      \
        {                                                             \
            u16 *color = (u16 *)(i * 2 + (pal) * 0x20 + BG_PLTT_BUF); \
            u16 old = *color;                                         \
            u16 r, g, b;                                              \
                                                                      \
            b = ((old >> 10) & 0x1F) * (num) / 2;                     \
            if (b > 0x1F)                                             \
                b = 0x1F;                                             \
            g = ((old >> 5) & 0x1F) * (num) / 2;                      \
            if (g > 0x1F)                                             \
                g = 0x1F;                                             \
            r = (old & 0x1F) * (num) / 2;                             \
            if (r > 0x1F)                                             \
                r = 0x1F;                                             \
            *color = r | (g << 5) | (b << 10);                        \
        }                                                             \
    }

/* Constructor of the mine cart game: loads its graphics, makes the light and starts with the step that sets
 * the level up. */
struct CartGame *cart_game_init(struct CartGame *game, u8 kind, const u8 *tag)
{
    s32 mode;
    s32 pal;
    s32 i;
    u8 *unpacked;
    const u8 *packedGfx;
    u16 *dst;
    u16 *src;

    task_insert(&game->task, kind, tag);
    game->task.vtable = gCartGameClass;
    tile_ring_clear_buffers(&game->tileBufs[0]);
    tile_ring_clear_buffers(&game->tileBufs[1]);
    tile_ring_clear_buffers(&game->tileBufs[2]);
    REG_BUF_DISPCNT = 0;
    game->flags = 0;

    mode = gCartMode.level;
    if (mode >= CART_LEVEL_ENDLESS)
    {
        game->level = 1;
        game->flags |= CART_FLAG_LEVEL_6;
    }
    else
    {
        game->level = mode;
    }

    game->heroSpeed = gCartLevels[game->level].walkSpeed;
    game->heroSlowSpeed = gCartLevels[game->level].walkSpeed - 100;
    game->startGravity = 0xE;
    game->jumpSpeed = 500;
    game->unk1F21 = 0;
    game->unk1F22 = 0;
    game->light = NULL;
    game->unk1CC6 = 0;
    game->mario = NULL;
    game->luigi = NULL;
    game->title = NULL;
    game->clearBanner = NULL;
    game->levelRecord = read_var(VAR_CART_LEVEL_RECORD);
    game->diamondRecord = read_var(VAR_CART_DIAMOND_RECORD);
    game->cooldownSound = 0;
    game->cooldownFrames = 0;
    game->diamonds = 0;

    {
        struct Task **slot = &game->drawTask;
        struct Task *task = heap_new(sizeof(struct Task), 1, gHeapTagCartDrawTask, 0);

        task_insert(task, 8, gHeapTagCartDrawTask);
        task->vtable = gCartDrawTaskClass;
        *slot = task;
        task->parent = &game->task;
    }
    gCartGame = game;
    REG_BUF_BLDCNT = BLDCNT_TGT1_BG_ALL | BLDCNT_TGT1_OBJ | BLDCNT_EFFECT_DARKEN;
    REG_BLDCNT = REG_BUF_BLDCNT;
    REG_BUF_BLDY = 0x1F;
    REG_BLDY = REG_BUF_BLDY;
    REG_DISPCNT = REG_BUF_DISPCNT & ~DISPCNT_BG2_ON;
    REG_BUF_BG1CNT = BGCNT_PRIORITY(1) | BGCNT_SCREENBASE(23);
    REG_BUF_BG2CNT = BGCNT_PRIORITY(1) | BGCNT_SCREENBASE(24) | BGCNT_TXT512x256;
    REG_BUF_BG3CNT = BGCNT_PRIORITY(2) | BGCNT_SCREENBASE(29);

    packedGfx = gCartTilesPack + 0x81F4;
    unpacked = heap_new_array(read_packed_length(packedGfx), 1, gHeapTagCartUnpack, 0);
    gRamDecompressRoutine(packedGfx, unpacked);
    CpuFastCopy(unpacked, (void *)VRAM, 0x8000);
    if (unpacked != NULL)
        heap_delete_array(unpacked);

    if (gSys.gbPlayer == 1)
        CpuFastCopy(gCartPaletteBright, BG_PALETTE(0), 0x200);
    else
        CpuFastCopy(gCartPalette, BG_PALETTE(0), 0x200);
    BG_PALETTE(0)[0] = 0x190;

    for (pal = 0; pal < 16; pal++)
    {
        if (pal == 0 || pal == 2)
            BRIGHTEN_PALETTE(pal, 3)
        else
            BRIGHTEN_PALETTE(pal, 5)
    }

    CpuFastCopy(gCartDarknessMap, BG_MAP(24), 0x1000);
    gSys.bgPalDirty |= 0x7FFF;

    dst = game->dimPalette;
    src = BG_PALETTE(0);

    for (i = 0; i < 0x40; i++)
    {
        s32 color = src[i];
        s32 r, g, b;

        b = ((color >> 10) & 0x1F) * 2;
        if (b > 0x1F)
            b = 0x1F;
        g = (color >> 5) & 0x1F;
        if (g > 0x1F)
            g = 0x1F;
        r = (color & 0x1F) >> 1;
        if (r > 0x1F)
            r = 0x1F;
        dst[i] = r | (g << 5) | (b << 10);
    }

    gCartLines = heap_alloc_block(0, sizeof(struct CartLines), gHeapTagCartLines);
    STORE_NEW(game->light, cart_light_init(heap_new(sizeof(struct CartLight), 0, gHeapTagCartLight, 0)));
    gSys.oamSwap = 1;
    game->counter = NULL;
    {
        struct CartStep **slot = &game->step;
        struct CartStep *step = heap_new(sizeof(struct CartStep), 1, gHeapTagCartStep, 0);

        cart_step_init(step);
        step->klass = &gCartSetupStepClass;
        *slot = step;
    }
    return game;
}

/* Destructor of the game: turns its interrupts off, frees everything and lets the room go on. */
void cart_game_destroy(struct CartGame *game, u32 flags)
{
    s32 i;

    game->task.vtable = gCartGameClass;
    music_stop(0);
    set_irq_callback(2, NULL);
    REG_IME = 0;
    REG_BUF_DISPSTAT &= ~DISPSTAT_HBLANK_IRQ;
    REG_IE &= ~IRQ_HBLANK;
    REG_IF |= IRQ_HBLANK;
    REG_IME = 1;
    set_irq_callback(4, NULL);
    cart_game_free_level(game);
    if (game->drawTask != NULL)
        task_remove(game->drawTask, 3);
    dma_cancel_request((u32)gCartLines->win0h);
    if (game->light != NULL)
        cart_light_destroy(game->light, 3);
    heap_free(gCartLines);
    gSys.bgPalDirty = 0xFFFF;
    gSys.oamSwap = 0;
    task_resume(game->task.parent);
    minigame_free_sprites();
    REG_BUF_DISPCNT = DISPCNT_OBJ_1D_MAP;
    for (i = 2; i >= 0; i--)
        tile_ring_destroy(&game->tileBufs[i], 2);
    task_remove(&game->task, flags);
}

extern const u8 gHeapTagCartTitle[];
extern const u8 gHeapTagCartClearBanner[];
extern const u8 gHeapTagCartCounter[];
struct TileRing;

/* Loads the level: the colours of the sky, the maps, the title, banner and counter, and all its objects. */
void cart_game_load_level(struct CartGame *game)
{
    s32 i;
    s32 j;
    s32 red;
    s32 green;
    s32 redStep;
    s32 greenStep;
    s32 objIndex;
    const struct CartSpawn *spawn;
    struct DialogWindow **window;
    u16 soundId;

    if (game->level == 0)
        game->flags &= 4;
    else
        game->flags |= CART_FLAG_BG0;

    red = 0x1F00;
    green = 0x1800;
    redStep = 0x22;
    greenStep = 0x1A;
    for (i = 0; i < CART_LINES; i++)
    {
        gCartLines->color[i] = (red >> 8) | ((green >> 8) << 5);
        red -= redStep;
        green -= greenStep;
    }
    for (j = 0; j < CART_LINES; j++)
        gCartLines->win0h[j] = 0;

    game->bg1OffsetX = 0;
    game->bg1OffsetY = 0;
    game->bg3OffsetX = 0;
    game->bg3OffsetY = 0;
    game->gravity = game->startGravity;
    game->scroll.x = 0;
    game->scroll.y = 0;
    game->unk1F14 = 0;

    game->waterLine = gCartLevels[game->level].waterLine;
    tile_ring_init_packed(&game->tileBufs[0], gCartLevels[game->level].mapA,
                          gCartLevels[game->level].width * 32, 32, 0, 0, (u32)BG_MAP(23),
                          gCartLevels[game->level].surfacesA);
    tile_ring_init_packed(&game->tileBufs[1], gCartLevels[game->level].mapB,
                          gCartLevels[game->level].width * 32, 32, 0, 0, (u32)BG_MAP(29),
                          gCartLevels[game->level].surfacesB);

    STORE_NEW(game->title, cart_title_init(heap_new(sizeof(struct CartTitle), 1, gHeapTagCartTitle, 0)));
    STORE_NEW(game->clearBanner,
              slide_banner_init(heap_new(sizeof(struct SlideBanner), 1, gHeapTagCartClearBanner, 0)));
    STORE_NEW(game->counter,
              cart_counter_init(heap_new(sizeof(struct CartCounter), 1, gHeapTagCartCounter, 0)));
    if (gCartMode.level >= CART_LEVEL_ENDLESS)
        cart_counter_set(game->counter, game->diamonds);

    window = &game->window;
    *window = NULL;
    if ((game->flags & CART_FLAG_BG0) == 0)
    {
        *window =
            window_obj_setup(heap_new(sizeof(struct DialogWindow), 0, gHeapTagWindowObj, 0), 0, 2, 0x1C, 0xD);
        soundId = 0x6F;

        (*window)->soundId = soundId;
    }
    else
    {
        REG_BUF_BG0CNT = BGCNT_PRIORITY(3) | BGCNT_SCREENBASE(28);
        tile_ring_init_packed(&game->tileBufs[2], gCartLevels[game->level].mapBack, 96, 32, 0, 0,
                              (u32)BG_MAP(28), NULL);
    }

    if (gCartMode.bg2On)
        game->flags |= CART_FLAG_BLEND;

    spawn = gCartLevels[game->level].spawns;
    for (objIndex = 0; objIndex < CART_OBJS && *(u32 *)spawn != 0; objIndex++)
    {
        game->objects[objIndex] = cart_obj_create(game, spawn);
        spawn++;
    }
    for (; objIndex < CART_OBJS; objIndex++)
        game->objects[objIndex] = NULL;

    game->mario = game->objects[0];
    game->luigi = game->objects[1];
}

extern const u8 gHeapTagCartMario[];
extern const u8 gHeapTagCartLuigi[];
extern const u8 gHeapTagCartBoo[];
extern const u8 gHeapTagCartPole[];
extern const u8 gHeapTagCartMarioDropper[];
extern const u8 gHeapTagCartLuigiDropper[];
extern const u8 gHeapTagCartGroundBat[];
extern const u8 gHeapTagCartDiamond[];
extern const u8 gHeapTagCartHomingBat[];
extern const u8 gHeapTagCartDiamondGoal[];
extern const u8 gHeapTagCartMarioSign[];
extern const u8 gHeapTagCartLuigiSign[];
extern const u8 gHeapTagCartCheep[];
extern const u8 gHeapTagCartLamp[];
extern const u8 gHeapTagCartBattery[];
extern const u8 gHeapTagCartFlame[];
extern const u8 gHeapTagCartGuide[];

/* CartObj.state of a dropper */
enum DropperState
{
    DROP_STATE_IDLE,    /* not near the screen */
    DROP_STATE_ARMED,   /* waits for its brother */
    DROP_STATE_SHAKING,
    DROP_STATE_LANDED,  /* its dust shows */
    DROP_STATE_DONE,
};

/* Frees everything cart_game_load_level made. */
void cart_game_free_level(struct CartGame *game)
{
    s32 j;
    s32 i;
    struct CartObj *obj;

    for (i = 0; i < CART_OBJS; i++)
    {
        obj = game->objects[i];
        if (obj != NULL)
            OBJ_CALL(obj, destroy, 3);
        game->objects[i] = NULL;
    }
    if (game->counter != NULL)
    {
        cart_counter_destroy(game->counter, 3);
        game->counter = NULL;
    }
    if (game->title != NULL)
    {
        cart_title_destroy(game->title, 3);
        game->title = NULL;
    }
    if (game->clearBanner != NULL)
    {
        slide_banner_destroy(game->clearBanner, 3);
        game->clearBanner = NULL;
    }
    if (game->window != NULL)
    {
        window_destroy(game->window, 3);
        game->window = NULL;
    }
    for (j = 0; j < 3; j++)
        tile_ring_free_buffers(&game->tileBufs[j]);
}

/* Whether an object is on the screen or close to it */
static inline s32 obj_in_view(struct CartGame *game, struct CartObj *obj)
{
    if (obj->pos.x >= game->scroll.x - (32 << 8) && obj->pos.x <= game->scroll.x + ((SCREEN_WIDTH + 32) << 8))
        return 1;
    return 0;
}

static inline s32 obj_is_near(struct CartObj *obj)
{
    return obj->flags & CART_OBJ_NEAR_SCREEN;
}

static inline void obj_set_near(struct CartObj *obj)
{
    obj->flags |= CART_OBJ_NEAR_SCREEN;
}

static inline void obj_clear_near(struct CartObj *obj)
{
    obj->flags &= ~CART_OBJ_NEAR_SCREEN;
}

/* Destroys an object of the level and frees its place */
#define REMOVE_OBJ(i)                           \
    {                                           \
        struct CartObj *obj = game->objects[i]; \
                                                \
        if (obj != NULL)                        \
            OBJ_CALL(obj, destroy, 3);          \
        game->objects[i] = NULL;                \
    }

/* A frame of an object that stands on the ground of level `ground`, or the message it gets there */
#define UPDATE_OBJ(obj, ground, msg) \
    OBJ_CALL(obj, update, &game->tileBufs[ground], game->gravity, &game->scroll, msg)

/* One frame of the level: Luigi drifts towards Mario, both brothers and all objects near the screen move,
 * and what touches a brother hurts him or is collected. Returns an enum CartResult. */
s32 cart_game_update_objects(struct CartGame *game)
{
    s32 result;
    struct Vec2 cam;
    s32 i;
    s32 j;

    result = CART_PLAYING;
    cart_game_update_sound(game);
    cam = game->scroll;
    if (!(game->flags & CART_FLAG_STOPPED))
    {
        s32 dx = game->mario->pos.x - game->luigi->pos.x;

        if (dx > 0)
        {
            if ((dx >> 8) > 0)
                game->luigi->speedX += mt19937_next() % 3;
        }
        else if (dx < 0)
        {
            if ((-dx >> 8) > 0)
                game->luigi->speedX -= mt19937_next() % 3;
        }
    }
    cart_game_center_camera(game);
    {
        struct CartObj **hero = &game->mario;

        if (UPDATE_OBJ(*hero, MARIO_GROUND, CART_MSG_FRAME))
            result = CART_LOST;
        cart_game_move_light(game);
        cart_hero_keep_above_ground(*hero, &game->tileBufs[MARIO_GROUND]);
    }
    {
        struct CartObj **hero = &game->luigi;

        if (UPDATE_OBJ(*hero, LUIGI_GROUND, CART_MSG_FRAME))
            result = CART_LOST;
        cart_hero_keep_above_ground(*hero, &game->tileBufs[LUIGI_GROUND]);
    }

    for (i = 2; i < CART_OBJS; i++)
    {
        struct CartObj *obj = game->objects[i];

        if (obj == NULL)
            continue;
        if (obj_in_view(game, obj))
        {
            if (!obj_is_near(obj))
            {
                obj_set_near(obj);
                OBJ_CALL(obj, update, NULL, 0, &game->scroll, CART_MSG_ENTER);
            }
        }
        else if (obj_is_near(obj))
        {
            obj_clear_near(obj);
            OBJ_CALL(obj, update, NULL, 0, &game->scroll, CART_MSG_LEAVE);
        }

        switch (obj->kind)
        {
        case CART_OBJ_BOO:
            if (obj_is_near(obj))
                UPDATE_OBJ(obj, MARIO_GROUND, CART_MSG_FRAME);
            break;
        case CART_OBJ_POLE:
            if (obj->variant == 1)
                obj->u.pole.drift = (game->scroll.x - cam.x) * 3;
            else
                obj->u.pole.drift = (game->scroll.x - cam.x) * 3 / 2;
            OBJ_CALL(obj, update, NULL, 0, &game->scroll, CART_MSG_FRAME);
            break;
        case CART_OBJ_MARIO_DROPPER:
            if (obj_is_near(obj))
            {
                struct CartObj **hero = &game->mario;

                if (cart_obj_overlap(obj, *hero) && !(game->flags & CART_FLAG_STOPPED))
                {
                    cart_game_play_sound(game, SOUND_CART_HIT);
                    UPDATE_OBJ(*hero, MARIO_GROUND, CART_MSG_HURT);
                }
                UPDATE_OBJ(obj, MARIO_GROUND, CART_MSG_FRAME);
            }
            break;
        case CART_OBJ_LUIGI_DROPPER:
            if (obj_is_near(obj))
            {
                struct CartObj **hero = &game->luigi;

                if (cart_obj_overlap(obj, *hero) && !(game->flags & CART_FLAG_STOPPED))
                {
                    cart_game_play_sound(game, SOUND_CART_HIT);
                    UPDATE_OBJ(*hero, LUIGI_GROUND, CART_MSG_HURT);
                }
                UPDATE_OBJ(obj, LUIGI_GROUND, CART_MSG_FRAME);
            }
            break;
        case CART_OBJ_GROUND_BAT:
            if (obj_is_near(obj))
            {
                if (cart_obj_overlap(game->objects[i], game->mario))
                    UPDATE_OBJ(game->mario, MARIO_GROUND, CART_MSG_HURT);
                if (UPDATE_OBJ(obj, MARIO_GROUND, CART_MSG_FRAME))
                    REMOVE_OBJ(i);
            }
            break;
        case CART_OBJ_HOMING_BAT:
            if (obj_is_near(obj))
            {
                if (cart_obj_overlap(game->objects[i], game->mario))
                    UPDATE_OBJ(game->mario, MARIO_GROUND, CART_MSG_HURT);
                if (UPDATE_OBJ(obj, MARIO_GROUND, CART_MSG_FRAME))
                    REMOVE_OBJ(i);
            }
            break;
        case CART_OBJ_DIAMOND:
        case CART_OBJ_LATE_DIAMOND:
            if (obj_is_near(obj))
            {
                if (obj->variant == 1)
                {
                    u32 r = UPDATE_OBJ(obj, LUIGI_GROUND, CART_MSG_FRAME);

                    if (r == CART_OBJ_DONE)
                    {
                        REMOVE_OBJ(i);
                    }
                    else if (r == CART_OBJ_MISSED)
                        result = CART_LOST;
                }
                else
                {
                    u32 r = UPDATE_OBJ(obj, MARIO_GROUND, CART_MSG_FRAME);

                    if (r == CART_OBJ_DONE)
                    {
                        REMOVE_OBJ(i);
                    }
                    else if (r == CART_OBJ_MISSED)
                        result = CART_LOST;
                }
            }
            break;
        case CART_OBJ_MARIO_SIGN:
            if (obj_is_near(obj) && UPDATE_OBJ(obj, MARIO_GROUND, CART_MSG_FRAME))
            {
                if (gCartGame->flags & CART_FLAG_LEVEL_6)
                {
                    s16 value = cart_counter_get(gCartGame->counter);

                    if (value >= gCartLevels[gCartGame->level].diamondGoal)
                        result = CART_NEXT_LEVEL;
                    else
                        result = CART_LOST;
                }
                else
                {
                    s16 value = cart_counter_get(gCartGame->counter);

                    if (value >= gCartLevels[gCartGame->level].diamondGoal)
                        result = CART_CLEARED;
                    else
                        result = CART_LOST;
                }
                cart_counter_stop_effect(gCartGame->counter);
            }
            break;
        case CART_OBJ_LUIGI_SIGN:
            if (obj_is_near(obj))
                UPDATE_OBJ(obj, LUIGI_GROUND, CART_MSG_FRAME);
            break;
        case CART_OBJ_CHEEP:
            if (obj_is_near(obj))
            {
                struct CartObj **hero = &game->mario;

                if (cart_obj_overlap(obj, *hero))
                    UPDATE_OBJ(*hero, MARIO_GROUND, CART_MSG_HURT);
                UPDATE_OBJ(obj, MARIO_GROUND, CART_MSG_FRAME);
            }
            break;
        case CART_OBJ_LAMP:
            UPDATE_OBJ(obj, MARIO_GROUND, CART_MSG_FRAME);
            break;
        case CART_OBJ_BATTERY:
        {
            u32 hit = cart_obj_overlap(obj, game->mario);

            if (hit)
            {
                play_sound(SOUND_CART_BATTERY, -1);
                cart_light_grow_to(game->light, CART_LIGHT_FULL_SCALE);
                REMOVE_OBJ(i);
            }
            else
                UPDATE_OBJ(obj, MARIO_GROUND, hit);
            break;
        }
        case CART_OBJ_FLAME:
            UPDATE_OBJ(obj, LUIGI_GROUND, CART_MSG_FRAME);
            break;
        case CART_OBJ_GUIDE:
            UPDATE_OBJ(obj, MARIO_GROUND, CART_MSG_FRAME);
            break;
        }
    }

    for (j = 0; j < CART_OBJS; j++)
    {
        struct CartObj *o = game->objects[j];

        if (o != NULL)
            OBJ_CALL(o, placeSprite, &game->scroll);
    }
    cart_counter_update(game->counter);
    if (result == CART_NEXT_LEVEL)
        return CART_NEXT_LEVEL;
    if (result == CART_CLEARED)
        return CART_CLEARED;
    if (result == CART_LOST)
        return CART_LOST;
    return CART_PLAYING;
}

/* Lets the player move the light, turns Mario towards it and puts it around him. */
void cart_game_move_light(struct CartGame *game)
{
    struct Vec2 pos;
    s32 lightX;

    if (game->flags & CART_FLAG_LIGHT_KEYS)
    {
        cart_light_update(game->light, 1);
        if (HERO_NOT_HURT(game->mario))
        {
            lightX = game->light->offset.x >> 8;
            if (lightX > 10)
                cart_obj_set_anim(game->mario, CART_ANIM_AIM_FAR_RIGHT);
            else if (lightX > 4)
                cart_obj_set_anim(game->mario, CART_ANIM_AIM_RIGHT);
            else if (lightX > -5)
                cart_obj_set_anim(game->mario, CART_ANIM_AIM_UP);
            else
                cart_obj_set_anim(game->mario, CART_ANIM_AIM_LEFT);
        }
    }

    VEC2_COPY(&pos, &game->mario->pos);
    pos.x -= game->scroll.x;
    pos.y -= game->scroll.y;
    cart_light_follow_mario(game->light, &pos);
}

/* Centres the camera between the brothers, within the level. */
void cart_game_center_camera(struct CartGame *game)
{
    s32 dx = game->mario->pos.x - game->luigi->pos.x;

    game->scroll.x = game->luigi->pos.x + dx / 2 - (SCREEN_WIDTH / 2 << 8);
    if (game->scroll.x < 0)
        game->scroll.x = 0;
    else
    {
        if (game->scroll.x >> 8 >= (gCartLevels[game->level].width - 1) << 8)
            game->scroll.x = (gCartLevels[game->level].width - 1) << 16;
    }

    if (game->scroll.y < 0)
        game->scroll.y = 0;
    else if (game->scroll.y >> 8 >= 96)
        game->scroll.y = 96 << 8;
}

/* Makes an object of a level. NULL for a kind that does not exist. */
struct CartObj *cart_obj_create(void *unused, const struct CartSpawn *spawn)
{
    struct CartObj *obj;
    const void *heapTag;

    switch (spawn->kind)
    {
    case CART_OBJ_MARIO:
        heapTag = gHeapTagCartMario;
        obj = cart_hero_init(heap_new(sizeof(struct CartObj), 1, heapTag, 0), spawn, 0);
        OBJ_CALL(obj, update, NULL, 0, NULL, CART_MSG_CREATED);
        return obj;
    case CART_OBJ_LUIGI:
        heapTag = gHeapTagCartLuigi;
        obj = cart_hero_init(heap_new(sizeof(struct CartObj), 1, heapTag, 0), spawn, 0);
        OBJ_CALL(obj, update, NULL, 0, NULL, CART_MSG_CREATED);
        return obj;
    case CART_OBJ_BOO:
        obj = cart_boo_init(heap_new(CART_OBJ_SIZE(struct CartBooData), 1, gHeapTagCartBoo, 0), spawn, 0);
        return obj;
    case CART_OBJ_POLE:
        obj = cart_pole_init(heap_new(CART_OBJ_SIZE(struct CartPoleData), 1, gHeapTagCartPole, 0), spawn, 0);
        cart_pole_create_sprite(obj);
        return obj;
    case CART_OBJ_MARIO_DROPPER:
        obj = cart_mario_dropper_init(
            heap_new(CART_OBJ_SIZE(struct CartDropperData), 1, gHeapTagCartMarioDropper, 0), spawn, 0);
        return obj;
    case CART_OBJ_LUIGI_DROPPER:
        obj = cart_luigi_dropper_init(
            heap_new(CART_OBJ_SIZE(struct CartDropperData), 1, gHeapTagCartLuigiDropper, 0), spawn, 0);
        return obj;
    case CART_OBJ_GROUND_BAT:
        obj = cart_ground_bat_init(heap_new(CART_OBJ_SIZE(struct CartMoverData), 1, gHeapTagCartGroundBat, 0),
                                   spawn, 0);
        return obj;
    case CART_OBJ_HOMING_BAT:
        obj = cart_homing_bat_init(heap_new(CART_OBJ_SIZE(struct CartMoverData), 1, gHeapTagCartHomingBat, 0),
                                   spawn, 0);
        return obj;
    case CART_OBJ_DIAMOND:
        obj = cart_diamond_init(heap_new(0x38, 1, gHeapTagCartDiamond, 0), spawn, 0);
        return obj;
    case CART_OBJ_LATE_DIAMOND:
        obj = cart_late_diamond_init(heap_new(0x38, 1, gHeapTagCartDiamond, 0), spawn, 0);
        return obj;
    case CART_OBJ_DIAMOND_GOAL:
        obj = cart_diamond_goal_init(heap_new(0x38, 1, gHeapTagCartDiamondGoal, 0), spawn, 0);
        return obj;
    case CART_OBJ_MARIO_SIGN:
        obj = cart_mario_sign_init(
            heap_new(CART_OBJ_SIZE(struct CartOverlayData), 1, gHeapTagCartMarioSign, 0), spawn, 0);
        return obj;
    case CART_OBJ_LUIGI_SIGN:
        obj = cart_luigi_sign_init(heap_new(0x38, 1, gHeapTagCartLuigiSign, 0), spawn, 0);
        return obj;
    case CART_OBJ_CHEEP:
        obj = cart_cheep_init(heap_new(0x40, 1, gHeapTagCartCheep, 0), spawn, 0);
        return obj;
    case CART_OBJ_BATTERY:
        obj = cart_battery_init(heap_new(CART_OBJ_SIZE(struct CartBatteryData), 1, gHeapTagCartBattery, 0),
                                spawn, 0);
        return obj;
    case CART_OBJ_LAMP:
        obj = cart_lamp_init(heap_new(0x3C, 1, gHeapTagCartLamp, 0), spawn, 0);
        return obj;
    case CART_OBJ_FLAME:
        obj = cart_flame_init(heap_new(0x38, 1, gHeapTagCartFlame, 0), spawn, 0);
        return obj;
    case CART_OBJ_GUIDE:
        obj =
            cart_guide_init(heap_new(CART_OBJ_SIZE(struct CartMoverData), 1, gHeapTagCartGuide, 0), spawn, 0);
        return obj;
    default:
        return NULL;
    }
}

/* Stops both brothers, or lets them run again with the keys for jumps and light. */
void cart_game_set_stopped(struct CartGame *game, u32 stopped)
{
    if (stopped)
    {
        game->flags &= ~(CART_FLAG_JUMP_KEYS | CART_FLAG_LIGHT_KEYS);
        game->flags |= CART_FLAG_STOPPED;
        cart_hero_stop(game->mario);
        cart_hero_stop(game->luigi);
    }
    else
    {
        game->flags |= CART_FLAG_JUMP_KEYS | CART_FLAG_LIGHT_KEYS;
        game->flags &= ~CART_FLAG_STOPPED;
        cart_hero_start_run(game->mario);
        cart_hero_start_run(game->luigi);
    }
}

/* Draws a frame: the sprites, the scrolled layers and, in a level with water, the waves below its surface. */
void cart_draw_task_update(struct Task *task)
{
    struct CartGame *game = (struct CartGame *)task->parent;
    u16 *oam;
    s32 waterLine;
    s32 scrollX;
    u16 phase;
    s32 row;

    sprites_step_anims();
    sprites_draw();
    oam = gSys.oamCur;
    WRITE_OAM_NODES(oam);
    gSys.oamCur = oam;

    tile_ring_scroll(&game->tileBufs[0], (game->bg1OffsetX + game->scroll.x) >> 8,
                     (game->bg1OffsetY + game->scroll.y) >> 8);
    tile_ring_scroll(&game->tileBufs[1], (game->bg3OffsetX + game->scroll.x) >> 8,
                     (game->bg3OffsetY + game->scroll.y) >> 8);
    if (game->flags & CART_FLAG_BG0)
    {
        tile_ring_scroll(&game->tileBufs[2], (game->bg3OffsetX + game->scroll.x) / 4 >> 8,
                         (game->bg3OffsetY + game->scroll.y) / 4 >> 8);
        REG_BUF_BG0HOFS = (game->bg3OffsetX + game->scroll.x) / 4 >> 8;
        REG_BUF_BG0VOFS = (game->bg3OffsetY + game->scroll.y) / 4 >> 8;
    }

    REG_BUF_BG1HOFS = (game->bg1OffsetX + *(vs32 *)&game->scroll) >> 8;
    REG_BUF_BG1VOFS = (game->bg1OffsetY + game->scroll.y) >> 8;
    REG_BUF_BG2HOFS = 0;
    REG_BUF_BG2VOFS = 0;
    REG_BUF_BG3HOFS = (game->bg3OffsetX + *(vs32 *)&game->scroll) >> 8;
    REG_BUF_BG3VOFS = (game->bg3OffsetY + *(vs32 *)&game->scroll.y) >> 8;

    waterLine = game->waterLine;
    scrollX = game->scroll.x >> 8;
    if (waterLine != 0)
    {
        gCartLines->wavePhase += 4;
        phase = gCartLines->wavePhase;
        gCartLines->surfaceY = ((gSineTable[(phase >> 1) & 0xFF] / 64) * 2 + (waterLine << 8)) >> 8;
        MEM_FILL(0, (void *)(u32)gCartLines->surfaceY, sizeof(gCartLines->waveScroll));
        for (row = gCartLines->surfaceY; row < SCREEN_HEIGHT; row++)
        {
            gCartLines->waveScroll[row] = scrollX + (gCosineTable[phase & 0xFF] / 64 >> 7);
            phase += 4;
        }
    }
}

/* Update of a brother. When hurt he loses three diamonds and cannot be hurt again for 100 frames. */
u32 cart_hero_update(struct CartObj *hero, struct TileRing *ground, u16 gravity, struct Vec2 *scroll, u8 msg)
{
    s32 notHurt;
    switch (msg)
    {
    case CART_MSG_CREATED:
        OBJ_CALL(hero, showSprite);
        break;

    case 2:
        break;

    case CART_MSG_HURT:
        notHurt = hero->u.hero.flags ^ HERO_FLAG_HURT;
        if ((u16)notHurt & HERO_FLAG_HURT)
        {
            u16 hurt = HERO_FLAG_HURT;

            hero->u.hero.flags |= hurt;
            hero->u.hero.hurtTimer = 100;
            hero->u.hero.savedAnim = cart_obj_get_sprite(hero)->anim;
            if (hero->kind == CART_OBJ_MARIO)
                cart_obj_set_anim(hero, CART_ANIM_MARIO_HURT);
            else
                cart_obj_set_anim(hero, CART_ANIM_LUIGI_HURT);
            cart_counter_add(gCartGame->counter, -3);
        }
        break;

    case CART_MSG_PAST_SIGN:
        hero->state = 8;
        break;

    case CART_MSG_LEVEL_END:
        hero->speedY = -1000;
        hero->state = 2;
        break;

    default:
        return cart_hero_move(hero, ground, gravity, scroll);
    }

    return 0;
}

/* A brother jumps when his own button is pressed. */
#define CHECK_JUMP_KEY(bro, button)                      \
    if (!((bro)->u.hero.flags & HERO_FLAG_NO_JUMP))      \
    {                                                    \
        if (gSys.keys[0].pressed & (button))             \
            (bro)->u.hero.flags |= HERO_FLAG_JUMP_HELD;  \
        else                                             \
            (bro)->u.hero.flags &= ~HERO_FLAG_JUMP_HELD; \
    }

/* Moves a brother: he jumps with his key, follows the slope of the ground, slides off where it is too steep,
 * and blinks while hurt. */
u32 cart_hero_move(struct CartObj *hero, struct TileRing *ground, s16 gravity, struct Vec2 *scroll)
{
    s32 angle;
    s32 timer;

    switch (hero->state)
    {
    case HERO_STATE_NONE:
    case HERO_STATE_WAIT:
        break;
    case HERO_STATE_GROUND:
        if (gCartGame->flags & CART_FLAG_JUMP_KEYS)
        {
            if (hero->kind == CART_OBJ_MARIO)
            {
                CHECK_JUMP_KEY(hero, A_BUTTON);
            }
            else if (hero->kind == CART_OBJ_LUIGI)
            {
                CHECK_JUMP_KEY(hero, B_BUTTON);
            }
        }
        if (hero->u.hero.flags & HERO_FLAG_JUMP_HELD)
        {
            play_sound(SOUND_CART_JUMP, -1);
            hero->speedY = -gCartGame->jumpSpeed;
            hero->state = HERO_STATE_AIR;
        }
        else
        {
            hero->pos.y = hero->u.hero.floorY;
            hero->speedY = 0;
            if (hero->kind == CART_OBJ_MARIO)
                angle = -tile_ring_ground_angle(ground, hero->pos.x - 0x800, hero->pos.x + 0x800);
            else if (hero->kind == CART_OBJ_LUIGI)
                angle = -tile_ring_ground_angle(ground, hero->pos.x - 0x400, hero->pos.x + 0x400);
            cart_obj_get_sprite(hero)->rotation = angle << 8;
        }
        break;
    case HERO_STATE_AIR:
        if (hero->pos.y >= hero->u.hero.floorY)
        {
            s32 slope;

            hero->u.hero.flags &= ~HERO_FLAG_JUMP_HELD;
            if (hero->kind == CART_OBJ_MARIO)
                cart_light_start_wobble(gCartGame->light, hero->speedY);
            slope = tile_ring_ground_angle(ground, hero->pos.x - 0x800, hero->pos.x + 0x800);
            if (slope <= 0x30 || slope >= 0xD0)
                hero->state = HERO_STATE_GROUND;
            else
            {
                hero->speedX = 0;
                hero->state = HERO_STATE_SLOPE;
            }
        }
        break;
    case HERO_STATE_SLOPE:
        if ((hero->pos.y >> 8) > 0xFF)
        {
            hero->state = HERO_STATE_FELL;
            hero->speedY = 0;
        }
        hero->speedX = 0;
        hero->accelX = 0;
        hero->accelY = 0;
        cart_obj_get_sprite(hero)->rotation = hero->sprite->rotation - 0x100;
        break;
    case HERO_STATE_FELL:
        hero->state = HERO_STATE_GONE;
        break;
    case HERO_STATE_PAST_SIGN:
    {
        s32 floorY;

        cart_obj_get_sprite(hero)->rotation = 0;
        hero->speedX = 0;
        floorY = hero->u.hero.floorY;
        if (hero->pos.y > floorY)
        {
            hero->pos.y = floorY;
            hero->speedY = 0;
        }
        break;
    }
    }
    cart_hero_move_by_speed(hero, (u32)ground, gravity);
    if (cart_obj_get_sprite(hero) != NULL && (hero->u.hero.flags & HERO_FLAG_HURT))
    {
        if (hero->u.hero.child != NULL)
        {
            if (OBJ_CALL(hero->u.hero.child, update, ground, gravity, scroll, CART_MSG_FRAME))
            {
                if (hero->u.hero.child != NULL)
                    OBJ_CALL(hero->u.hero.child, destroy, 3);
                hero->u.hero.child = NULL;
            }
            else
                OBJ_CALL(hero->u.hero.child, placeSprite, scroll);
        }
        timer = (s16)--hero->u.hero.hurtTimer;
        if (timer < 0)
        {
            hero->u.hero.flags &= ~HERO_FLAG_HURT;
            cart_obj_get_sprite(hero)->flags.bits.hidden = 0;
        }
        else if (timer < 70)
        {
            cart_obj_set_anim(hero, hero->u.hero.savedAnim);
            if (hero->u.hero.hurtTimer & 8)
                cart_obj_get_sprite(hero)->flags.bits.hidden = 0;
            else
                cart_obj_get_sprite(hero)->flags.bits.hidden = 1;
        }
    }
    return 0;
}

/* Update of the dropper over Mario's track. It waits until it is at most 129 pixels right of him, shakes for
 * 15 frames and falls; where it lands the light wobbles and dust shows for 20 frames. */
u32 cart_mario_dropper_update(struct CartObj *obj, struct TileRing *ground, u16 gravity, struct Vec2 *scroll,
                              u8 msg)
{
    switch (msg)
    {
    case CART_MSG_CREATED:
    case 2:
        break;
    case CART_MSG_ENTER:
        OBJ_CALL(obj, showSprite);
        obj->state = DROP_STATE_ARMED;
        break;
    case CART_MSG_LEAVE:
        OBJ_CALL(obj, hideSprite);
        obj->u.dropper.dust->flags.bits.hidden = 1;
        obj->state = DROP_STATE_IDLE;
        break;
    default:
        obj->u.dropper.groundY = tile_ring_ground_y(ground, obj->pos.x) << 8;
        switch (obj->state)
        {
        case DROP_STATE_IDLE:
        case DROP_STATE_DONE:
            break;
        case DROP_STATE_ARMED:
            if (obj->pos.x - gCartGame->mario->pos.x < 130 << 8)
            {
                obj->u.dropper.timer = 15;
                cart_obj_set_anim(obj, CART_ANIM_DROPPER_SHAKE);
                obj->state = DROP_STATE_SHAKING;
            }
            break;
        case DROP_STATE_SHAKING:
            if ((s16)--obj->u.dropper.timer > 0)
                break;
            cart_obj_set_anim(obj, CART_ANIM_DROPPER_FALL);
            cart_obj_fall(obj, gravity);
            if (obj->pos.y > obj->u.dropper.groundY)
            {
                play_sound(SOUND_CART_LANDING, -1);
                cart_obj_get_sprite(obj)->priority.bits.prio0 = obj->priority;
                cart_obj_get_sprite(obj)->priority.bits.prio1 = obj->priority;
                cart_obj_get_sprite(obj)->priority.bits.prio2 = obj->priority;
                obj->u.dropper.dust->flags.bits.hidden = 0;
                cart_light_start_wobble(gCartGame->light, obj->speedY);
                obj->u.dropper.timer = 20;
                obj->state = DROP_STATE_LANDED;
            }
            break;
        case DROP_STATE_LANDED:
            if ((s16)--obj->u.dropper.timer > 0)
                break;
            obj->u.dropper.dust->flags.bits.hidden = 1;
            obj->state = DROP_STATE_DONE;
            break;
        default:
            break;
        }
        break;
    }
    return 0;
}

/* The same over Luigi's track, without the wobble. */
u32 cart_luigi_dropper_update(struct CartObj *obj, struct TileRing *ground, u16 gravity, struct Vec2 *scroll,
                              u8 msg)
{
    switch (msg)
    {
    case CART_MSG_CREATED:
    case 2:
        break;
    case CART_MSG_ENTER:
        OBJ_CALL(obj, showSprite);
        obj->state = DROP_STATE_ARMED;
        break;
    case CART_MSG_LEAVE:
        OBJ_CALL(obj, hideSprite);
        obj->u.dropper.dust->flags.bits.hidden = 1;
        obj->state = DROP_STATE_IDLE;
        break;
    default:
        obj->u.dropper.groundY = tile_ring_ground_y(ground, obj->pos.x) << 8;
        switch (obj->state)
        {
        case DROP_STATE_IDLE:
        case DROP_STATE_DONE:
            break;
        case DROP_STATE_ARMED:
            if (obj->pos.x - gCartGame->luigi->pos.x < 130 << 8)
            {
                obj->u.dropper.timer = 15;
                cart_obj_set_anim(obj, CART_ANIM_DROPPER_SHAKE);
                obj->state = DROP_STATE_SHAKING;
            }
            break;
        case DROP_STATE_SHAKING:
            if ((s16)--obj->u.dropper.timer > 0)
                break;
            cart_obj_set_anim(obj, CART_ANIM_DROPPER_FALL);
            cart_obj_fall(obj, gravity);
            if (obj->pos.y > obj->u.dropper.groundY)
            {
                play_sound(SOUND_CART_LANDING, -1);
                obj->u.dropper.dust->flags.bits.hidden = 0;
                obj->u.dropper.timer = 20;
                obj->state = DROP_STATE_LANDED;
            }
            break;
        case DROP_STATE_LANDED:
            if ((s16)--obj->u.dropper.timer > 0)
                break;
            obj->u.dropper.dust->flags.bits.hidden = 1;
            obj->state = DROP_STATE_DONE;
            break;
        default:
            break;
        }
        break;
    }
    return 0;
}
