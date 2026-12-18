/* Transition state machines and their transition object classes: setup, per-frame steps,
 * sprites and state changes. */

#include "global.h"
#include "struct/step_vt.h"
#include "struct/sprite.h"
#include "struct/game_state.h"
#include "struct/sys.h"
#include "struct/char_obj.h"
#include "struct/obj_pos.h"
#include "struct/class_vt.h"
#include "struct/obj_class.h"
#include "struct/trans_char.h"
#include "struct/sprite_obj.h"
#include "struct/sub_obj.h"
#include "effect/effect_scene.h"
#include "gfx/sprite_parts.h"
#include "scene/obj_blocks.h"
#include "scene/scene_setup.h"
#include "system/agb_main.h"
#include "structs.h"
#include "transition.h"
#include "minigame/jump_rope.h"
#include "scene/transition_scene.h"
#include "scene/transition_states.h"
#include "text/text_window.h"
#include "system/ram_routines.h"
#include "scene/char_walker.h"
#include "system/mt19937.h"
#include "system/interwork_glue.h"

extern struct Sys gSys;

/* A sprite that slides in from the left, holds, then slides out to the right (obj_anim_fall_step). */
struct FallObj {
    u16 unk00;            /* hold timer, frames */
    u8 filler02[2];
    struct Sprite *unk04; /* its sprite */
    u16 unk08;            /* 1: slide in, 2: hold, 3: slide out */
    u8 filler0A[2];
    u32 unk0C;            /* x (8.8) */
    u8 filler10[4];
    u32 unk14;            /* x speed (8.8) */
    u8 filler18[4];
    u32 unk1C;            /* x acceleration (8.8) */
};

/* Steps a sliding sprite: state 1 slides in, slowing down until it turns back; state 2 holds for
 * 60 frames, then plays song 0x4B and returns 3; state 3 speeds up to the right and, once past
 * x = 240 px, releases the sprite and returns 2. Returns 0 while nothing happens. */
u32 obj_anim_fall_step(struct FallObj *obj)
{
    s32 state = (s16)obj->unk08;

    if (state != 1) {
        if (state <= 1)
            return 0;
        if (state == 2)
            goto hold;
        if (state == 3)
            goto slide_out;
        return 0;
    }
    /* slide in */
    obj->unk14 -= obj->unk1C;
    obj->unk0C += obj->unk14;
    obj->unk04->x = (s32)obj->unk0C >> 8;
    if ((s32)obj->unk14 >= 0)
        return 0;
    obj->unk00 = 0;
    obj->unk08 += 1;
hold:
    obj->unk00 += 1;
    if ((s16)obj->unk00 > 59) {
        set_slot_value(0x4B, -1);
        obj->unk00 = 0;
        obj->unk08 += 1;
        return 3;
    }
    return 0;
slide_out:
    obj->unk14 += obj->unk1C;
    obj->unk0C += obj->unk14;
    obj->unk04->x = (s32)obj->unk0C >> 8;
    if ((s32)obj->unk0C < (240 << 8))
        return 0;
    release_obj_131c((struct ObjNode *)obj->unk04);
    obj->unk04 = 0;
    return 2;
}

/* The same object as FallObj, seen from obj_create_sprite_record. */
struct RecObj {
    u8 filler0[4];
    struct Sprite *unk04; /* its sprite */
    u16 unk08;            /* state of obj_anim_fall_step, 1: moving */
    u8 filler0A[2];
    u32 unk0C;            /* x (8.8) */
    u32 unk10;            /* y (8.8) */
};

struct SceneStep {
    u8 filler0[4];
    const struct StepVt *klass;
};

/* An x, y pair (8.8), as Char keeps its position at unk04 */
struct CharXY {
    s32 x;
    s32 y;
};

/* Creates obj's sprite with the record for the game's language (0x1C-0x20 for languages 0-4,
   0x1B otherwise), puts it at obj's position in whole pixels and starts obj_anim_fall_step
   (state 1). */
void obj_create_sprite_record(struct RecObj *obj)
{
    obj->unk04 = (struct Sprite *)create_obj_de4(4, 0x5005, 1, -1, -1, -1, -1);
    switch (gSys.lang) {
    case 0:
        obj_load_record((struct RecObj *)obj->unk04, 0x1C, -1, (void (*)(void *, s32))0, 0);
        break;
    case 1:
        obj_load_record((struct RecObj *)obj->unk04, 0x1D, -1, (void (*)(void *, s32))0, 0);
        break;
    case 2:
        obj_load_record((struct RecObj *)obj->unk04, 0x1E, -1, (void (*)(void *, s32))0, 0);
        break;
    case 3:
        obj_load_record((struct RecObj *)obj->unk04, 0x1F, -1, (void (*)(void *, s32))0, 0);
        break;
    case 4:
        obj_load_record((struct RecObj *)obj->unk04, 0x20, -1, (void (*)(void *, s32))0, 0);
        break;
    default:
        obj_load_record((struct RecObj *)obj->unk04, 0x1B, -1, (void (*)(void *, s32))0, 0);
        break;
    }
    sprite_update_cd0((struct ObjNode *)obj->unk04);
    obj->unk04->x = (s32)obj->unk0C >> 8;
    obj->unk04->y = (s32)obj->unk10 >> 8;
    obj->unk08 = 1;
}

extern vu16 gUnk_02000004;
extern u16 gUnk_02000040;
extern u16 gUnk_02000048[];
extern vu16 gUnk_02000050; /* shadow of REG_BLDCNT */
extern const u8 gHeapTagTransitionSprite[];
extern const u8 gHeapTagTransitionBasic[];
struct TransObj;
struct TransObj *obj_init_find_type13(struct TransObj *obj);
struct TransObj *obj_init_basic(struct TransObj *obj);
void irq_copy_tilemaps(void);
void irq_hblank_line(void);
// Sets up a scene transition: places both heroes at their start views, points the iris at
// hero A, turns the hblank interrupt on, runs the step's first hook, sets the screen's window
// layers for a mode-2 or mode-0 transition, and allocates the transition's sprite object.
s32 transition_setup_scene(struct SceneStep *step, struct GameState *scene)
{
    struct Sys *sys;
    struct CharObj *heroA;
    struct CharObj *heroB;
    const struct StepVt *cls;
    struct CharXY ref;
    struct CharXY pos;
    struct CharXY *rel;
    u16 mode;

    scene_build_state((struct SceneState *)scene);
    sys = &gSys;
    sys->palMask = -1;
    heroA = scene->charA;
    heroA->y = heroA->unk44 = (s16)view_coord((struct TileObj *)((u32)scene + 0x1C), heroA->x) << 8;
    heroA->unk24 = 9;
    heroB = scene->charB;
    heroB->y = heroB->unk44 = (s16)view_coord((struct TileObj *)((u32)scene + 0x840), heroB->x) << 8;
    heroB->unk24 = 9;
    ref.x = 0x7800;
    ref.y = scene->charB->y;
    *&pos = *(struct CharXY *)&scene->charA->x;
    pos.x -= scene->camX;
    rel = &pos;
    rel->y -= scene->camY;
    obj_set_iris((struct Obj *)scene->camTarget, (s32 *)&ref, (s32 *)rel, 0x32);
    obj_set_value_steps((struct Obj *)scene->camTarget, 0xFE01);
    obj_set_flag_01((struct Obj *)scene->camTarget);
    set_slot_target(0, 0x16, -1);
    REG_IME = 0;
    gUnk_02000004 &= ~DISPSTAT_HBLANK_IRQ;
    REG_IE &= ~IRQ_HBLANK;
    REG_IF |= IRQ_HBLANK;
    REG_IME = 1;
    set_irq_callback(2, irq_copy_tilemaps);
    set_irq_callback(4, irq_hblank_line);
    REG_IME = 0;
    gUnk_02000004 |= DISPSTAT_HBLANK_IRQ;
    REG_IE |= IRQ_HBLANK;
    REG_IF |= IRQ_HBLANK;
    REG_IME = 1;
    if (step != NULL) {
        cls = step->klass;
        cls->release((u8 *)step + cls->off8, 3);
    }
    if (scene->sceneState == 0) {
        mode = scene->flags & 2;
        if (mode != 0) {
            register vu16 *p asm("r1");

            *(vu16 *)0x02000000 |= 0x400;
            *(vu16 *)0x02000000 |= 0x2000;
            p = (vu16 *)gUnk_02000048;
            *p = 0x3F;
            p++;
            *p = 0x1F;
            p += 3;
            *p = 0x3F44;
            p++;
            *p = 0x1008;
            gUnk_02000040 = 0;
            p -= 7;
            *p = 0xA0;
        } else {
            vu16 *p;

            *(vu16 *)0x02000000 &= 0xFBFF;
            p = &gUnk_02000050;
            *p = mode;
            p += 2;
            *p = mode;
        }
        obj_clear_flag_01((struct Obj *)scene->camTarget);
        scene->unk1CAC = obj_init_find_type13(heap_alloc2(0x50, 1, gHeapTagTransitionSprite, 0));
    } else {
        scene->unk1CAC = obj_init_basic(heap_alloc2(0x28, 1, gHeapTagTransitionBasic, 0));
    }
    return 1;
}

extern struct GameState *gGamePtr;
extern u16 gUnk_0200000C;
extern const u8 gHeapTagTransitionRec[];
extern const u8 gTransitionClassDf20[];
struct GameState;
s32 transition_scene_update(struct GameState *game);
struct Obj;
void obj_build_iris_rows(struct Obj *obj, s32 *offset);
void game_set_chars_active(struct GameState *game, u32 active);
void obj_clear_flag_01(struct Obj *obj);

/* Iris transition, one of two variants: state 0 sets up the window and palette (or fades it when skipping),
 * state 1 shows the iris sprite, state 2 waits for the fall animation then aims the iris at the player,
 * state 3 closes the iris in on the player and picks the sprite kind from its distance, and state 4 hands
 * over to the transition's own object. */
s32 transition_step_a(struct TransIris *obj, u8 *game)
{
    u16 skip_flag;
    u32 *iris;
    u32 *player;
    s32 iris_px;
    void *rec;

    transition_scene_update((struct GameState *)game);
    switch (obj->state)
    {
    case 0:
        skip_flag = *(u16 *)(game + GAME_FLAGS) & 2;
        if (skip_flag != 0)
        {
            register vu16 *p asm("r1");

            *(vu16 *)0x02000000 |= 0x400;
            *(vu16 *)0x02000000 |= 0x2000;
            p = (vu16 *)gUnk_02000048;
            *p = 0x3F;
            p++;
            *p = 0x1F;
            p += 3;
            *p = 0x3F44;
            p++;
            *p = 0x1008;
            p -= 9;
            *p = 0;
            p += 2;
            *p = 0xA0;
        }
        else
        {
            vu16 *p;

            *(vu16 *)0x02000000 &= 0xFBFF;
            p = &gUnk_02000050;
            *p = skip_flag;
            p += 2;
            *p = skip_flag;
        }
        obj->state++;
    case 1:
        DISPCNT_SHADOW |= 0x1B40;
        obj_create_sprite_record(*(void **)(game + 0x1CA0));
        obj->state++;
    case 2:
        if (obj_anim_fall_step(*(void **)(game + 0x1CA0)) != 3)
            break;
        obj->unk24 = gUnk_0200000C & 3;
        player = (u32 *)&gGamePtr->charB;
        obj->stepX = (*(s32 *)(*player + 4) - 0x7800) / 50;
        obj->stepY = (*(s32 *)(*player + 8) - 0x5000) / 50;
        obj->size = 0xA000;
        obj->speed = 0x233;
        obj->unkC = 0x1E;
        obj->state++;
    case 3:
        if (obj_anim_fall_step(*(void **)(game + 0x1CA0)) != 2)
        {
            if (obj->size <= 0x3200)
                obj->size = 0x3200;
            iris = (u32 *)(game + 0x1CB4);
            obj_build_iris_rows((void *)*iris, (void *)(*(u32 *)(game + 0x1C98) + 4));
            *(s32 *)(*iris + 0xC) += obj->stepX;
            *(s32 *)(*iris + 0x10) += obj->stepY;
            obj->size -= obj->speed;
            iris_px = *(s32 *)(*iris + 0xC) >> 8;
            if (iris_px > 10)
                obj_set_sprite_kind(*(void **)(game + 0x1C98), 0);
            else if (iris_px > 4)
                obj_set_sprite_kind(*(void **)(game + 0x1C98), 4);
            else if (iris_px > -5)
                obj_set_sprite_kind(*(void **)(game + 0x1C98), 5);
            else
                obj_set_sprite_kind(*(void **)(game + 0x1C98), 6);
            break;
        }
        obj->state++;
    case 4:
        game_set_chars_active((struct GameState *)game, 0);
        obj->sub->fn0C((u8 *)obj + obj->sub->offset8, 3);
        if (game[GAME_STATE] == 0)
        {
            obj_clear_flag_01(*(void **)(game + 0x1CB4));
            *(void **)(game + GAME_1CAC) = obj_init_find_type13(heap_alloc2(0x50, 1, gHeapTagTransitionSprite, 0));
        }
        else
        {
            rec = heap_alloc2(0xC, 1, gHeapTagTransitionRec, 0);
            obj_reset_e400(rec);
            ((struct TransRec *)rec)->table = (const struct ClassVt *)gTransitionClassDf20;
            *(u32 *)((u8 *)rec + 8) = 0;
            *(void **)(game + GAME_1CAC) = rec;
        }
        break;
    }
    return 1;
}

extern u8 gGameMode[];
extern u8 *gUnk_03001014;
extern u8 gText[];
extern u16 gUnk_02000008;
extern u16 gUnk_02000004;
extern u16 gUnk_02000080;
extern const struct SceneStateEntry gSceneStateTable_083CCAC0[];

/* gUnk_03001014: the iris window hblank_iris_window draws */
struct IrisWindow
{
    u32 unk0 : 16;
    u32 size : 16; /* radius, pixels */
};

/* the transition's window object (window_obj_setup) */
struct TransWindow
{
    u8 filler0[0xA2];
    u16 unkA2;
};

/* gText + 0x11C518: a text per language (gSys[0x8C0]) */
struct LangText
{
    const void *text[1];
};

/* the game's flag word as a struct field: `*(u16 *)(game + GAME_FLAGS) |= 4` swaps the registers */
struct GameFlagsView
{
    u8 filler0[GAME_FLAGS];
    u16 flags;
};

/* gGameMode's low 5 bits, signed */
#define GAME_MODE_S5 ((s32)((u32)gGameMode[0] << 27) >> 27)
extern const u8 gTransitionClassDec0[];
extern const u8 gHeapTagTransitionObjDec0[];
extern const u8 gHeapTagTransitionObjDea0[];
extern const u8 gHeapTagScanPoolObj[];
extern const u8 gHeapTagWindowObj[];

void game_var_write(s32 index, u8 value);
void sync_script_vars(void);
struct TileObj;
void obj_free_tile_bufs(struct TileObj *obj);
struct TileRing;
void obj_setup_tiles(struct TileRing *ring, const void *packedMap, s32 mapW, s32 mapH, s32 x, s32 y, s32 unk810, s32 unk80C);
u32 dma3_copy_tilemap(struct TileObj *obj);
void hblank_iris_window(void);

#define DISPCNT_SHADOW (*(u16 *)0x02000000)
#define GAME_1064 0x1064
#define GAME_1CA8 0x1CA8
#define GAME_1CAC 0x1CAC
#define GAME_FLAGS 0x1CC4
#define GAME_STATE 0x1F20

