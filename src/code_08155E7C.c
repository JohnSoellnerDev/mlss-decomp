#include "global.h"
#include "struct/obj_pos.h"
#include "struct/game_state.h"
#include "structs.h"
#include "transition.h"
#include "minigame/jump_rope.h"
#include "scene/obj_blocks.h"
#include "scene/transition_scene.h"
#include "scene/transition_states.h"
#include "system/agb_main.h"
#include "text/text_window.h"
#include "struct/sys.h"

extern struct Sys gSys;

extern struct GameState *gGamePtr;
extern u16 gUnk_02000048[]; // WININ shadow (WIN0H/WIN0V at -8/-4, BLDCNT/BLDALPHA at +8)
extern vu16 gUnk_02000050; /* shadow of REG_BLDCNT */
extern u16 gUnk_0200000C;
extern const u8 gHeapTagTransitionSprite[];
extern const u8 gHeapTagTransitionRec[];
extern const u8 gTransitionClassDf20[];
struct GameState;
s32 transition_scene_update(struct GameState *game);
struct Obj;
void obj_build_iris_rows(struct Obj *obj, s32 *offset);
struct GameState;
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

#include "transition.h"

extern u8 gGameMode[];
extern struct GameState *gGamePtr;
extern u8 *gUnk_03001014;
extern u8 gText[];
extern vu16 gUnk_02000050; /* shadow of REG_BLDCNT */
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
struct TileObj;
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

#include "ram_routines.h"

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

struct DdfCamBits
{
    u8 filler0[0x2C];
    u16 lo2 : 2;
    u16 bit2 : 1;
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

/* Releases the counter's three digit records. */
static inline void ddf_counter_release(struct DdfCounter *c)
{
    void **digit = c->digit;
    s32 i;

    for (i = 0; i < 3; i++, digit++)
    {
        if (*digit != 0)
            release_obj_131c(*digit);
    }
}

/* Releases the counter's digits, and frees the counter itself when flags bit 0 is set
   (inlined copy of obj_release_all). */
static inline void ddf_counter_delete(struct DdfCounter *c, u32 flags)
{
    s32 i;

    for (i = 0; i < 3; i++)
    {
        if (c->digit[i] != 0)
            release_obj_131c(c->digit[i]);
    }
    if (flags & 1)
        heap_free_b(c);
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