s32 transition_states_transition_step_b(struct TransStep *obj, u8 *game)
{
    s32 status;
    void **win;
    u8 skip;
    vu16 *reg; /* DISPCNT shadow, then the blend shadows (one variable, as in transition_step_d) */

    switch (obj->state)
    {
    case 0:
        status = transition_scene_update((struct GameState *)game);
        if (status != 0)
            sync_script_vars();
        if (status == 1)
        {
            if (GAME_MODE_S5 > 5 && gGamePtr->sceneState > 4)
            {
                struct TransRec *rec;

                game_var_write(0x1D, 1);
                obj->sub->fn0C((u8 *)obj + obj->sub->offset8, 3);
                rec = heap_alloc2(0x18, 1, gHeapTagTransitionObjDec0, 0);
                obj_reset_e400((struct TransObj *)rec);
                rec->table = (const struct ClassVt *)gTransitionClassDec0;
                rec->unk14 = 0;
                *(void **)(game + GAME_1CAC) = rec;
            }
            else
            {
                obj->sub->fn0C((u8 *)obj + obj->sub->offset8, 3);
                *(void **)(game + GAME_1CAC) =
                    transition_states_obj_init_scan_pool(heap_alloc2(0x1C, 1, gHeapTagScanPoolObj, 0), (struct TransGame *)game);
            }
        }
        else if (status == 2)
        {
            /* the same as above; this copy is cross-jumped into it */
            struct TransRec *rec;

            game_var_write(0x1D, 1);
            obj->sub->fn0C((u8 *)obj + obj->sub->offset8, 3);
            rec = heap_alloc2(0x18, 1, gHeapTagTransitionObjDec0, 0);
            obj_reset_e400((struct TransObj *)rec);
            rec->table = (const struct ClassVt *)gTransitionClassDec0;
            rec->unk14 = 0;
            *(void **)(game + GAME_1CAC) = rec;
            return 1;
        }
        else if (status == 3)
        {
            if (GAME_MODE_S5 > 5)
            {
                if (*(s16 *)((u8 *)gGamePtr->mainObj + 0x1C) == 0)
                    game_var_write(0x1D, 0);
                else
                    game_var_write(0x1D, 1);
            }
            else
            {
                game_var_write(0x1D, 0);
            }
            obj->sub->fn0C((u8 *)obj + obj->sub->offset8, 3);
            *(void **)(game + GAME_1CAC) = obj_init_alloc(heap_alloc2(0x18, 1, gHeapTagTransitionObjDea0, 0));
            return 1;
        }
        break;

    case 1:
        obj_free_tile_bufs((struct TileObj *)(game + GAME_1064));
        reg = (vu16 *)0x02000000;
        *reg &= 0xFEFF;
        *(u16 *)(game + GAME_FLAGS) &= 0xFFFB;
        obj->state++;
        break;

    case 2:
        *(vu16 *)0x02000000 |= 0x100;
        win = (void **)(game + GAME_1CA8);
        *win = window_obj_setup(heap_alloc2(0xA4, 0, gHeapTagWindowObj, 0), 0, 2, 0x1C, 0xD);
        {
            /* the constant in a variable: a plain constant store adds the field offset first */
            u16 valA2 = 0x6F;

            ((struct TransWindow *)*win)->unkA2 = valA2;
        }
        win_set_layout(*win, (u8 *)((const struct LangText *)(gText + 0x11C518))->text[gSys.lang], 0x35, 0x3D);
        obj->state++;
        break;

    case 3:
        status = obj_flush_anim(*(void **)(game + GAME_1CA8));
        if (status != -1)
        {
            obj_release_and_flush(*(void **)(game + GAME_1CA8), 0);
            if (status == 1)
            {
                obj->state = 0xA;
            }
            else if (status == 2 || status == 999)
            {
                *(vu16 *)0x02000000 &= 0xFEFF;
                obj->state++;
            }
        }
        break;

    case 4:
        if (*(void **)(game + GAME_1CA8) != NULL)
            window_destroy(*(void **)(game + GAME_1CA8), 3);
        *(void **)(game + GAME_1CA8) = NULL;
        *(vu16 *)0x02000000 &= 0xFEFF;
        obj->state++;
        break;

    case 5:
        obj_setup_tiles((struct TileRing *)(game + GAME_1064), gSceneStateTable_083CCAC0[game[GAME_STATE]].tilemap, 0x60, 0x20, 0, 0,
                        0x0600E000, 0);
        dma3_copy_tilemap((struct TileObj *)(game + GAME_1064));
        *(vu16 *)&gUnk_02000008 = 0x1C03;
        *(vu16 *)0x02000000 |= 0x100;
        ((struct GameFlagsView *)game)->flags |= 4;
        obj->state = 0;
        break;

    case 10:
        if (*(void **)(game + GAME_1CA8) != NULL)
            window_destroy(*(void **)(game + GAME_1CA8), 3);
        *(void **)(game + GAME_1CA8) = NULL;
        obj->counter = 0;
        ((struct IrisWindow *)gUnk_03001014)->size = 0;
        REG_IME = 0;
        gUnk_02000004 &= 0xFFEF;
        REG_IE &= 0xFFFD;
        REG_IF |= 2;
        REG_IME = 1;
        set_irq_callback(4, hblank_iris_window);
        REG_IME = 0;
        gUnk_02000004 |= 0x10;
        REG_IE |= 2;
        REG_IF |= 2;
        REG_IME = 1;
        obj->state = 0xB;
        break;

    case 11:
        ((struct IrisWindow *)gUnk_03001014)->size = obj->counter >> 8;
        obj->counter += 0x200;
        if (obj->counter <= 0x5000)
            break;
        game_var_write(0x1D, 0);
        skip = gGameMode[1] & 0x80;
        if (skip)
        {
            vu16 *bld = &gUnk_02000050;

            *bld = 0;
            bld += 2;
            *bld = 0;
        }
        else
        {
            reg = &gUnk_02000050;
            *reg = 0xDF;
            REG_BLDCNT = *reg;
            reg += 2;
            *reg = 0x1F;
            REG_BLDY = *reg;
            gUnk_02000080 = skip;
        }
        obj->sub->fn0C((u8 *)obj + obj->sub->offset8, 3);
        return 0;
    }
    return 1;
}

/* x, y in 24.8 fixed point */

/* an object of the game's pool (and the two characters) */
struct DdfChar
{
    u8 filler0[4];
    struct ObjPos pos;      /* 0x04 */
    struct ObjPos prev;     /* 0x0C */
    u16 unk14;
    u8 filler16[2];
    u16 unk18;
    u8 filler1A[0x24 - 0x1A];
    u8 unk24;
    u8 kind;                /* 0x25 */
    u8 sub;                 /* 0x26 */
    u8 filler27[0x36 - 0x27];
    u16 flags36;
    u8 filler38[0x44 - 0x38];
    s32 limitY;             /* the ground below it */
};

/* the camera object (game + 0x1CB4) */
struct DdfCam
{
    u8 filler0[0xC];
    s32 unkC;
    s32 unk10;
    u8 filler14[0x2C - 0x14];
    u16 flags2C;
    u8 filler2E[0x34 - 0x2E];
    s32 unk34;
};

/* the three-digit counter (game + 0x1CB0) */
struct DdfCounter
{
    void *digit[3];
    u8 fillerC[0x1C - 0xC];
    union
    {
        s16 half;
        s32 word;
    } value;
};

struct DdfGame
{
    u8 filler0[0x1898];
    struct DdfChar *pool[0x100];
    struct DdfChar *charA;          /* 0x1C98 */
    struct DdfChar *charB;          /* 0x1C9C */
    u8 filler1CA0[0x1CA8 - 0x1CA0];
    void *win;                      /* 0x1CA8 */
    void *next;                     /* 0x1CAC */
    struct DdfCounter *counter;     /* 0x1CB0 */
    struct DdfCam *cam;             /* 0x1CB4 */
    s32 camX;                       /* 0x1CB8 */
    s32 camY;                       /* 0x1CBC */
    u8 filler1CC0[4];
    u16 flags;                      /* 0x1CC4 */
    u8 filler1CC6[0x1F24 - 0x1CC6];
    s16 unk1F24;
};

/* obj_step_ddf00's object (class Df00, made by obj_init_find_type13) */
struct TransDf00
{
    s32 state;
    struct TransSub *sub;
    s32 timer;
    struct ObjPos savedA;           /* 0x0C */
    struct ObjPos savedB;           /* 0x14 */
    s32 value;                      /* 0x1C */
    struct ObjPos pos5;             /* 0x20 */
    struct ObjPos pos6;             /* 0x28 */
    void *win;                      /* 0x30 */
    u8 filler34[4];
    struct DdfChar *mark;           /* 0x38 */
    s32 base;                       /* 0x3C */
    s32 iris;                       /* 0x40 */
    struct ObjPos savedFocus;       /* 0x44 */
    struct DdfChar *focus;          /* 0x4C */
};

#define DDF_TEXT(ofs) (((const struct LangText *)(gText + (ofs)))->text[gSys.lang])


static inline struct DdfChar *ddf_find_kind_sub(struct DdfGame *game, s32 kind, s32 sub)
{
    s32 i;

    for (i = 0; i <= 0xFF; i++)
    {
        if (game->pool[i] != 0 && game->pool[i]->kind == kind && game->pool[i]->sub == sub)
            return game->pool[i];
    }
    return 0;
}

static inline struct DdfChar *ddf_find_kind(struct DdfGame *game, s32 kind)
{
    s32 i;

    for (i = 0; i <= 0xFF; i++)
    {
        if (game->pool[i] != 0 && game->pool[i]->kind == kind)
            return game->pool[i];
    }
    return 0;
}

/* Puts a character back at a saved position (its previous position too). */
static inline void ddf_char_put(struct DdfChar *o, struct ObjPos *pos)
{
    o->pos = *pos;
    o->prev = *pos;
}

static inline u32 ddf_char_falling(struct DdfChar *o)
{
    s32 y = o->pos.y;
    s32 limit = o->limitY;

    return y < limit;
}

static inline u32 ddf_char_idle(struct DdfChar *o)
{
    return o->unk24 == 0;
}

static inline s32 ddf_counter_get(struct DdfCounter *c)
{
    return c->value.half;
}

static inline void ddf_counter_set(struct DdfCounter *c, s16 value)
{
    if (value < 0)
        c->value.word = 0;
    else
        c->value.word = value;
    obj_update_digits((struct TransObj *)c);
}


/* Switches the hblank interrupt handler to the iris window, with the interrupt off. */
static inline void ddf_hblank_iris(void)
{
    REG_IME = 0;
    gUnk_02000004 &= 0xFFEF;
    REG_IE &= 0xFFFD;
    REG_IF |= 2;
    REG_IME = 1;
    set_irq_callback(4, hblank_iris_window);
    REG_IME = 0;
    gUnk_02000004 |= 0x10;
    REG_IE |= 2;
    REG_IF |= 2;
    REG_IME = 1;
}

/* Switches the hblank interrupt handler back to irq_hblank_line. */
static inline void ddf_hblank_line(void)
{
    REG_IME = 0;
    gUnk_02000004 &= 0xFFEF;
    REG_IE &= 0xFFFD;
    REG_IF |= 2;
    REG_IME = 1;
    set_irq_callback(4, irq_hblank_line);
    REG_IME = 0;
    gUnk_02000004 |= 0x10;
    REG_IE |= 2;
    REG_IF |= 2;
    REG_IME = 1;
}

void obj_set_flag_08(struct Obj *obj, s32 on);
void obj_set_flag_01(struct Obj *obj);
struct CamXY;
void obj_place_on_screen(struct Obj *obj, struct CamXY *cam);
struct ObjPos *obj_ofs_addr(struct Obj *obj);
s32 obj_get_base(struct Obj *obj);

/* Puts the camera back over character A. */
static inline void ddf_cam_to_char(struct DdfGame *game)
{
    struct ObjPos pos;
    struct ObjPos *rel;

    *&pos = game->charA->pos;
    pos.x -= game->camX;
    rel = &pos;
    rel->y -= game->camY;
    obj_place_on_screen((struct Obj *)game->cam, (struct CamXY *)rel);
}

s32 obj_step_ddf00(struct TransDf00 *obj, struct DdfGame *game)
{
    struct DdfChar *ch;
    struct DdfCounter *counter;
    void **next;
    void *rec;
    s32 mask;

    mask = -5;
    switch (obj->state)
    {
    case 0:
        obj->win = game->win;
        game_set_chars_active((struct GameState *)game, 1);
        obj_clear_flag_01((struct Obj *)game->cam);
        obj_set_flag_08((struct Obj *)game->cam, 0);
        game->cam->flags2C |= 0x20;
        *(vu16 *)0x02000000 |= 0x1B40;
        *(vu16 *)0x02000008 &= 0xFFFC;
        obj->state = 0x14;
    case 0x14:
        obj->timer = 0x3C;
        obj->state = 0x1E;
        break;
    case 0x1E:
        if (--obj->timer > 0)
            break;
        obj_update_scroll((struct TransObj *)obj, (u8 *)DDF_TEXT(0x11C43C));
        obj->state = 0x15;
        break;
    case 0x15:
        if (obj_is_ready((struct TransObj *)obj) != 0)
            break;
        obj_update_scroll((struct TransObj *)obj, (u8 *)DDF_TEXT(0x11CA54));
        obj->state++;
        break;
    case 0x16:
        if (obj_is_ready((struct TransObj *)obj) != 0)
            break;
        obj_slide_setup(game->win, 0, 0xA0, 0x1E);
        obj->timer = 0x1E;
        obj->state = 0x20;
    case 0x20:
        obj_slide_advance(game->win);
        if (--obj->timer > 0)
            break;
        obj->state = 0x21;
        break;
    case 0x21:
    {
        struct ObjPos pos;

        if ((gSys.keys[0].pressed & 1) == 0)
            break;
        set_slot_value(0x54, -1);
        game->cam->unkC += 0x3C00;
        *&pos = game->charA->pos;
        pos.x -= game->camX;
        pos.y -= game->camY;
        obj_place_on_screen((struct Obj *)game->cam, (struct CamXY *)(&pos));
        obj_set_flag_01((struct Obj *)game->cam);
        obj_release_and_flush(game->win, 1);
        obj->timer = 0x3C;
        obj->state = 0x1F;
        break;
    }
    case 0x1F:
        if (--obj->timer > 0)
            break;
        obj_update_scroll((struct TransObj *)obj, (u8 *)DDF_TEXT(0x11C464));
        obj->state = 0x17;
        break;
    case 0x17:
        if (obj_is_ready((struct TransObj *)obj) != 0)
            break;
        game->flags |= 8;
        obj_slide_setup(game->win, 0, 0xA0, 0x1E);
        obj->timer = 0xB4;
        obj->state++;
    case 0x18:
        obj_slide_advance(game->win);
        if (--obj->timer > 0)
            break;
        game->flags &= 0xFFF7;
        obj_update_scroll((struct TransObj *)obj, (u8 *)DDF_TEXT(0x11C478));
        obj->state++;
        break;
    case 0x19:
        if (obj_flush_anim(game->win) != 0)
            break;
        game->flags |= 8;
        obj_slide_setup(game->win, 0, 0xA0, 0x1E);
        obj->state++;
        break;
    case 0x1A:
    {
        struct ObjPos pos;
        struct ObjPos *rel;
        struct ObjPos *ofs;
        s32 dx;
        s32 dy;

        obj_slide_advance(game->win);
        *&pos = game->charA->pos;
        pos.x += obj_ofs_addr((struct Obj *)game->cam)->x;
        ofs = obj_ofs_addr((struct Obj *)game->cam);
        rel = &pos;
        rel->y += ofs->y;
        dx = game->charB->pos.x - pos.x;
        dy = game->charB->pos.y - rel->y;
        if (((s32 (*)(s32))gMathRoutines)(dx * dx + dy * dy) > 0xFFF)
            break;
        game->flags &= 0xFFF7;
        obj_update_scroll((struct TransObj *)obj, (u8 *)DDF_TEXT(0x11CA40));
        obj->state++;
        break;
    }
    case 0x1B:
        if (obj_flush_anim(game->win) != 0)
            break;
        obj_release_and_flush(game->win, 1);
        obj->timer = 0x3C;
        obj->state++;
    case 0x1C:
        if (--obj->timer > 0)
            break;
        obj_update_scroll((struct TransObj *)obj, (u8 *)DDF_TEXT(0x11C9DC));
        obj->state++;
        break;
    case 0x1D:
        if (obj_is_ready((struct TransObj *)obj) != 0)
            break;
        obj->state = 0x28;
        break;
    case 0x28:
        ((struct DdfGame *)gGamePtr)->charA->flags36 |= 4;
        ((struct DdfGame *)gGamePtr)->charB->flags36 |= 4;
        game_set_chars_active((struct GameState *)game, 0);
        game_set_chars_active((struct GameState *)game, 1);
        obj_update_scroll((struct TransObj *)obj, (u8 *)DDF_TEXT(0x11C9F0));
        obj->state++;
        break;
    case 0x29:
        if (obj_is_ready((struct TransObj *)obj) != 0)
            break;
        obj_slide_setup(game->win, 0, 0xA0, 0x1E);
        obj->timer = 0x1E;
        obj->state++;
        break;
    case 0x2A:
        obj_slide_advance(game->win);
        if (--obj->timer > 0)
            break;
        game->flags |= 1;
        ((struct DdfGame *)gGamePtr)->charA->flags36 &= 0xFFFB;
        ((struct DdfGame *)gGamePtr)->charB->flags36 &= 0xFFFB;
        if (ddf_char_falling(game->charB))
        {
            obj_update_scroll((struct TransObj *)obj, (u8 *)DDF_TEXT(0x11C3B0));
            game->flags &= 0xFFFE;
            obj->state = 0x32;
            break;
        }
        if (ddf_char_falling(game->charA))
            obj->state = 0x2B;
        break;
    case 0x32:
        obj_flush_anim(game->win);
        if (ddf_char_falling(game->charB))
            break;
        obj->state = 0x28;
        break;
    case 0x2B:
        if (ddf_char_falling(game->charA))
            break;
        game->flags &= 0xFFFE;
        ((struct DdfGame *)gGamePtr)->charA->flags36 |= 4;
        ((struct DdfGame *)gGamePtr)->charB->flags36 |= 4;
        obj->state++;
    case 0x2C:
        obj->state++;
    case 0x2D:
        obj_update_scroll((struct TransObj *)obj, (u8 *)DDF_TEXT(0x11C39C));
        obj->state++;
    case 0x2E:
        if (obj_is_ready((struct TransObj *)obj) != 0)
            break;
        obj_slide_setup(game->win, 0, 0xA0, 0x1E);
        obj->timer = 0x1E;
        obj->state++;
    case 0x2F:
        obj_slide_advance(game->win);
        if (--obj->timer > 0)
            break;
        game->flags |= 1;
        ((struct DdfGame *)gGamePtr)->charA->flags36 &= 0xFFFB;
        ((struct DdfGame *)gGamePtr)->charB->flags36 &= 0xFFFB;
        if (ddf_char_falling(game->charA))
        {
            obj_update_scroll((struct TransObj *)obj, (u8 *)DDF_TEXT(0x11C3B0));
            game->flags &= 0xFFFE;
            obj->state++;
            break;
        }
        if (ddf_char_falling(game->charB))
            obj->state = 0x5A;
        break;
    case 0x30:
        obj_flush_anim(game->win);
        if (ddf_char_falling(game->charA))
            break;
        obj->state = 0x2D;
        break;
    case 0x5A:
        if (ddf_char_falling(game->charB))
            break;
        game->flags &= 0xFFFE;
        obj_update_scroll((struct TransObj *)obj, (u8 *)DDF_TEXT(0x11CA04));
        obj->state++;
    case 0x5B:
        if (obj_is_ready((struct TransObj *)obj) != 0)
            break;
        obj->state = 0x64;
        break;
    case 0x64:
        obj_update_scroll((struct TransObj *)obj, (u8 *)DDF_TEXT(0x11C3C4));
        obj->state++;
    case 0x65:
        if (obj_is_ready((struct TransObj *)obj) != 0)
            break;
        obj->state = 0x66;
        break;
    case 0x66:
        obj_update_scroll((struct TransObj *)obj, (u8 *)DDF_TEXT(0x11C3D8));
        obj->state++;
    case 0x67:
        if (obj_is_ready((struct TransObj *)obj) != 0)
            break;
        obj_slide_setup(game->win, 0, 0xA0, 0x1E);
        obj->state = 0x6E;
        break;
    case 0x6E:
        game_set_chars_active((struct GameState *)game, 0);
        game->charA->flags36 &= 0xFFFB;
        game->charB->flags36 &= 0xFFFB;
        obj->savedA = game->charA->pos;
        obj->savedB = game->charB->pos;
        obj->mark = ddf_find_kind_sub(game, 8, 0);
        obj->savedFocus = obj->focus->pos;
        obj->timer = 0x5A;
        obj->state++;
    case 0x6F:
        obj_slide_advance(game->win);
        if (game->charA->pos.x > obj->mark->pos.x + 0x3000)
        {
            game_set_chars_active((struct GameState *)game, 1);
            if (!ddf_char_idle(obj->focus))
                break;
            obj_update_scroll((struct TransObj *)obj, (u8 *)DDF_TEXT(0x11CA18));
            obj->state = 0x71;
            break;
        }
        if (ddf_counter_get(game->counter) != 1)
            break;
        game_set_chars_active((struct GameState *)game, 1);
        if (!ddf_char_idle(obj->focus))
            break;
        obj->state++;
        break;
    case 0x70:
        obj->mark = ddf_find_kind_sub(game, 8, 1);
        obj->state = 0x78;
        break;
    case 0x71:
        if (obj_is_ready((struct TransObj *)obj) != 0)
            break;
        obj->iris = 0;
        ((struct IrisWindow *)gUnk_03001014)->size = 0;
        ddf_hblank_iris();
        obj->state = 0x72;
        break;
    case 0x72:
        ((struct IrisWindow *)gUnk_03001014)->size = obj->iris >> 8;
        obj->iris += 0x200;
        if (obj->iris <= 0x5000)
            break;
        obj_release_and_flush(game->win, 1);
        game->cam->unkC = 0;
        game->cam->unk10 = 0;
        ddf_cam_to_char(game);
        ddf_char_put(game->charA, &obj->savedA);
        ddf_char_put(game->charB, &obj->savedB);
        obj->focus->pos = obj->savedFocus;
        obj->state = 0x73;
        break;
    case 0x73:
        ((struct IrisWindow *)gUnk_03001014)->size = obj->iris >> 8;
        obj->iris -= 0x200;
        if (obj->iris >= 0)
            break;
        ddf_hblank_line();
        obj->state = 0x64;
        break;
    case 0x78:
        obj_update_scroll((struct TransObj *)obj, (u8 *)DDF_TEXT(0x11C3EC));
        obj->state++;
        break;
    case 0x79:
        if (obj_is_ready((struct TransObj *)obj) != 0)
            break;
        obj_slide_setup(game->win, 0, 0xA0, 0x1E);
        obj->savedA = game->charA->pos;
        obj->savedB = game->charB->pos;
        obj->savedFocus = obj->focus->pos;
        game_set_chars_active((struct GameState *)game, 0);
        obj->state++;
        break;
    case 0x7A:
        obj_slide_advance(game->win);
        if (game->charB->pos.x > obj->mark->pos.x + 0x3000)
        {
            game_set_chars_active((struct GameState *)game, 1);
            if (!ddf_char_idle(obj->focus))
                break;
            obj_update_scroll((struct TransObj *)obj, (u8 *)DDF_TEXT(0x11CA18));
            obj->state = 0x7C;
            break;
        }
        if (ddf_counter_get(game->counter) != 2)
            break;
        game_set_chars_active((struct GameState *)game, 1);
        if (!ddf_char_idle(obj->focus))
            break;
        obj_update_scroll((struct TransObj *)obj, (u8 *)DDF_TEXT(0x11CA2C));
        obj->state++;
        break;
    case 0x7B:
        if (obj_is_ready((struct TransObj *)obj) != 0)
            break;
        obj->state = 0x82;
        break;
    case 0x7C:
        if (obj_is_ready((struct TransObj *)obj) != 0)
            break;
        obj->iris = 0;
        ((struct IrisWindow *)gUnk_03001014)->size = 0;
        ddf_hblank_iris();
        obj->state++;
        break;
    case 0x7D:
        ((struct IrisWindow *)gUnk_03001014)->size = obj->iris >> 8;
        obj->iris += 0x200;
        if (obj->iris <= 0x5000)
            break;
        obj_release_and_flush(game->win, 1);
        game->cam->unkC = 0;
        game->cam->unk10 = 0;
        ddf_cam_to_char(game);
        ddf_char_put(game->charA, &obj->savedA);
        ddf_char_put(game->charB, &obj->savedB);
        obj->focus->pos = obj->savedFocus;
        obj->state++;
        break;
    case 0x7E:
        ((struct IrisWindow *)gUnk_03001014)->size = obj->iris >> 8;
        obj->iris -= 0x200;
        if (obj->iris >= 0)
            break;
        ddf_hblank_line();
        obj->state = 0x78;
        break;
    case 0x82:
        obj_update_scroll((struct TransObj *)obj, (u8 *)DDF_TEXT(0x11C414));
        obj->state++;
    case 0x83:
        if (obj_flush_anim(game->win) != 0)
            break;
        obj_update_scroll((struct TransObj *)obj, (u8 *)DDF_TEXT(0x11C428));
        obj->state++;
    case 0x84:
        if (obj_flush_anim(game->win) != 0)
            break;
        obj->savedA = game->charA->pos;
        obj->savedB = game->charB->pos;
        obj->value = ddf_counter_get(game->counter);
        obj->pos5 = ddf_find_kind(game, 5)->pos;
        obj->pos6 = ddf_find_kind(game, 6)->pos;
        obj->savedFocus = obj->focus->pos;
        obj->timer = 0x294;
        game_set_chars_active((struct GameState *)game, 0);
        obj_slide_setup(game->win, 0, 0xA0, 0x1E);
        obj->state++;
        break;
    case 0x85:
        obj_slide_advance(game->win);
        if (--obj->timer < 0)
        {
            game_set_chars_active((struct GameState *)game, 1);
            if (!ddf_char_idle(obj->focus))
                break;
            obj->state = 0x8B;
            break;
        }
        if (ddf_counter_get(game->counter) != 0)
            break;
        game_set_chars_active((struct GameState *)game, 1);
        if (!ddf_char_idle(obj->focus))
            break;
        obj_update_scroll((struct TransObj *)obj, (u8 *)DDF_TEXT(0x11CA18));
        obj->state++;
        break;
    case 0x86:
        if (obj_is_ready((struct TransObj *)obj) != 0)
            break;
        obj->iris = 0;
        ((struct IrisWindow *)gUnk_03001014)->size = 0;
        ddf_hblank_iris();
        obj->state++;
        break;
    case 0x87:
        ((struct IrisWindow *)gUnk_03001014)->size = obj->iris >> 8;
        obj->iris += 0x200;
        if (obj->iris <= 0x5000)
            break;
        obj_release_and_flush(game->win, 1);
        ch = ddf_find_kind(game, 5);
        ch->pos = obj->pos5;
        ch->prev = obj->pos5;
        ch->unk14 = 0;
        ch->unk18 = 0;
        ch->unk24 = 0;
        ch = ddf_find_kind(game, 6);
        ch->pos = obj->pos6;
        ch->prev = obj->pos6;
        ch->unk14 = 0;
        ch->unk18 = 0;
        ch->unk24 = 0;
        game->cam->unkC = 0;
        game->cam->unk10 = 0;
        ddf_cam_to_char(game);
        ddf_char_put(game->charA, &obj->savedA);
        ddf_char_put(game->charB, &obj->savedB);
        ddf_counter_set(game->counter, obj->value);
        obj->focus->pos = obj->savedFocus;
        obj->state++;
        break;
    case 0x88:
        ((struct IrisWindow *)gUnk_03001014)->size = obj->iris >> 8;
        obj->iris -= 0x200;
        if (obj->iris >= 0)
            break;
        ddf_hblank_line();
        obj->state = 0x82;
        break;
    case 0x8B:
        obj->savedA = game->charA->pos;
        obj->savedB = game->charB->pos;
        obj->base = obj_get_base((struct Obj *)game->cam);
        obj->savedFocus = obj->focus->pos;
        obj->state = 0x8C;
        break;
    case 0x8C:
        obj_update_scroll((struct TransObj *)obj, (u8 *)DDF_TEXT(0x11C504));
        obj->mark = ddf_find_kind(game, 0x11);
        obj->state++;
        break;
    case 0x8D:
        if (obj_flush_anim(game->win) != 0)
            break;
        obj_release_and_flush(game->win, 1);
        obj_set_flag_08((struct Obj *)game->cam, 1);
        game_set_chars_active((struct GameState *)game, 0);
        game->cam->flags2C &= mask;
        obj->state++;
    case 0x8E:
        if (game->charA->pos.x > obj->mark->pos.x + 0x3000)
        {
            game_set_chars_active((struct GameState *)game, 1);
            if (!ddf_char_idle(obj->focus))
                break;
            obj_update_scroll((struct TransObj *)obj, (u8 *)DDF_TEXT(0x11CA18));
            obj->state++;
            break;
        }
        if ((game->cam->flags2C & 4) == 0)
            break;
        obj->timer = 0x14;
        obj->state = 0x96;
        break;
    case 0x8F:
        if (obj_flush_anim(game->win) != 0)
            break;
        obj->iris = 0;
        ((struct IrisWindow *)gUnk_03001014)->size = 0;
        ddf_hblank_iris();
        obj->state++;
        break;
    case 0x90:
        ((struct IrisWindow *)gUnk_03001014)->size = obj->iris >> 8;
        obj->iris += 0x200;
        if (obj->iris <= 0x5000)
            break;
        obj_release_and_flush(game->win, 1);
        game->cam->unkC = 0;
        game->cam->unk10 = 0;
        ddf_cam_to_char(game);
        ddf_char_put(game->charA, &obj->savedA);
        ddf_char_put(game->charB, &obj->savedB);
        game->cam->unk34 = obj->base;
        obj->focus->pos = obj->savedFocus;
        obj->state = 0x91;
        break;
    case 0x91:
        ((struct IrisWindow *)gUnk_03001014)->size = obj->iris >> 8;
        obj->iris -= 0x200;
        if (obj->iris >= 0)
            break;
        ddf_hblank_line();
        obj->state = 0x8C;
        break;
    case 0x96:
        if (--obj->timer > 0)
            break;
        game_set_chars_active((struct GameState *)game, 1);
        if (!ddf_char_idle(obj->focus))
            break;
        obj_update_scroll((struct TransObj *)obj, (u8 *)DDF_TEXT(0x11C9C8));
        obj->state++;
    case 0x97:
        if (obj_flush_anim(game->win) != 0)
            break;
        obj_release_and_flush(game->win, 1);
        obj->timer = 0;
        obj->state++;
    case 0x98:
        if (--obj->timer > 0)
            break;
        obj->state++;
    case 0x99:
        game_set_chars_active((struct GameState *)game, 0);
        if (game->unk1F24 == 0)
            write_var(0x1CDF, 1);
        if (game->win != 0)
            window_destroy(game->win, 3);
        game->win = 0;
        counter = game->counter;
        next = &game->next;
        if (counter != 0)
        {
            register struct DdfCounter *c asm("r4") = counter;
            void *digit;

            if ((digit = c->digit[0]) != 0)
                release_obj_131c(digit);
            if ((digit = c->digit[1]) != 0)
                release_obj_131c(digit);
            if ((digit = c->digit[2]) != 0)
                release_obj_131c(digit);
            heap_free_b(counter);
        }
        game->counter = 0;
        obj->sub->fn0C((u8 *)obj + obj->sub->offset8, 3);
        rec = heap_alloc2(0x18, 1, gHeapTagTransitionObjDec0, 0);
        obj_reset_e400(rec);
        ((struct TransRec *)rec)->table = (const struct ClassVt *)gTransitionClassDec0;
        ((struct TransRec *)rec)->unk14 = 0;
        *next = rec;
        return 1;
    }
    transition_scene_update((struct GameState *)game);
    return 1;
}

struct TransObj
{
    union
    {
        u16 half;
        s32 word;
    } unk00;
    s32 unk04;
    union
    {
        u16 half;
        s32 word;
    } unk08;
    s32 unk0C;
    s32 unk10;
    union
    {
        u16 half;
        s16 shalf;
        s32 word;
    } unk14;
    union
    {
        u16 half;
        s16 shalf;
        s32 word;
    } unk18;
    union
    {
        s16 half;
        u16 uhalf;
        s32 word;
    } unk1C;
    union
    {
        s16 half;
        u16 uhalf;
        s32 word;
    } unk20;
    union
    {
        u8 byte;
        s32 word;
        u8 bytes[4];
    } unk24;
    u8 filler28[0x30 - 0x28];
    const void *klass30;
    union
    {
        struct TransObj *child;
        struct SpriteObj *sprite;
        s32 word;
        struct
        {
            s16 kind;
            u16 unk36;
        } pair;
    } unk34;
    union
    {
        u16 half;
        s32 word;
    } unk38;
    union
    {
        u16 half;
        s32 word;
    } unk3C;
    struct Pos16 *unk40;
    u8 filler44[0x4C - 0x44];
    struct ScrollSub *unk4C;
};

extern const u8 gTransitionClassDf40[];
extern const u8 gTransitionClassDf80[];
extern const u8 gTransitionClassDfc0[];
extern const u8 gTransitionClassE000[];
extern const u8 gTransitionClassE040[];
extern const u8 gTransitionClassE080[];
extern const u8 gClassE400[];
extern const u8 gTransitionClassDea0[];
extern const u8 gTransitionClassDf00[];
extern const u8 gHeapTagObjInitBuf[];
extern const u8 gTransitionClassDee0[];

struct TransCamObj
{
    u8 filler0[0x30];
    s32 unk30;
};

struct TransRecC
{
    u32 state;
    const struct ClassVt *table;
    u32 unk08;
    s32 fade;
    s32 timer;
    void *aux;
};

extern const u8 gHeapTagTransitionAux[];
struct TransRecD
{
    u32 state;
    const struct ClassVt *table;
    void *effA;
    void *effD;
    s32 fade;
    s32 timer;
    u32 unk18;
};

struct TransObj1C
{
    u8 filler0[0x1C];
    u32 unk1C;
};

struct GameModeSigned
{
    s8 mode : 5;
};



struct TransGame
{
    u8 filler0[0x1C];
    u8 viewA[0x840 - 0x1C];
    u8 viewB[0x1898 - 0x840];
    struct TransChar *pool[0x100];
    struct TransChar *charA;
    struct TransChar *charB;
    u8 filler1CA0[0x1CA4 - 0x1CA0];
    void *effect;
    u8 filler1CA8[0x1CAC - 0x1CA8];
    void *newObj;
    struct TransObj1C *unk1CB0;
    struct TransCamObj *camObj;
    s32 camX;
    s32 camY;
    u8 filler1CC0[0x1CC4 - 0x1CC0];
    u16 flags;
    u8 filler1CC6[0x1F12 - 0x1CC6];
    s16 speed;
    u8 filler1F14[0x1F20 - 0x1F14];
    u8 state;
    u8 filler1F21[0x1F2C - 0x1F21];
    u16 unk1F2C;
};

struct SpriteBit12
{
    u8 filler0[0x12];
    u8 lo5 : 5;
    u8 bit5 : 1;
    u8 hi2 : 2;
};
extern vu16 gUnk_02000054; // shadow of REG_BLDY
extern vu16 gUnk_02000080;

#define BLDCNT_DARKEN_ALL   0xDF // darken BG0-3 and sprites
#define BLDY_BLACK          0x1F // as dark as it goes
#define DISPSTAT_HBLANK_IRQ 0x10
#define IRQ_HBLANK          0x02 // REG_IE, REG_IF
#define IRQ_SLOT_HBLANK     4    // set_irq_callback

extern const u8 gHeapTagTransitionObjDf60[];
extern const u8 gTransitionClassDf60[];

static inline void trans_reset_char(struct TransChar *o)
{
    o->sprite->unk0C = 0;
    ((struct SpriteBit12 *)o->sprite)->bit5 = 0;
    o->flags36 &= 0xFFFE;
    o->speedX = 0;
}

static inline void trans_track_view(struct TransChar *o, void *view)
{
    s32 vy = (s32)(view_coord(view, o->posX) << 16) >> 8;
    o->groundY = vy;
    if (o->posY > vy)
    {
        o->posY = vy;
        o->speedX = o->posX - o->prevX;
        o->vspd = vy - o->prevY;
        o->prevX = o->posX;
        o->prevY = vy;
    }
    else
    {
        obj_update_speed((struct TransObj *)o);
    }
}

static inline void trans_table_call(struct TransRec *rec)
{
    const struct ClassVt *t = rec->table;
    t->fn0C((u8 *)rec + t->thisOffset, 3);
}

/* First object of the given kind in the game's object pool, or 0. */
static inline struct TransChar *trans_find_kind(struct TransGame *game, u8 kind)
{
    s32 i;

    for (i = 0; i <= 0xFF; i++)
    {
        if (game->pool[i] != 0 && game->pool[i]->unk25 == kind)
            return game->pool[i];
    }
    return 0;
}

/* Constructor of transition D (see transition_states_transition_step_d): starts it at state 0
 * with its class table, clears the fade and timer, takes the first pool objects of kind 0xC and
 * 0xD as its two effects (effA, effD), sets up the scene effect's sprite pair and copies
 * unk1CB0->unk1C into the scene's unk1F2C. Returns the record. */
struct TransRecD *transition_states_obj_init_scan_pool(struct TransRecD *trans, struct TransGame *scene)
{
    trans->state = 0;
    trans->table = (const struct ClassVt *)gTransitionClassDee0;
    trans->fade = 0;
    trans->timer = 0;
    trans->unk18 = 0;
    trans->effA = trans_find_kind(scene, 0xC);
    trans->effD = trans_find_kind(scene, 0xD);
    effect_init_sprite_pair(scene->effect);
    scene->unk1F2C = scene->unk1CB0->unk1C;
    return trans;
}

static inline u32 trans_char_falling(struct TransChar *o)
{
    s32 y = o->posY;
    s32 limit = o->groundY;

    return y < limit;
}

static inline void trans_sync_cam(struct TransChar *o, struct TransGame *game)
{
    const struct TransClass *k = o->klass;

    k->fn1C((u8 *)o + k->thisOffset18, &game->camX);
}

/* One frame of a scene transition: 0-3 fall through (reset both characters, wait 45 frames,
 * wait until both have landed, run the effect, then start the closing animations), 4 waits 65
 * frames and turns on the HBlank iris window, 5 closes the iris, blacks the screen out and ends
 * the scene, starting the next one unless it was the last. Returns 0 once the last has ended. */
u32 transition_state_step(struct TransRec *trans, struct TransGame *scene)
{
    vu16 *reg;

    switch (trans->state)
    {
    case 0:
        scene->flags &= 0xFFF6;
        trans_reset_char(scene->charA);
        trans_reset_char(scene->charB);
        trans->timer = 45;
        trans->state++;
        /* fall through */
    case 1:
        if (--trans->timer > 0)
            goto move;
        trans->state++;
        /* fall through */
    case 2:
        if (trans_char_falling(scene->charA))
            goto move;
        if (trans_char_falling(scene->charB))
            goto move;
        trans->state++;
        /* fall through */
    case 3:
        if (effect_step_b(scene->effect) == 0)
            goto move;
        scene->charA->klass->fn14((u8 *)scene->charA + scene->charA->klass->thisOffset10, scene->viewA, scene->speed, &scene->camX, 0xC);
        scene->charB->klass->fn14((u8 *)scene->charB + scene->charB->klass->thisOffset10, scene->viewB, scene->speed, &scene->camX, 0xC);
        trans->objA->klass->fn14((u8 *)trans->objA + trans->objA->klass->thisOffset10, scene->viewA, scene->speed, &scene->camX, 0xC);
        trans->objB->klass->fn14((u8 *)trans->objB + trans->objB->klass->thisOffset10, scene->viewA, scene->speed, &scene->camX, 0xC);
        trans->timer = 65;
        trans->state++;
        goto move;
    case 4:
        trans->objA->klass->fn14((u8 *)trans->objA + trans->objA->klass->thisOffset10, scene->viewA, scene->speed, &scene->camX, 0);
        trans->objB->klass->fn14((u8 *)trans->objB + trans->objB->klass->thisOffset10, scene->viewA, scene->speed, &scene->camX, 0);
        if (--trans->timer > 0)
            goto move;
        reg = &gUnk_02000050;
        *reg = BLDCNT_DARKEN_ALL;
        reg += 2;
        *reg = BLDY_BLACK;
        trans->fade = 0;
        ((struct LineScroll *)gUnk_03001014)->x = 0;
        /* swap in the iris window's HBlank handler with interrupts off */
        REG_IME = 0;
        gUnk_02000004 &= ~DISPSTAT_HBLANK_IRQ;
        REG_IE &= ~IRQ_HBLANK;
        REG_IF |= IRQ_HBLANK;
        REG_IME = 1;
        set_irq_callback(IRQ_SLOT_HBLANK, (void *)hblank_iris_window);
        REG_IME = 0;
        gUnk_02000004 |= DISPSTAT_HBLANK_IRQ;
        REG_IE |= IRQ_HBLANK;
        REG_IF |= IRQ_HBLANK;
        REG_IME = 1;
        trans->state++;
        goto move;
    case 5:
        ((struct LineScroll *)gUnk_03001014)->x = trans->fade >> 8;
        trans->fade += 0x200;
        if (trans->fade <= 0x5000)
            goto move;
        gUnk_02000050 = BLDCNT_DARKEN_ALL;
        REG_BLDCNT = gUnk_02000050;
        gUnk_02000054 = BLDY_BLACK;
        reg = &REG_BLDY;
        *reg = gUnk_02000054;
        gUnk_02000080 = 0;
        scene_release_objects((struct GameState *)scene);
        slot_reset(0);
        scene->state++;
        if (scene->state > 5)
        {
            scene->state = 6;
            gUnk_02000054 = 0;
            trans_table_call(trans);
            return 0;
        }
        trans_table_call(trans);
        {
            void *obj = heap_alloc2(8, 1, gHeapTagTransitionObjDf60, 0);

            obj_reset_e400((struct TransObj *)obj);
            ((void **)obj)[1] = (void *)gTransitionClassDf60;
            scene->newObj = obj;
        }
        return 1;
    default:
        break;
    }

move:
    {
        s32 speed = scene->speed;

        obj_move_by_speed((struct TransObj *)scene->charA, speed);
    }
    {
        s32 speed = scene->speed;

        obj_move_by_speed((struct TransObj *)scene->charB, speed);
    }
    trans_track_view(scene->charA, scene->viewA);
    trans_track_view(scene->charB, scene->viewB);
    trans_sync_cam(scene->charA, scene);
    trans_sync_cam(scene->charB, scene);
    return 1;
}

static inline void trans_c_table_call(struct TransRecC *rec)
{
    const struct ClassVt *t = rec->table;

    t->fn0C((u8 *)rec + t->thisOffset, 3);
}

static inline void trans_place_cam_obj(struct TransGame *game)
{
    struct CamPos pos;
    s32 *p;

    pos = *(struct CamPos *)&game->charA->posX;
    p = &pos.x;
    p[0] -= game->camX;
    p[1] -= game->camY;
    obj_place_on_screen((struct Obj *)game->camObj, (struct CamXY *)p);
}

struct GameModeBytes
{
    u8 flags0;
    u8 flags1;
};

/* One frame of a scene transition, like transition_state_step but with a camera object that
 * slides in from the left (state 2) before the effect runs: 0-1 reset both characters and wait
 * 45 frames, 2 slides the camera object across the screen and then sets both characters' closing
 * sprites, 3 runs the effect and turns on the HBlank iris window, 4 closes the iris, 5 waits 60
 * frames, restores (or clears) the blend shadows and ends. Returns 0 once it has ended. */
u32 transition_step_c(struct TransRecC *trans, struct TransGame *scene)
{
    vu16 *reg;
    vu16 *shadow;
    u32 mode;
    u32 done;
    u8 keepBlend;

    switch (trans->state)
    {
    case 0:
        shadow = &scene->flags;
        scene->flags = *shadow & 0xFFF6;
        trans_reset_char(scene->charA);
        trans_reset_char(scene->charB);
        trans->timer = 45;
        trans->state++;
        /* fall through */
    case 1:
        if (--trans->timer > 0)
            goto move;
        trans->state++;
        /* fall through */
    case 2:
        {
            s32 camX = scene->camObj->unk30 + 4;

            obj_set_behavior_table((struct Obj *)scene->camObj, (void *)camX);
            trans_place_cam_obj(scene);
            if (camX <= 240)
                goto move;
        }
        if (scene->charA->unk25 == 0)
            obj_set_sprite_kind((struct TransObj *)scene->charA, 0xB);
        else
            obj_set_sprite_kind((struct TransObj *)scene->charA, 0xC);
        if (scene->charB->unk25 == 0)
            obj_set_sprite_kind((struct TransObj *)scene->charB, 0xB);
        else
            obj_set_sprite_kind((struct TransObj *)scene->charB, 0xC);
        mode = gGameMode[0] & 0x1F;
        if (mode == 1 || mode == 6)
            trans->aux = effect_create_sprites(heap_alloc2(0x10, 1, gHeapTagTransitionAux, 0));
        else
            effect_init_sprite_pair(scene->effect);
        trans->state++;
        goto move;
    case 3:
        mode = gGameMode[0] & 0x1F;
        if (mode == 1 || mode == 6)
            done = effect_step_c(trans->aux);
        else
            done = effect_step_b(scene->effect);
        if (done == 0)
            goto move;
        reg = &gUnk_02000050;
        *reg = BLDCNT_DARKEN_ALL;
        reg += 2;
        *reg = BLDY_BLACK;
        trans->fade = 0;
        ((struct LineScroll *)gUnk_03001014)->x = 0;
        /* swap in the iris window's HBlank handler with interrupts off */
        REG_IME = 0;
        gUnk_02000004 &= ~DISPSTAT_HBLANK_IRQ;
        REG_IE &= ~IRQ_HBLANK;
        REG_IF |= IRQ_HBLANK;
        REG_IME = 1;
        set_irq_callback(IRQ_SLOT_HBLANK, (void *)hblank_iris_window);
        REG_IME = 0;
        gUnk_02000004 |= DISPSTAT_HBLANK_IRQ;
        REG_IE |= IRQ_HBLANK;
        REG_IF |= IRQ_HBLANK;
        REG_IME = 1;
        trans->state++;
        goto move;
    case 4:
        ((struct LineScroll *)gUnk_03001014)->x = trans->fade >> 8;
        trans->fade += 0x400;
        if (trans->fade <= 0x5000)
            goto move;
        trans->timer = 60;
        trans->state++;
        /* fall through */
    case 5:
        if (--trans->timer > 0)
            goto move;
        keepBlend = ((struct GameModeBytes *)gGameMode)->flags1 & 0x80;
        if (keepBlend)
        {
            vu16 *blend = &gUnk_02000050;

            *blend = 0;
            blend += 2;
            *blend = 0;
        }
        else
        {
            /* black screen: set the shadows and copy them to BLDCNT/BLDY */
            shadow = &gUnk_02000050;
            *shadow = BLDCNT_DARKEN_ALL;
            reg = &REG_BLDCNT;
            *reg = *shadow;
            shadow += 2;
            *shadow = BLDY_BLACK;
            reg += 2;
            *reg = *shadow;
            gUnk_02000080 = keepBlend;
        }
        if (trans->aux != 0)
            obj_release_child_free_b(trans->aux, 3);
        trans_c_table_call(trans);
        return 0;
    }

move:
    {
        s32 speed = scene->speed;

        obj_move_by_speed((struct TransObj *)scene->charA, speed);
    }
    {
        s32 speed = scene->speed;

        obj_move_by_speed((struct TransObj *)scene->charB, speed);
    }
    trans_track_view(scene->charA, scene->viewA);
    trans_track_view(scene->charB, scene->viewB);
    trans_sync_cam(scene->charA, scene);
    trans_sync_cam(scene->charB, scene);
    return 1;
}

static inline void trans_d_table_call(struct TransRecD *rec)
{
    const struct ClassVt *t = rec->table;

    t->fn0C((u8 *)rec + t->thisOffset, 3);
}

/* One frame of a scene transition, like transition_state_step but with the record's own two
 * effects: 0-1 reset both characters and wait until both have landed, 2 waits 45 frames and sets
 * both characters' closing sprites, 3 runs the effect (effD in game modes up to 5, else effA) and
 * turns on the HBlank iris window, 4 closes the iris, 5 waits 60 frames, 6 turns the HBlank
 * handler off again, restores (or clears) the blend shadows and ends. Returns 0 once it has ended. */
u32 transition_states_transition_step_d(struct TransRecD *trans, struct TransGame *scene)
{
    vu16 *reg;
    u32 done;
    u8 keepBlend;

    switch (trans->state)
    {
    case 0:
        scene->flags &= 0xFFF6;
        trans_reset_char(scene->charA);
        trans_reset_char(scene->charB);
        trans->state++;
        /* fall through */
    case 1:
        if (trans_char_falling(scene->charA))
            goto move;
        if (trans_char_falling(scene->charB))
            goto move;
        trans->timer = 45;
        trans->state++;
        /* fall through */
    case 2:
        if (--trans->timer > 0)
            goto move;
        if (((struct TransGame *)gGamePtr)->charA->unk25 == 0)
            obj_set_sprite_kind((struct TransObj *)((struct TransGame *)gGamePtr)->charA, 0xD);
        else
            obj_set_sprite_kind((struct TransObj *)((struct TransGame *)gGamePtr)->charA, 0xE);
        if (((struct TransGame *)gGamePtr)->charB->unk25 == 0)
            obj_set_sprite_kind((struct TransObj *)((struct TransGame *)gGamePtr)->charB, 0xD);
        else
            obj_set_sprite_kind((struct TransObj *)((struct TransGame *)gGamePtr)->charB, 0xE);
        trans->state++;
        /* fall through */
    case 3:
        if (((struct GameModeSigned *)gGameMode)->mode <= 5)
            done = effect_step_d(trans->effD);
        else
            done = effect_step_a(trans->effA);
        if (done == 0)
            goto move;
        trans->fade = 0;
        ((struct LineScroll *)gUnk_03001014)->x = 0;
        /* swap in the iris window's HBlank handler with interrupts off */
        REG_IME = 0;
        gUnk_02000004 &= ~DISPSTAT_HBLANK_IRQ;
        REG_IE &= ~IRQ_HBLANK;
        REG_IF |= IRQ_HBLANK;
        REG_IME = 1;
        set_irq_callback(IRQ_SLOT_HBLANK, (void *)hblank_iris_window);
        REG_IME = 0;
        gUnk_02000004 |= DISPSTAT_HBLANK_IRQ;
        REG_IE |= IRQ_HBLANK;
        REG_IF |= IRQ_HBLANK;
        REG_IME = 1;
        trans->state++;
        /* fall through */
    case 4:
        ((struct LineScroll *)gUnk_03001014)->x = trans->fade >> 8;
        trans->fade += 0x400;
        if (trans->fade <= 0x5000)
            goto move;
        trans->timer = 60;
        trans->state++;
        /* fall through */
    case 5:
        if (--trans->timer > 0)
            goto move;
        trans->state++;
        /* fall through */
    case 6:
        /* remove the HBlank handler again */
        set_irq_callback(IRQ_SLOT_HBLANK, 0);
        REG_IME = 0;
        reg = &gUnk_02000004;
        *reg &= ~DISPSTAT_HBLANK_IRQ;
        REG_IE &= ~IRQ_HBLANK;
        REG_IF |= IRQ_HBLANK;
        REG_IME = 1;
        keepBlend = ((struct GameModeBytes *)gGameMode)->flags1 & 0x80;
        if (keepBlend)
        {
            vu16 *blend = &gUnk_02000050;

            *blend = 0;
            blend += 2;
            *blend = 0;
        }
        else
        {
            /* black screen: set the shadows and copy them to BLDCNT/BLDY */
            reg = &gUnk_02000050;
            *reg = BLDCNT_DARKEN_ALL;
            REG_BLDCNT = *reg;
            reg += 2;
            *reg = BLDY_BLACK;
            REG_BLDY = *reg;
            gUnk_02000080 = keepBlend;
        }
        trans_d_table_call(trans);
        return 0;
    }

move:
    {
        s32 speed = scene->speed;

        obj_move_by_speed((struct TransObj *)scene->charA, speed);
    }
    {
        s32 speed = scene->speed;

        obj_move_by_speed((struct TransObj *)scene->charB, speed);
    }
    trans_track_view(scene->charA, scene->viewA);
    trans_track_view(scene->charB, scene->viewB);
    trans_sync_cam(scene->charA, scene);
    trans_sync_cam(scene->charB, scene);
    return 1;
}

/* Releases the object's two child objects (unk08 and unk0C, when set), with its class at gTransitionClassDea0 until
 * the release is done and gClassE400 after; with flags bit 0 set, also frees the object itself. */
void transition_states_obj_destroy(struct TransObj *obj, u32 flags)
{
    obj->unk04 = (s32)gTransitionClassDea0;
    if (obj->unk08.word != 0)
    {
        obj_release_child_free((void *)obj->unk08.word, 3);
    }
    if (obj->unk0C != 0)
    {
        obj_release_child_free_c((void *)obj->unk0C, 3);
    }
    obj->unk04 = (s32)gClassE400;
    if (flags & 1)
    {
        heap_free_b(obj);
    }
}

/* Initialises a transition object: clears its fields and sets its class to gTransitionClassDea0.
   It then allocates a 0x34-byte sprite init buffer and stores the result of effect_init_sprites_b
   in unk0C when the game mode (low 5 bits of gGameMode) is 5 or lower, or of effect_init_sprites
   in unk08 otherwise. Returns obj. */
struct TransObj *obj_init_alloc(struct TransObj *obj)
{
    s32 mode;
    void *buf;

    obj->unk00.word = 0;
    obj->unk04 = (s32)gTransitionClassDea0;
    obj->unk10 = 0;
    obj->unk14.word = 0;
    obj->unk08.word = 0;
    obj->unk0C = 0;
    mode = ((s32)((u32)gGameMode[0] << 27)) >> 27;
    if (mode <= 5)
    {
        buf = heap_alloc2(0x34, 1, gHeapTagObjInitBuf, 0);
        obj->unk0C = effect_init_sprites_b(buf);
    }
    else
    {
        buf = heap_alloc2(0x34, 1, gHeapTagObjInitBuf, 0);
        obj->unk08.word = effect_init_sprites(buf);
    }
    return obj;
}

/* Draws the text `arg` for a scroll object at the sub-object's screen X (its X minus the camera X, scaled
   down by 256), on the row y = 0x50. */
void obj_update_scroll(struct TransObj *obj, u8 *arg)
{
    struct ScrollSub *sub = obj->unk4C;
    struct GameState *game = gGamePtr;
    s32 *camX = &game->camX;
    s32 subX = sub->unk04;
    s32 dx = (subX - *camX) >> 8;
    void *target = game->window;

    win_draw_text(target, arg, dx, 0x50, 1);
}

/* Returns 1 once the transition object's animation has finished (obj_flush_anim gives a nonzero
 * result for its class), 0 while it is still running. */
s32 obj_is_ready(struct TransObj *obj)
{
    if (obj_flush_anim((u8 *)obj->klass30) != 0)
    {
        return 1;
    }
    return 0;
}

/* Initialises a transition object (its fields cleared, unk04 set to the Df00 class) and points its
 * unk4C at the first object in the game's object pool (GameState.objects, 0x100 slots) whose kind
 * byte (unk25) is 0x13, or NULL when there is none. */
struct TransObj *obj_init_find_type13(struct TransObj *obj)
{
    struct GameState *game;
    u32 *poolSlot;
    s32 i;
    void *found;

    obj->unk00.word = 0;
    obj->unk04 = (s32)gTransitionClassDf00;
    obj->unk08.word = 0;
    obj->unk1C.word = 0;
    obj->klass30 = 0;
    obj->unk38.word = 0;
    game = gGamePtr;
    i = 0;
    poolSlot = (u32 *)game->objects;
    for (; i <= 0xFF; i++)
    {
        if (poolSlot[0] != 0 && ((u8 *)poolSlot[0])[0x25] == 0x13)
        {
            found = (void *)poolSlot[0];
            goto done;
        }
        poolSlot++;
    }
    found = 0;
done:
    obj->unk4C = found;
    return obj;
}

/* Clears a transition object's fields to their starting values: the class pointer is set to
 * gTransitionClassDf40 and unk10 to 0x7E00, the rest to zero. Returns the object. */
struct TransObj *obj_init_basic(struct TransObj *obj)
{
    obj->unk00.word = 0;
    obj->unk04 = (s32)gTransitionClassDf40;
    obj->unk08.word = 0;
    obj->unk0C = 0;
    obj->unk10 = 0x7E00;
    obj->unk14.word = 0;
    return obj;
}

/* Resets the object's class to gClassE400 and clears its first word. */
void obj_reset_e400(struct TransObj *obj)
{
    obj->unk04 = (s32)gClassE400;
    obj->unk00.word = 0;
}

/* Releases the object held in unk04 (the child), if there is one. Then frees obj itself when bit 0 of flags is set
   (the caller in code_081529C4 passes 3, so both go). */
void obj_release_child(struct TransObj *obj, u32 flags)
{
    if (obj->unk04 != 0)
    {
        release_obj_131c((void *)obj->unk04);
    }
    if (flags & 1)
    {
        heap_free_b(obj);
    }
}

/* Sets up a transition object's timer for 30 frames: the frame count goes in unk1C, unk14 gets the
 * integer square root (gMathRoutines) of 15 * frames shifted left 12, and the other fields are cleared. */
struct TransObj *obj_init_timer(struct TransObj *obj)
{
    s32 frames = 0x1E;
    s32 timer;

    obj->unk1C.word = frames;
    obj->unk0C = 0;
    obj->unk10 = 0x3C00;
    timer = ((s32 (*)(s32))gMathRoutines)(((frames << 4) - frames) << 12);
    obj->unk14.word = timer;
    obj->unk18.word = 0;
    obj->unk04 = 0;
    obj->unk00.half = 0;
    obj->unk08.half = 0;
    return obj;
}

/* Shows the object's value (unk1C) as three digits: the hundreds, tens and ones records (unk00,
   unk04, unk08) each load the glyph for their digit from klass30. */
void obj_update_digits(struct TransObj *obj)
{
    void *digitRec;
    s32 hundreds;
    s32 tens;
    s32 ones;

    digitRec = (void *)obj->unk00.word;
    hundreds = obj->unk1C.word / 0x64;
    obj_load_record(digitRec, hundreds + (s32)obj->klass30, 0, 0, 0);
    digitRec = (void *)obj->unk04;
    tens = (obj->unk1C.word / 0xA) % 0xA;
    obj_load_record(digitRec, tens + (s32)obj->klass30, 0, 0, 0);
    digitRec = (void *)obj->unk08.word;
    ones = obj->unk1C.word % 0xA;
    obj_load_record(digitRec, ones + (s32)obj->klass30, 0, 0, 0);
}

/* Clears the 32-bit word of the object's unk20 field (the half-word pair at 0x20). */
void obj_clear_field20(struct TransObj *obj)
{
    obj->unk20.word = 0;
}

/* Adds value to the counter (unk1C), never below 0, and redraws the digits. A change sets unk24 to 0x64
 * and unk20 to 1 for a drop or 2 for a rise. */
void obj_add_value(struct TransObj *obj, s16 value)
{
    if (obj->unk1C.word + value < 0)
    {
        obj->unk1C.word = 0;
    }
    else
    {
        obj->unk1C.word = obj->unk1C.word + value;
    }
    if (value < 0)
    {
        obj->unk24.word = 0x64;
        obj->unk20.word = 1;
    }
    else if (value > 0)
    {
        obj->unk24.word = 0x64;
        obj->unk20.word = 2;
    }
    obj_update_digits(obj);
}

/* Returns the object's counter (unk1C), the value obj_add_value and obj_set_value change. */
s32 obj_get_value(struct TransObj *obj)
{
    return obj->unk1C.half;
}

/* Sets the object's shown value (unk1C), with negative values shown as 0, then redraws its digits. */
void obj_set_value(struct TransObj *obj, s16 value)
{
    if (value < 0)
    {
        obj->unk1C.word = 0;
    }
    else
    {
        obj->unk1C.word = value;
    }
    obj_update_digits(obj);
}

/* Releases the three child objects the TransObj holds, and frees the TransObj itself when flags bit 0 is set. */
void obj_release_all(struct TransObj *obj, u32 flags)
{
    if (obj->unk00.word != 0)
    {
        release_obj_131c((void *)obj->unk00.word);
    }
    if (obj->unk04 != 0)
    {
        release_obj_131c((void *)obj->unk04);
    }
    if (obj->unk08.word != 0)
    {
        release_obj_131c((void *)obj->unk08.word);
    }
    if (flags & 1)
    {
        heap_free_b(obj);
    }
}

/* Advances a transition object one frame: accelerates its speed, moves it, and keeps it on the
 * ground height from view_coord. Modes 3 and 4 hand the frame to the object's class callbacks. */
s32 transition_states_obj_move_step(struct TransObj *obj, struct TileObj *view, u16 speed, u32 unused, u8 mode)
{
    const struct ObjClass *klass;
    s32 step;

    if (mode == 3)
    {
        goto call_fn34;
    }
    if (mode == 4)
    {
        goto call_fn3c;
    }
    obj_state_load_step((struct StateObj *)obj);
    obj_track_char_a((struct TrackObj *)obj);
    obj->unk14.half = obj->unk14.half + obj->unk1C.uhalf;
    step = (s16)speed;
    obj->unk18.half = step + obj->unk18.half;
    obj->unk04 += obj->unk14.shalf;
    obj->unk08.word += obj->unk18.shalf;
    if (obj->unk08.word > (s32)(view_coord(view, obj->unk04) << 16) >> 8)
    {
        obj->unk18.half = 0;
        obj->unk08.word = (s32)(view_coord(view, obj->unk04) << 16) >> 8;
    }
    goto done;

call_fn34:
    klass = obj->klass30;
    klass->fn34((u8 *)obj + klass->thisOffset30);
    goto done;

call_fn3c:
    klass = obj->klass30;
    klass->fn3C((u8 *)obj + klass->thisOffset38);

done:
    return 0;
}

/* Returns 1 when the object's byte at +0x24 is zero, otherwise 0. */
s32 obj_byte24_is_zero(struct TransObj *obj)
{
    return obj->unk24.byte == 0;
}

/* Sets up a timed transition: its start offset is the negated jumpSpeed of gGamePtr, it loads
 * record 2 into the object's sprite, and it runs for 10 frames in state 2. */
void obj_init_timed_state(struct TransObj *obj)
{
    obj->unk18.half = -gGamePtr->jumpSpeed;
    obj_load_record((void *)obj->unk00.word, 2, 0, 0, 0);
    obj->unk34.pair.unk36 = 0xA;
    obj->unk24.byte = 2;
}

/* Gives a transition object the Df80 class and resets it with the given flags (see obj_reset). */
void set_class_df80(struct TransObj *obj, u32 flags)
{
    obj->klass30 = gTransitionClassDf80;
    obj_reset(obj, flags);
}

/* Sets up a transition object from an init record at recAddr: the record gives its position and
 * flags, then it takes the Df80 class, the sprite kind and gets its sprite. */
struct TransObj *set_class_df80_ex(struct TransObj *obj, u32 recAddr, u16 kind)
{
    obj_init_from_record(obj, (struct InitRecord *)recAddr);
    obj->klass30 = gTransitionClassDf80;
    obj->unk34.pair.kind = kind;
    obj->unk34.pair.unk36 = 0;
    obj->unk38.half = 0;
    obj_create_sprite(obj, 0);
    return obj;
}

/* One frame of a transition object's motion: the x and y velocities (unk14, unk18) gain their
 * acceleration (unk1C, unk20), y also gains baseSpeed, then the positions move by the velocities.
 * y is kept at or below the view limit of ctx. Modes 3 and 4 pass the frame to the object's class. */
s32 transition_states_obj_move_step_b(struct TransObj *obj, struct TileObj *ctx, u16 baseSpeed, u32 unused, u8 mode)
{
    const struct ObjClass *klass;
    s32 step = baseSpeed;
    s32 viewLimit;

    if (mode == 3)
    {
        goto call_fn34;
    }
    if (mode == 4)
    {
        goto call_fn3c;
    }
    obj->unk14.half = obj->unk14.half + obj->unk1C.uhalf;
    step = (s16)step;
    step += obj->unk20.uhalf;
    obj->unk18.half = obj->unk18.half + step;
    obj->unk04 += obj->unk14.shalf;
    obj->unk08.word += obj->unk18.shalf;
    viewLimit = (s32)(view_coord(ctx, obj->unk04) << 16) >> 8;
    if (obj->unk08.word > viewLimit)
    {
        obj->unk08.word = (s32)(view_coord(ctx, obj->unk04) << 16) >> 8;
    }
    goto done;

call_fn34:
    klass = obj->klass30;
    klass->fn34((u8 *)obj + klass->thisOffset30);
    goto done;

call_fn3c:
    klass = obj->klass30;
    klass->fn3C((u8 *)obj + klass->thisOffset38);

done:
    return 0;
}

/* Gives the transition object the Dfc0 class (gTransitionClassDfc0), then resets it with arg. */
void set_class_dfc0(struct TransObj *obj, u32 arg)
{
    obj->klass30 = gTransitionClassDfc0;
    obj_reset(obj, arg);
}

/* Sets up a transition object from the init record at recAddr, gives it the Dfc0 class and the sprite
 * kind, then creates its sprite. Returns obj. */
struct TransObj *set_class_dfc0_ex(struct TransObj *obj, u32 recAddr, u16 kind)
{
    obj_init_from_record(obj, (struct InitRecord *)recAddr);
    obj->klass30 = gTransitionClassDfc0;
    obj->unk34.pair.kind = kind;
    obj_create_sprite(obj, 0);
    return obj;
}

/* Empty no-op: a callback slot that does nothing. */
void stub_nop_0815939C(void)
{
}

/* Runs the object's class hook for a mode: mode 3 calls the class's fn34 on its sub-object, mode 4 calls fn3C and
 * then sets the byte at +0x24 to 1. Other modes do nothing. Returns 0. */
s32 obj_dispatch_mode(struct TransObj *obj, u32 unused1, u32 unused2, u32 unused3, u8 mode)
{
    const struct ObjClass *klass;
    void *self;

    switch (mode)
    {
    case 3:
        klass = obj->klass30;
        self = (u8 *)obj + klass->thisOffset30;
        klass->fn34(self);
        break;
    case 4:
        klass = obj->klass30;
        self = (u8 *)obj + klass->thisOffset38;
        klass->fn3C(self);
        obj->unk24.byte = 1;
        break;
    }
    return 0;
}

/* Gives the transition object the E040 class, then resets it with flags. */
void set_class_e040(struct TransObj *obj, u32 flags)
{
    obj->klass30 = gTransitionClassE040;
    obj_reset(obj, flags);
}

/* Sets up a transition object as class E040 with the given kind (the record is arg): inits it
 * from the record, sets the class and kind, and creates its sprite. Returns obj. */
struct TransObj *set_class_e040_ex(struct TransObj *obj, u32 arg, u16 kind)
{
    obj_init_from_record(obj, (struct InitRecord *)arg);
    obj->klass30 = gTransitionClassE040;
    obj->unk34.pair.kind = kind;
    obj_create_sprite(obj, 0);
    return obj;
}

/* Puts a transition object in class gTransitionClassE000, then resets it from animation record `record`. */
void set_class_e000(struct TransObj *obj, u32 record)
{
    obj->klass30 = gTransitionClassE000;
    obj_reset(obj, record);
}

/* Initialises a transition object from animation record `arg` in class gTransitionClassE000 with sprite
   `kind`, copies its position (unk04, unk08) into unk38/unk3C, then creates its sprite. */
struct TransObj *set_class_e000_ex(struct TransObj *obj, u32 arg, u16 kind)
{
    obj_init_from_record(obj, (struct InitRecord *)arg);
    obj->klass30 = gTransitionClassE000;
    obj->unk34.pair.kind = kind;
    {
        u32 x = obj->unk04;
        s32 y = obj->unk08.word;
        obj->unk38.word = x;
        obj->unk3C.word = y;
    }
    obj_create_sprite(obj, 0);
    return obj;
}

/* Places the object's sprite on screen: positions the object relative to the camera, then sets the sprite's
 * x from the object's 8.8 x position and its y from the scroll value in gUnk_03001014, both minus the camera. */
void obj_sync_sprite_scroll(struct TransObj *obj, struct CamPos *cam)
{
    struct SpriteObj *sprite;

    sprite_set_pos_rel_cam(obj, cam);
    sprite = obj->unk34.sprite;
    if (sprite != 0)
    {
        s32 camX = cam->x;

        sprite->x = (obj->unk04 - camX) >> 8;
        sprite = obj->unk34.sprite;
        {
            s32 camY = cam->y;

            sprite->attr1 = (((s32)*(s16 *)gUnk_03001014 << 8) - camY) >> 8;
        }
    }
}

void set_class_e080(struct TransObj *obj, u32 flags)
{
    // Sets the object's class to gTransitionClassE080, then resets it (flags bit 0 also frees it).
    obj->klass30 = gTransitionClassE080;
    obj_reset(obj, flags);
}

/* Runs a transition object's mode. Mode 3 calls its class's fn34 on itself and sets unk24 to 1; mode 4 releases
   its sprite; mode 0xC sets unk24 to 2. Any other mode acts on the unk24 state: 1 sets unk08 from the view
   coordinate of unk04, 2 switches the sprite to kind 0x3C with sprite mode 1. Always returns 0. */
s32 obj_mode_update(struct TransObj *obj, struct TileObj *ctx, u16 speed, u32 unused, u8 mode)
{
    const struct ObjClass *klass;
    struct SpriteObj *sprite;

    switch (mode)
    {
    case 3:
        klass = obj->klass30;
        klass->fn34((u8 *)obj + klass->thisOffset30);
        obj->unk24.byte = 1;
        break;
    case 4:
        obj_release_sprite(obj);
        break;
    case 0xc:
        obj->unk24.byte = 2;
        break;
    default:
        switch (obj->unk24.byte)
        {
        case 0:
            break;
        case 1:
            obj->unk08.word = (s32)(view_coord(ctx, obj->unk04) << 16) >> 8;
            break;
        case 2:
            obj_set_sprite_kind(obj, 0x3c);
            sprite = obj_get_sprite(obj);
            ((struct Bits12Field *)&sprite->unk12)->mode = 1;
            break;
        }
    }
    return 0;
}

extern const u8 gTransitionClassE0c0[];
extern const u8 gClassE100[];
extern const u8 gClassE140[];
extern const u8 gClassE180[];
extern const u8 gClassE1c0[];
extern const u8 gClassE200[];
extern const u8 gClassE240[];
extern const u8 gClassE300[];
extern const u8 gClassE340[];
extern const u8 gClassE380[];


/* Gives the transition object the E0C0 class, then resets it (obj_reset; arg is its flags). */
void set_class_e0c0(struct TransObj *obj, u32 flags)
{
    obj->klass30 = gTransitionClassE0c0;
    obj_reset(obj, flags);
}

/* Initialises a transition object from its init record, sets its class to gTransitionClassE0c0,
 * stores kind in its sprite pair and creates the sprite. Returns obj. */
struct TransObj *set_class_e0c0_ex(struct TransObj *obj, u32 record, u16 kind)
{
    obj_init_from_record(obj, (struct InitRecord *)record);
    obj->klass30 = gTransitionClassE0c0;
    obj->unk34.pair.kind = kind;
    obj_create_sprite(obj, 0);
    return obj;
}

/* Places the object and its sprite at the camera-relative position: the sprite's x and y are the object's x and y minus the camera, in 8.8 fixed point (>> 8). */
void transition_states_obj_sync_sprite_pos(struct TransObj *obj, struct CamPos *cam)
{
    struct SpriteObj *sprite;

    sprite_set_pos_rel_cam(obj, cam);
    sprite = obj->unk34.sprite;
    if (sprite != 0)
    {
        s32 camX = cam->x;

        sprite->x = (obj->unk04 - camX) >> 8;
        sprite = obj->unk34.sprite;
        {
            s32 camY = cam->y;

            sprite->attr1 = (obj->unk08.word - camY) >> 8;
        }
    }
}

/* Switches a transition object to the E100 class: sets its class, frees the child object it owns
   (if any) and resets the object with flags. */
void set_class_e100(struct TransObj *obj, u32 flags)
{
    obj->klass30 = gClassE100;
    if (obj->unk34.child != 0)
    {
        release_obj_131c((struct ObjNode *)obj->unk34.child);
        obj->unk34.child = 0;
    }
    obj_reset(obj, flags);
}

/* Transition phase update: in phase 1 the object checks the two characters (gGamePtr->charA
 * and charB). A character the object is still left of gets state 6; once the object is
 * left of both it moves on to phase 2. Returns 1 in phase 2 (done), else 0. */
s32 obj_phase_update(struct TransObj *obj)
{
    struct TransObj *hero;
    s32 count;

    s32 state = obj->unk24.byte;

    if (state == 1)
    {
        goto phase_one;
    }
    if (state <= 1)
    {
        goto ret_zero;
    }
    if (state == 2)
    {
        goto ret_one;
    }
    goto ret_zero;

phase_one:
    count = 0;
    hero = (struct TransObj *)gGamePtr->charA;
    if (obj->unk04 - hero->unk04 < 0)
    {
        count = 1;
        hero->unk24.byte = 6;
    }
    hero = (struct TransObj *)gGamePtr->charB;
    if (obj->unk04 - hero->unk04 < 0)
    {
        count += 1;
        hero->unk24.byte = 6;
    }
    if (count > 1)
    {
        obj->unk24.byte = 2;
    }
    goto ret_zero;

ret_one:
    return 1;

ret_zero:
    return 0;
}

/* Gives the transition object the E140 class (gClassE140), then resets it with arg. */
void set_class_e140(struct TransObj *obj, u32 arg)
{
    obj->klass30 = gClassE140;
    obj_reset(obj, arg);
}

/* Initialises obj from record, gives it the class-E140 behaviour table with the given kind, sets its +0x24 flag byte to 1, and returns obj. */
struct TransObj *set_class_e140_ex(struct TransObj *obj, u32 arg, u16 kind)
{
    obj_init_from_record(obj, (struct InitRecord *)arg);
    obj->klass30 = gClassE140;
    obj->unk34.pair.kind = kind;
    obj->unk24.byte = 1;
    return obj;
}

/* Scrolls the object left by its speed (unk34.pair.kind, 8.8 fixed point like unk04). Once it is more than
 * 0x2000 (32 px) behind the scroll position, it is moved on by a random 0x200-0x3FF px so it comes round
 * again. Always returns 0. */
s32 obj_scroll_recycle(struct TransObj *obj, u32 unused1, u32 unused2, s32 *scrollX)
{
    s32 speed = obj->unk34.pair.kind;

    obj->unk04 -= speed;
    if (obj->unk04 - *scrollX < -0x2000)
    {
        obj->unk04 += ((mt19937_next() & 0x1FF) + 0x200) << 8;
    }
    return 0;
}

/* Creates the object's sprite, sized 0x140 x 0x140 when byte 2 of unk24 is 1, sets unk08 to 0xA000, then
 * calls the class's fn34 on the sub-object at the class's thisOffset30. */
void transition_states_obj_setup_sprites(struct TransObj *obj)
{
    const struct ObjClass *klass;
    void *sub;

    obj_create_sprite(obj, 0);
    if (obj->unk24.bytes[2] == 1)
    {
        obj_get_sprite(obj)->unk4 = 0x140;
        obj_get_sprite(obj)->unk6 = 0x140;
    }
    obj->unk08.word = 0xA000;
    klass = obj->klass30;
    sub = (u8 *)obj + klass->thisOffset30;
    klass->fn34(sub);
}

/* Gives the transition object the E300 class (gClassE300) and resets it with flags arg
 * (obj_reset). set_class_e300_ex is the variant that also takes a record. */
void set_class_e300(struct TransObj *obj, u32 arg)
{
    obj->klass30 = gClassE300;
    obj_reset(obj, arg);
}

/* Initialises a transition object from its record and sets it to class E300 with the given kind. It clears
 * the child/kind pair and unk38, and adds a random 0x200..0x3FF (in 8.8 fixed point) to unk04 so each
 * object starts at its own offset. */
struct TransObj *set_class_e300_ex(struct TransObj *obj, u32 recAddr, u16 kind)
{
    obj_init_from_record(obj, (struct InitRecord *)recAddr);
    obj->klass30 = gClassE300;
    obj->unk3C.half = kind;
    obj->unk34.pair.kind = 0;
    obj->unk38.half = 0;
    obj->unk04 += ((mt19937_next() & 0x1FF) + 0x200) << 8;
    return obj;
}

/* Placeholder method for a transition class that has nothing to do: always returns 0. */
s32 stub_return_zero_08159764(void)
{
    return 0;
}

/* Gives a transition object the E340 class and resets it with the given flags (see obj_reset). */
void set_class_e340(struct TransObj *obj, u32 flags)
{
    obj->klass30 = gClassE340;
    obj_reset(obj, flags);
}

/* Initializes obj from the record at recAddr, sets its class to gClassE340 and stores kind in its pair.
   Returns obj. */
struct TransObj *obj_set_class_e340_val(struct TransObj *obj, u32 recAddr, u16 kind)
{
    obj_init_from_record(obj, (struct InitRecord *)recAddr);
    obj->klass30 = gClassE340;
    obj->unk34.pair.kind = kind;
    return obj;
}

/* Switches obj to the gClassE380 class, has its child (if it has one) run its mode-3 handler (fn0C),
 * then resets obj with arg. */
void set_class_e380(struct TransObj *obj, u32 arg)
{
    struct TransObj *child;
    const struct ClassVt *vt;

    obj->klass30 = gClassE380;
    child = obj->unk34.child;
    if (child != 0)
    {
        vt = child->klass30;
        vt->fn0C((u8 *)child + vt->thisOffset, 3);
    }
    obj_reset(obj, arg);
}

/* Positions the transition object's sprite relative to the camera. */
void obj_prepare_a(struct TransObj *obj, struct CamPos *cam)
{
    sprite_set_pos_rel_cam(obj, cam);
}

/* Puts a transition object in class gClassE180, then resets it from animation record `record`. */
void set_class_e180(struct TransObj *obj, u32 record)
{
    obj->klass30 = gClassE180;
    obj_reset(obj, record);
}

/* Initialises a transition object from its init record, sets its class to gClassE180, stores kind in its
 * sprite pair and clears the byte at unk24. Returns obj. */
struct TransObj *set_class_e180_ex(struct TransObj *obj, u32 record, u16 kind)
{
    obj_init_from_record(obj, (struct InitRecord *)record);
    obj->klass30 = gClassE180;
    obj->unk34.pair.kind = kind;
    obj->unk24.byte = 0;
    return obj;
}

/* Positions a transition object's sprite relative to the camera (sprite_set_pos_rel_cam). */
void transition_states_obj_prepare_b(struct TransObj *obj, void *cam)
{
    sprite_set_pos_rel_cam(obj, cam);
}

/* Gives a transition object the E1C0 class and resets it with the given flags (see obj_reset). */
void set_class_e1c0(struct TransObj *obj, u32 flags)
{
    obj->klass30 = gClassE1c0;
    obj_reset(obj, flags);
}

/* Initialises a transition object from its init record (obj_init_from_record), sets its class to
 * gClassE1c0 and its kind, clears unk24 and creates its sprite. Returns obj. */
struct TransObj *set_class_e1c0_ex(struct TransObj *obj, u32 arg, u16 kind)
{
    obj_init_from_record(obj, (struct InitRecord *)arg);
    obj->klass30 = gClassE1c0;
    obj->unk34.pair.kind = kind;
    obj->unk24.byte = 0;
    obj_create_sprite(obj, 0);
    return obj;
}

/* Enters state 4 of a TransObj: its sprite (if any) goes to kind 1 with frame word 0, then the
 * 30-frame countdown (unk34 pair's unk36) is set and the state byte is written as 4. */
void obj_enter_state4(struct TransObj *obj)
{
    if (obj_get_sprite(obj) != 0)
    {
        obj_set_sprite_kind(obj, 1);
        obj_get_sprite(obj)->unk0C = 0;
    }
    obj->unk34.pair.unk36 = 0x1E;
    obj->unk24.byte = 4;
}

/* Gives the transition object the E200 class (gClassE200) and resets it with flags arg
 * (obj_reset). Same as set_class_e300 for the E200 class. */
void obj_setup_e200(struct TransObj *obj, u32 arg)
{
    obj->klass30 = gClassE200;
    obj_reset(obj, arg);
}

/* Sets up a transition object from its record, gives it the E200 class and the
 * sprite kind, and creates its sprite. Returns obj. */
struct TransObj *obj_create_e200(struct TransObj *obj, u32 arg, u16 kind)
{
    obj_init_from_record(obj, (struct InitRecord *)arg);
    obj->klass30 = gClassE200;
    obj->unk34.pair.kind = kind;
    obj->unk34.pair.unk36 = 0;
    obj->unk38.half = 0;
    obj->unk24.byte = 2;
    obj_create_sprite(obj, 0);
    return obj;
}

/* Starts a fall: sets unk18 to 0xC8, sets unk20 to -speed (the object drops at that speed), clears unk38
   and the sprite's unk0C, then sets the state byte (unk24) to 4. */
void obj_start_fall(struct TransObj *obj, s32 speed)
{
    obj->unk18.half = 0xC8;
    obj->unk20.half = -speed;
    obj->unk38.half = 0;
    obj_get_sprite(obj)->unk0C = 0;
    obj->unk24.byte = 4;
}

/* Enters transition state 2: if the object has a sprite, it switches to sprite kind 1 and resets that
   sprite's frame; then it sets the 30-frame countdown (unk34 pair's unk36) and the state byte to 2. */
void obj_enter_state2(struct TransObj *obj)
{
    if (obj_get_sprite(obj) != 0)
    {
        obj_set_sprite_kind(obj, 1);
        obj_get_sprite(obj)->unk0C = 0;
    }
    obj->unk34.pair.unk36 = 0x1E;
    obj->unk24.byte = 2;
}

/* Gives the transition object the E240 class, then resets it (obj_reset; flags is its flags). */
void obj_setup_e240(struct TransObj *obj, u32 flags)
{
    obj->klass30 = gClassE240;
    obj_reset(obj, flags);
}

/* Sets up a transition object of class E240 from the record at recAddr, with the given kind and a sprite. Byte
 * 0x26 is set at random (true for 4 in 10 rolls). */
struct TransObj *obj_create_e240_random(struct TransObj *obj, u32 recAddr, u16 kind)
{
    obj_init_from_record(obj, (struct InitRecord *)recAddr);
    obj->klass30 = gClassE240;
    obj->unk34.pair.kind = kind;
    obj->unk34.pair.unk36 = 0;
    obj->unk38.half = 0;
    obj->unk24.bytes[2] = (u32)rand_below(0xA, mt19937_next()) > 5;
    obj_create_sprite(obj, 0);
    return obj;
}

/* Sets obj's two position pairs from src: first goes to unk04 and unk0C, second to unk08 and unk10.
   Then clears the half-words at 0x14 and 0x18 and the byte at 0x24. */
void obj_init_from_pair_a(struct TransObj *obj, struct ObjPair *src)
{
    s32 second = src->second;
    s32 first = src->first;

    obj->unk04 = first;
    obj->unk08.word = second;
    obj->unk0C = first;
    obj->unk10 = second;
    obj->unk14.half = 0;
    obj->unk18.half = 0;
    obj->unk24.byte = 0;
}

/* Places obj relative to the camera, then copies the sprite's x and y into the position block at
 * obj->unk40 when it has one. */
void obj_update_sub_pos_e280(struct TransObj *obj, struct CamPos *cam)
{
    sprite_set_pos_rel_cam(obj, cam);
    if (obj->unk40 != 0)
    {
        obj->unk40->x = obj_get_sprite(obj)->x;
        obj->unk40->y = obj_get_sprite(obj)->attr1;
    }
}

struct CamPos;

struct ObjBit5
{
    u8 lo5 : 5;
    u8 bit5 : 1;
    u8 hi2 : 2;
};

struct SceneObj
{
    struct ObjCore *core;
    s32 unk04;
    s32 unk08;
    s32 unk0C;
    s32 unk10;
    s16 unk14;
    u8 filler16[2];
    s16 unk18;
    u8 filler1A[2];
    u16 unk1C;
    u8 filler1E[6];
    u8 unk24;
    u8 unk25;
    u8 unk26;
    u8 filler27;
    u8 unk28;
    u8 unk29;
    u8 filler2A[6];
    const void *unk30;      /* class table (gClassE280, gClassE2c0, ...): picks the object's behaviour */
    u16 unk34;
    u16 unk36;
    u32 unk38;
    struct SceneObj *unk3C;
    struct SubObj *unk40;   /* sub-sprite object from create_obj_de4, released on reset */
    s32 unk44;
};

struct Pair
{
    s32 unk00;
    s32 unk04;
};

struct ClassObj
{
    u8 filler0[4];
    const void *unk04;
    s32 unk08;
    u8 filler0C[8];
    s32 unk14;
    const void *unk18;
};
extern const u8 gSceneDisplayClass[];

struct SceneVt
{
    u8 filler0[0x10];
    s16 unk10;
    u8 filler12[2];
    s32 (*unk14)(void *, void *);
};

struct NewObj
{
    u8 filler0[4];
    const struct SceneVt *unk04;
};

struct LineTables
{
    u32 unk0;
    u16 unk4[0xE4];    /* per scanline: REG_WIN0H */
    u16 unk1CC[0xE4];  /* per scanline: backdrop colour (BG palette entry 0) */
};

extern const u8 gClassE280[];
extern const u8 gClassE2c0[];
extern const u8 gClassE3c0[];

/* Creates the object's sprite, then sets the sprite's u16 fields at +0x04 and +0x06 to 0xC0. */
void obj_create_sprite_c0(struct SceneObj *obj)
{
    struct Sprite *sprite;
    u16 value;

    obj_create_sprite((struct TransObj *)obj, 0);
    sprite = (struct Sprite *)obj_get_sprite((struct TransObj *)obj);
    value = 0xC0;
    sprite->unk04 = value;
    sprite = (struct Sprite *)obj_get_sprite((struct TransObj *)obj);
    sprite->scale = value;
}

/* Resets a scene object to the gClassE280 class: drops its sub-sprite (if it has one), then runs the common obj_reset with flags. */
void obj_reset_e280(struct SceneObj *obj, u32 flags)
{
    obj->unk30 = gClassE280;
    if (obj->unk40 != 0)
    {
        release_obj_131c((struct ObjNode *)obj->unk40);
        obj->unk40 = 0;
    }
    obj_reset((struct TransObj *)obj, flags);
}

/* Sets up a scene object of class gClassE280 from its record and kind, gives it a sub-sprite (bank 4,
   index 0x5008) loaded with record 0x1B, and sets bit 5 of that sub-sprite's flags (unk12). */
struct SceneObj *obj_create_e280(struct SceneObj *obj, void *record, u16 kind)
{
    struct SubObj *sub;
    u32 flags;

    obj_init_from_record((struct TransObj *)obj, record);
    obj->unk30 = gClassE280;
    obj->unk34 = kind;
    obj->unk24 = 0;
    obj->unk36 = 0;
    obj->unk40 = 0;
    obj->unk3C = 0;
    obj_create_sprite_c0(obj);
    obj->unk40 = (struct SubObj *)create_obj_de4(4, 0x5008, 0, -1, -1, -1, -1);
    obj_load_record((struct RecObj *)obj->unk40, 0x1B, -1, (void (*)(void *, s32))0, 0);
    sprite_update_cd0((struct ObjNode *)obj->unk40);
    sub = obj->unk40;
    flags = sub->unk12;
    flags = flags | 0x20;
    sub->unk12 = flags;
    return obj;
}

/* Sets up a scene object from a pair: both its unk04 and unk0C get the first value, unk08 and unk10 the second, and its unk14, unk18 and unk24 counters are cleared. */
void obj_init_from_pair_b(struct SceneObj *obj, struct Pair *pair)
{
    s32 second = pair->unk04;
    s32 first = pair->unk00;
    obj->unk04 = first;
    obj->unk08 = second;
    obj->unk0C = first;
    obj->unk10 = second;
    obj->unk14 = 0;
    obj->unk18 = 0;
    obj->unk24 = 0;
}

/* Places the object's sprite relative to the camera, then copies the sprite's x and y into the
   object's sub-object (unk40), so the sub-object follows the sprite on screen. */
void obj_update_sub_pos_e2c0(struct SceneObj *obj, struct CamPos *cam)
{
    struct Sprite *sprite;

    sprite_set_pos_rel_cam((struct TransObj *)obj, cam);
    if (obj->unk40 != 0)
    {
        sprite = (struct Sprite *)obj_get_sprite((struct TransObj *)obj);
        obj->unk40->unk00 = sprite->x;
        sprite = (struct Sprite *)obj_get_sprite((struct TransObj *)obj);
        obj->unk40->unk02 = sprite->y;
    }
}

/* Resets a scene object to the e2c0 class: sets its class, releases the sprite it holds (unk40) if any, then runs
   obj_reset with the caller's flags (bit 0 frees the object). */
void obj_reset_e2c0(struct SceneObj *obj, u32 flags)
{
    obj->unk30 = gClassE2c0;
    if (obj->unk40 != 0)
    {
        release_obj_131c((struct ObjNode *)obj->unk40);
        obj->unk40 = 0;
    }
    obj_reset((struct TransObj *)obj, flags);
}

/* Initialises a scene object from its record, sets its class and kind, creates its sprite (bank 4, 0x5008) with
   animation 0x1B, and sets bit 0x20 in the sprite's flags. */
struct SceneObj *obj_create_e2c0(struct SceneObj *obj, void *record, u16 kind)
{
    struct SubObj *sprite;
    u32 spriteFlags;

    obj_init_from_record((struct TransObj *)obj, record);
    obj->unk30 = gClassE2c0;
    obj->unk34 = kind;
    obj->unk24 = 0;
    obj->unk36 = 0;
    obj->unk38 = 0;
    obj->unk40 = 0;
    obj->unk3C = 0;
    obj_create_sprite((struct TransObj *)obj, 0);
    obj->unk40 = (struct SubObj *)create_obj_de4(4, 0x5008, 0, -1, -1, -1, -1);
    obj_load_record((struct RecObj *)obj->unk40, 0x1B, -1, (void (*)(void *, s32))0, 0);
    sprite_update_cd0((struct ObjNode *)obj->unk40);
    sprite = obj->unk40;
    spriteFlags = sprite->unk12;
    spriteFlags = spriteFlags | 0x20;
    sprite->unk12 = spriteFlags;
    return obj;
}

/* Sets the object's sprite kind to 0xD, or to 0xE when its unk25 flag byte is nonzero. */
void obj_set_mode_flag25_de(struct SceneObj *obj)
{
    if (obj->unk25 == 0)
    {
        obj_set_sprite_kind((struct TransObj *)obj, 0xD);
    }
    else
    {
        obj_set_sprite_kind((struct TransObj *)obj, 0xE);
    }
}

/* Sets the object's sprite kind to 0xB, or to 0xC when its unk25 flag byte is nonzero. */
void obj_set_mode_flag25_bc(struct SceneObj *obj)
{
    if (obj->unk25 == 0)
    {
        obj_set_sprite_kind((struct TransObj *)obj, 0xB);
    }
    else
    {
        obj_set_sprite_kind((struct TransObj *)obj, 0xC);
    }
}

/* Places the object's sprite relative to the camera, unless bit 11 of unk36 is set: then the object
 * keeps its position (see obj_set_flag36_bit11). */
void obj_update_pos_e3c0(struct SceneObj *obj, struct CamPos *cam)
{
    if ((obj->unk36 & 0x800) == 0)
    {
        sprite_set_pos_rel_cam((struct TransObj *)obj, cam);
    }
}

/* Turns the object's bit 11 of unk36 on or off. That bit keeps the object from being placed relative to
 * the camera (obj_update_pos_e3c0 skips it): a nonzero enable clears the bit, zero sets it. */
void obj_set_flag36_bit11(struct SceneObj *obj, u32 enable)
{
    if (enable != 0)
    {
        obj->unk36 &= 0xF7FF;
    }
    else
    {
        obj->unk36 |= 0x800;
    }
}

/* Returns 1 while the object's position (unk08) is still below its limit (unk44), 0 once it has reached it. */
s32 obj_pos_less_than_limit(struct SceneObj *obj)
{
    if (obj->unk08 < obj->unk44)
    {
        return 1;
    }
    return 0;
}

/* Copies a pair into a scene object: unk04 and unk0C get the pair's first value, unk08 and unk10 its second.
   The same as obj_init_from_pair_b without clearing the counters. */
void obj_copy_pair(struct SceneObj *obj, struct Pair *pair)
{
    s32 second = pair->unk04;
    s32 first = pair->unk00;
    obj->unk04 = first;
    obj->unk08 = second;
    obj->unk0C = first;
    obj->unk10 = second;
}

/* Clears the object's state flags: core->unk0C, bit 5 of core->unk12, bit 0 of unk36, and unk14. */
void obj_clear_state_flags(struct SceneObj *obj)
{
    obj->core->unk0C = 0;
    ((struct ObjBit5 *)&obj->core->unk12)->bit5 = 0;
    obj->unk36 &= 0xFFFE;
    obj->unk14 = 0;
}

// Zeroes the s16 field at 0x14 of a scene object (its meaning is still unknown, so it keeps the unk name).
void obj_clear_offset_14(struct SceneObj *obj)
{
    obj->unk14 = 0;
}

/* Sets a character object's X offset from the scene state's base value (gSceneStateTable, row
   gGamePtr->sceneState). When the object's flag at 0x25 is set, the offset is 100 units less
   (the character is shifted to the other side of the base). The state is set to 2. */
void obj_set_char_offset(struct SceneObj *obj)
{
    s32 offset;

    if (obj->unk25 == 0)
    {
        offset = gSceneStateTable_083CCAC0[gGamePtr->sceneState].unk1C;
    }
    else
    {
        offset = gSceneStateTable_083CCAC0[gGamePtr->sceneState].unk1C - 0x64;
    }
    obj->unk14 = offset;
    obj->unk24 = 2;
}

/* Starts the object in state 9 at view tile pos: its view coordinate (unk44, and the limit unk08)
 * is set from pos, without the step bookkeeping of obj_update_view_pos. */
void obj_init_value_9(struct SceneObj *obj, struct TileObj *pos)
{
    s32 view = (s32)(view_coord(pos, obj->unk04) << 16) >> 8;
    obj->unk44 = view;
    obj->unk08 = view;
    obj->unk24 = 9;
}

/* Converts view tile `pos` to the object's view coordinate (unk44). When that is above the stored
 * limit (unk08), it moves the limit there and records the step (speed in unk14/unk18, previous
 * position in unk0C/unk10); otherwise it only updates the speed. */
void obj_update_view_pos(struct SceneObj *obj, struct TileObj *pos)
{
    s32 view = (s32)(view_coord(pos, obj->unk04) << 16) >> 8;

    obj->unk44 = view;
    if (obj->unk08 > view)
    {
        obj->unk08 = view;
        obj->unk14 = obj->unk04 - obj->unk0C;
        obj->unk18 = view - obj->unk10;
        obj->unk0C = obj->unk04;
        obj->unk10 = view;
    }
    else
    {
        obj_update_speed((struct TransObj *)obj);
    }
}

/* Moves the object by its speed; `extraY` is added to its Y movement. `unused` is ignored. */
void obj_step_by_speed(struct SceneObj *obj, u32 unused, s32 extraY)
{
    obj_move_by_speed((struct TransObj *)obj, extraY);
}

/* Caps obj->unk08 at limit; when it is cut down, also zeroes obj->unk18. */
void obj_clamp_value_8(struct SceneObj *obj, s32 limit)
{
    if (obj->unk08 > limit)
    {
        obj->unk08 = limit;
        obj->unk18 = 0;
    }
}

/* Teardown when the object leaves the e3c0 class: switches it to gClassE3c0, releases its child sprite and
 * tears the child down through the child's class vtable (mode 3), then resets the object. */
void obj_teardown_e3c0(struct SceneObj *obj, u32 arg)
{
    struct SceneObj *child;
    const struct ClassVt *vt;

    obj->unk30 = gClassE3c0;
    if (obj->unk3C != 0)
    {
        obj_release_sprite((struct TransObj *)obj->unk3C);
        child = obj->unk3C;
        if (child != 0)
        {
            vt = child->unk30;
            ((void (*)(void *, s32))vt->fn0C)((u8 *)child + vt->thisOffset, 3);
        }
    }
    obj_reset((struct TransObj *)obj, arg);
}

/* Sets up an object of the e3c0 class from its record, stores flags, clears its state and creates its
 * sprite (sprite 0). Returns obj. */
struct SceneObj *obj_create_e3c0(struct SceneObj *obj, void *record, u16 flags)
{
    obj_init_from_record((struct TransObj *)obj, record);
    obj->unk30 = gClassE3c0;
    obj->unk24 = 0;
    obj->unk34 = 0;
    obj->unk36 = flags;
    *(u16 *)&obj->unk40 = 0;
    obj->unk3C = 0;
    obj->unk44 = 0;
    obj_create_sprite((struct TransObj *)obj, 0);
    return obj;
}

/* Counts down the cooldown of the sound set by game_set_1f28; when it runs out, clears the sound id. */
void game_countdown_1f2a(struct GameState *game)
{
    s32 remaining;

    remaining = game->cooldownFrames - 1;
    game->cooldownFrames = remaining;
    if ((s16)remaining < 0)
    {
        game->cooldownSound = 0;
    }
}

/* Plays sound `sound` (set_slot_value) and starts its 90-frame cooldown, unless it is already the
   sound that is cooling down. Hitting a hero with a field object calls this with sound 0x46. */
void game_set_1f28(struct GameState *game, s32 sound)
{
    if (game->cooldownSound != sound)
    {
        game->cooldownSound = sound;
        game->cooldownFrames = 0x5A;
        set_slot_value(sound, -1);
    }
}

void set_win_blend_shadow(void *unused, s32 mode)
{
    /* Sets up the window and blend shadows for a shadow effect. With mode != 0, turns on BG2 and WIN0 in the
       DISPCNT shadow (0x02000000), and writes the WININ/WINOUT shadows (gUnk_02000048). Otherwise turns BG2
       off and writes mode into the BLDCNT and BLDALPHA shadows (gUnk_02000050). */
    if (mode != 0)
    {
        register vu16 *p asm("r1");

        *(vu16 *)0x02000000 |= 0x400;
        *(vu16 *)0x02000000 |= 0x2000;
        p = (vu16 *)gUnk_02000048;
        *p = 0x3F;
        p++;
        *p = 0x1F;
        p += 3;
        *p = 0x3F44;
        p++;
        *p = 0x1008;
        p -= 9;
        *p = 0;
        p += 2;
        *p = 0xA0;
    }
    else
    {
        vu16 *p;

        *(vu16 *)0x02000000 &= 0xFBFF;
        p = &gUnk_02000050;
        *p = mode;
        p += 2;
        *p = mode;
    }
}

/* Stores the transition scene object (value) in the game's transition slot. */
void store_at_1cac(struct GameState *game, void *value)
{
    game->unk1CAC = value;
}

/*
 * Returns the first object in the game's object pool (GameState.objects, 0x100 entries, empty ones are
 * null) whose kind byte (unk25) is `kind` and whose sub byte (unk26) is `sub`. Returns 0 if none is.
 */
struct SceneObj *pool_find_kind2(struct GameState *game, s32 kind, s32 sub)
{
    s32 i = 0;
    void **entry = game->objects;
    struct SceneObj *obj;

    do
    {
        obj = entry[0];
        if (obj != 0 && obj->unk25 == kind && obj->unk26 == sub) return obj;
        obj = entry[1];
        if (obj != 0 && obj->unk25 == kind && obj->unk26 == sub) return obj;
        obj = entry[2];
        if (obj != 0 && obj->unk25 == kind && obj->unk26 == sub) return obj;
        obj = entry[3];
        if (obj != 0 && obj->unk25 == kind && obj->unk26 == sub) return obj;
        entry += 4;
        i += 4;
    } while (i <= 0xFF);
    return 0;
}

/* Returns the first object in the game's pool (256 slots at objects) whose kind (unk25) is kind, or 0. */
struct SceneObj *sub_08159F18(struct GameState *game, s32 kind)
{
    s32 i = 0;
    void **slot = game->objects;
    struct SceneObj *obj;

    for (; i <= 0xFF; i++)
    {
        obj = slot[0];
        if (obj != 0 && obj->unk25 == kind) return obj;
        slot++;
    }
    return 0;
}

/* Creates an object from record in the first free slot of the game's object pool (objects, 0x100
   entries), stores it there and returns it. */
void *sub_08159F78(struct GameState *game, void *record)
{
    s32 i;
    s32 slot;

    for (i = 0; i < 0x100; i++)
    {
        if (game->objects[i] == 0)
        {
            slot = i;
            goto found;
        }
    }
    slot = -1;
found:
    return game->objects[slot] = obj_create(game, record);
}

/* Returns the index of the first empty entry in the game's object pool (GameState.objects,
   0x100 entries), or -1 if the pool is full. */
s32 pool_first_free_slot(struct GameState *game)
{
    void **entry;
    s32 slot;

    slot = 0;
    entry = game->objects;
    for (; slot <= 0xFF; slot++)
    {
        if (entry[0] == 0)
            return slot;
        entry++;
    }
    return -1;
}

/* Puts the transition scene's camera object on screen: the lead character's position minus the
   camera scroll (GameState.camX/camY), placed by obj_place_on_screen. Same as the
   trans_place_cam_obj helper in code_081581B8. */
void sub_0815A054(struct GameState *game)
{
    struct Pair pos;
    s32 *p;
    pos = *(struct Pair *)&game->charA->x;
    p = &pos.unk00;
    p[0] -= game->camX;
    p[1] -= game->camY;
    obj_place_on_screen((struct Obj *)game->camTarget, (struct CamXY *)p);
}

/* Runs the transition object's check (vtable slot unk14, given the object's data at unk10). When it
   returns 0 the transition has finished, and the scene is torn down with mode 3. */
void transition_end_check(struct GameState *game)
{
    struct NewObj *transition = game->unk1CAC;
    const struct SceneVt *vtable = transition->unk04;
    s32 done = vtable->unk14((u8 *)transition + vtable->unk10, game);

    if (done == 0 && game != 0)
    {
        scene_teardown((struct SceneState *)game, 3);
    }
}

/* HBlank interrupt of the water scene, run once per scanline: BG2's horizontal scroll is cleared,
   its vertical scroll is set from the line (0x80 - line), and the window's horizontal edges come
   from the line table. Unless flag 4 of the game's unk1CC4 is set, the backdrop colour (palette
   entry 0) also comes from the line table. */
void irq_hblank_line(void)
{
    u16 scanline = REG_VCOUNT;
    REG_BG2HOFS = 0;
    REG_BG2VOFS = 0x80 - scanline;
    REG_WIN0H = ((struct LineTables *)gUnk_03001014)->unk4[scanline];
    if ((gGamePtr->flags & 4) == 0)
    {
        *(vu16 *)BG_PLTT = ((struct LineTables *)gUnk_03001014)->unk1CC[scanline];
    }
}

/* IRQ handler (slot 2): sets WIN0H from the scanline buffer's first entry, DMAs the game's
   tilemap buffers to VRAM (the third one only when flag 4 of unk1CC4 is set), then marks all
   palettes dirty in the palette shadow. */
void irq_copy_tilemaps(void)
{
    *(u16 *)0x04000040 = *(u16 *)(gUnk_03001014 + 4);
    dma3_copy_tilemap((struct TileObj *)((u8 *)gGamePtr + 0x1C));
    dma3_copy_tilemap((struct TileObj *)((u8 *)gGamePtr + 0x840));
    if ((gGamePtr->flags & 4) != 0)
    {
        dma3_copy_tilemap((struct TileObj *)((u8 *)gGamePtr + 0x1064));
    }
    gSys.bgPalDirty |= 0x7FFF;
}

/* Inserts obj into the task list with the given kind, then gives it the scene display class (gSceneDisplayClass). Returns obj. */
struct ClassObj *obj_set_class_de90(struct ClassObj *obj, u8 kind, u8 *data)
{
    task_insert((struct ListNode *)obj, kind, data);
    obj->unk18 = gSceneDisplayClass;
    return obj;
}

/* Empty placeholder with no arguments. Nothing runs here, so it is safe to call from any hook slot. */
void stub_nop_0815a1b8(void)
{
}

/* Empty placeholder callback: does nothing. */
void stub_nop_0815a1bc(void)
{
}

/* Destructor for a ClassObj: sets its class to gClassE400, then frees the object when flags bit 0 is set. */
void obj_free_ddec0(struct ClassObj *obj, u32 flags)
{
    obj->unk04 = gClassE400;
    if ((flags & 1) != 0)
    {
        heap_free_b(obj);
    }
}

/* Resets the transition object, points it at the class table gTransitionClassDec0 and clears
 * its counter unk14. Returns the object. */
struct ClassObj *obj_set_class_dec0(struct ClassObj *obj)
{
    obj_reset_e400((struct TransObj *)obj);
    obj->unk04 = gTransitionClassDec0;
    obj->unk14 = 0;
    return obj;
}

/* Empty placeholder callback: does nothing. */
void stub_nop_0815a1fc(void)
{
}

/* Releases a class object: resets its class table (unk04) to gClassE400, and frees the object itself
 * when flags bit 0 is set. */
void obj_free_ddee0(struct ClassObj *obj, u32 flags)
{
    obj->unk04 = gClassE400;
    if ((flags & 1) != 0)
    {
        heap_free_b(obj);
    }
}

/* Empty placeholder method: does nothing. */
void stub_nop_0815a220(void)
{
}

/* Resets the object's class to gClassE400. flags bit 0 also frees the object. */
void obj_free_ddf00(struct ClassObj *obj, u32 flags)
{
    obj->unk04 = gClassE400;
    if ((flags & 1) != 0)
    {
        heap_free_b(obj);
    }
}

/* Empty placeholder callback: does nothing. */
void stub_nop_0815a244(void)
{
}

/* Resets the object's class to gClassE400. When flags bit 0 is set, also frees the object. */
void obj_free_ddf20(struct ClassObj *obj, u32 flags)
{
    obj->unk04 = gClassE400;
    if ((flags & 1) != 0)
    {
        heap_free_b(obj);
    }
}

/* Resets the transition object, points it at the class table gTransitionClassDf20 and clears
 * its field unk08. Returns the object. */
struct ClassObj *obj_set_class_df20(struct ClassObj *obj)
{
    obj_reset_e400((struct TransObj *)obj);
    obj->unk04 = gTransitionClassDf20;
    obj->unk08 = 0;
    return obj;
}

/* Empty placeholder callback: does nothing. */
void stub_nop_0815a284(void)
{
}

/* Destructor for a ClassObj: sets its class to gClassE400, then frees the object when flags bit 0 is set. */
void obj_free_ddf40(struct ClassObj *obj, u32 flags)
{
    obj->unk04 = gClassE400;
    if ((flags & 1) != 0)
    {
        heap_free_b(obj);
    }
}

/* Empty callback: a slot in a handler table that does nothing (same as stub_nop_080514BE). */
void stub_nop_0815a2a8(void)
{
}

/* Resets the object's class to gClassE400. When free_flag bit 0 is set, also frees the object. */
void obj_free_ddf60(struct ClassObj *obj, u32 free_flag)
{
    obj->unk04 = gClassE400;
    if ((free_flag & 1) != 0)
    {
        heap_free_b(obj);
    }
}

/* Initializes a transition object: resets it, then tags it with the transition class (gTransitionClassDf60). */
struct ClassObj *obj_init_class_df60(struct ClassObj *obj)
{
    obj_reset_e400((struct TransObj *)obj);
    obj->unk04 = gTransitionClassDf60;
    return obj;
}
