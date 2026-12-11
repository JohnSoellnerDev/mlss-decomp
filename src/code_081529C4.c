#include "global.h"

void obj_clear_offset_14(void *obj);
void obj_set_char_offset(void *obj);
void cam_update(void *obj, u32 mode);
void obj_set_sprite_kind(void *obj, u32 kind);
void obj_place_on_screen(void *obj, s32 *pos);
void obj_release_all(void *obj, u32 mode);
void obj_release_child(void *obj, u32 mode);
void obj_release_two_children(void *obj, u32 mode);
void window_destroy(void *win, u32 flags);
void obj_free_tile_bufs(void *obj);
void set_slot_value(u32 id, s32 value);
s32 view_coord(void *ctx, s32 pos);
void obj_set_vy_if_free(void *obj, s32 vy);
void *heap_alloc2(u32 size, u32 a, const void *table, u32 c);
void *obj_create_e3c0(void *obj, void *record, u32 zero);
void *obj_init_e380(void *obj, void *record, u32 zero);
void *set_class_e300_ex(void *obj, void *record, u32 zero);
void transition_states_obj_setup_sprites(void *obj);
void *obj_create_e2c0(void *obj, void *record, u32 zero);
void *obj_create_e280(void *obj, void *record, u32 zero);
void *obj_create_e240_random(void *obj, void *record, u32 zero);
void *obj_create_e200(void *obj, void *record, u32 zero);
void *set_class_e1c0_ex(void *obj, void *record, u32 zero);
void *set_class_e180_ex(void *obj, void *record, u32 zero);
void *set_class_e140_ex(void *obj, void *record, u32 zero);
void *obj_init_e100(void *obj, void *record, u32 zero);
void *set_class_e0c0_ex(void *obj, void *record, u32 zero);
void *obj_init_e080(void *obj, void *record, u32 zero);
void *set_class_e040_ex(void *obj, void *record, u32 zero);
void *set_class_e000_ex(void *obj, void *record, u32 zero);
void *set_class_dfc0_ex(void *obj, void *record, u32 zero);
void *set_class_df80_ex(void *obj, void *record, u32 zero);

struct CharObj
{
    u8 filler0[4];
    s32 x;
    s32 y;
    u8 filler0C[0x14 - 0xC];
    u16 unk14;
    u8 filler16[0x30 - 0x16];
    struct ChildTable *table;
    u8 filler34[0x36 - 0x34];
    u16 flags; /* CHAR_FLAG_* */
};

struct CamTarget
{
    u8 filler0[0xC];
    s32 ofsX;
};

struct GameState
{
    u8 filler0[0x1C];
    u8 tileBufs[3][0x824]; /* each freed with obj_free_tile_bufs */
    s32 bg1OffsetX; /* layer offsets added to the camera scroll, 24.8 fixed point */
    s32 bg1OffsetY;
    s32 bg3OffsetX;
    s32 bg3OffsetY;
    void *objects[0x100]; /* struct ReleaseObj: the scene's objects, NULL where free */
    struct CharObj *charA;
    struct CharObj *charB;
    void *unk1CA0;
    void *unk1CA4;
    void *window;
    u8 filler1CAC[0x1CB0 - 0x1CAC];
    void *mainObj;
    struct CamTarget *camTarget;
    s32 camX;
    s32 camY;
    u8 filler1CC0[0x1CC4 - 0x1CC0];
    u16 flags;
    u8 filler1CC6[0x1CC8 - 0x1CC6];
    s16 waveAmp; /* heat-wave strength, 0 = off */
    u8 filler1CCA[0x1F12 - 0x1CCA];
    s16 speed; /* passed to every object's update */
    u8 filler1F14[0x1F1C - 0x1F14];
    u16 jumpSpeed;
    u8 filler1F1E[0x1F20 - 0x1F1E];
    u8 sceneState;
};

/* Per-scanline horizontal scroll of the heat-wave effect (gUnk_03001014). */
struct WaveRows
{
    s16 start; /* first wavy scanline */
    u8 filler2[0x394 - 2];
    s16 rows[0xE4];
    u16 phase;
};

struct ListHead
{
    u8 filler0[0x3C];
    u32 head3C;
};

struct SceneStateRow
{
    u8 filler0[0x18];
    u16 unk18;
    u8 unk1A;
    u8 filler1B[5];
};

/* a position in 24.8 fixed point */
struct Vec2
{
    s32 x;
    s32 y;
};

struct ModeTable
{
    u8 filler0[0x30];
    s16 off30;
    u8 filler32[0x34 - 0x32];
    void (*fn34)(void *);
    s16 off38;
    u8 filler3A[0x3C - 0x3A];
    void (*fn3C)(void *);
};

struct SpriteBits1F
{
    u8 filler0[0x1F];
    u8 lo2 : 2;
    u8 b2 : 2;
    u8 b4 : 2;
    u8 hi2 : 2;
};

struct ObjRecord
{
    u8 filler0[0xC];
    u8 kind;
};

struct CreateTable
{
    u8 filler0[0x10];
    s16 off10;
    u8 filler12[0x14 - 0x12];
    void (*fn14)(void *obj, u32 a, u32 b, u32 c, u32 d);
};

struct CreateObj
{
    u8 filler0[0x30];
    struct CreateTable *table;
};

extern const u8 gHeapTagObjKind0[];
extern const u8 gHeapTagObjKind1[];
extern const u8 gHeapTagObjKind2[];
extern const u8 gHeapTagObjKind4[];
extern const u8 gHeapTagObjKind5[];
extern const u8 gHeapTagObjKind6[];
extern const u8 gHeapTagObjKind7[];
extern const u8 gHeapTagObjKind8[];
extern const u8 gHeapTagObjKind9[];
extern const u8 gHeapTagObjE140[];
extern const u8 gHeapTagObjE100[];
extern const u8 gHeapTagObjE0c0[];
extern const u8 gHeapTagObjE080[];
extern const u8 gHeapTagObjE040[];
extern const u8 gHeapTagObjE000[];
extern const u8 gHeapTagObjDfc0[];
extern const u8 gHeapTagObjDf80[];

struct StepSub
{
    u8 filler0[0x12];
    u8 lo5 : 5;
    u8 bit5 : 1;
    u8 hi2 : 2;
};

/* A field object that drops when a hero comes near and lands on the ground
   (obj_mode_step). Positions are 24.8 fixed point; the u16 speeds are read as s16. */
struct DropObj
{
    u8 filler0[4];
    s32 x;
    s32 y;
    u8 filler0C[0x14 - 0x0C];
    u16 vx;
    u8 filler16[0x18 - 0x16];
    u16 vy;
    u8 filler1A[0x1C - 0x1A];
    u16 accelX;
    u8 filler1E[0x20 - 0x1E];
    u16 accelY;
    u8 filler22[0x24 - 0x22];
    u8 state; /* DROP_STATE_* */
    u8 filler25[0x2D - 0x25];
    u8 landedBits; /* goes into the sprite's three 2-bit fields at 0x1F on landing */
    u8 filler2E[0x30 - 0x2E];
    struct ModeTable *table;
    u8 filler34[0x36 - 0x34];
    u16 timer;
    s32 groundY; /* ground height under x, refreshed every frame */
    u8 filler3C[0x40 - 0x3C];
    struct StepSub *sub;
};

enum
{
    DROP_STATE_IDLE,    /* not armed */
    DROP_STATE_ARMED,   /* waits for hero A to come within 0x82 px */
    DROP_STATE_SHAKING, /* shakes for 15 frames, then falls */
    DROP_STATE_LANDED,  /* landed: 20 frames before it settles */
    DROP_STATE_DONE,
};

struct HalfBit0
{
    u16 b0 : 1;
    u16 rest : 15;
};

/* A hero of the scene (gGamePtr->charA / charB) as its message handler sees it. */
struct HeroSprite
{
    u8 filler0[0xC];
    u16 rotation; /* high byte: angle 0-255 */
    u8 filler0E[0x12 - 0x0E];
    u8 low : 5;
    u8 bit5 : 1; /* hidden */
    u8 high : 2;
};

struct HeroObj
{
    struct HeroSprite *baseSprite;
    s32 x;
    s32 y;
    u8 filler0C[0x14 - 0x0C];
    u16 unk14;
    u8 filler16[0x18 - 0x16];
    u16 vy;
    u8 filler1A[0x1C - 0x1A];
    u16 unk1C;
    u8 filler1E[0x20 - 0x1E];
    u16 unk20;
    u8 filler22[0x24 - 0x22];
    u8 state;
    u8 heroId; /* 0 or 1: picks the hurt sprite kind */
    u8 filler26[0x30 - 0x26];
    struct ModeTable *table;
    u8 filler34[0x36 - 0x34];
    u16 flags; /* CHAR_FLAG_* */
    u16 hurtTimer;
    u8 filler3A[0x3C - 0x3A];
    void *child; /* an object with a class table at 0x30 */
    u8 filler40[0x42 - 0x40];
    u8 savedSpriteByte21;
    u8 filler43;
    s32 floorY;
};

struct SysKeys2A
{
    u8 filler0[0x2A];
    u16 keys;
};

/* The class table of a hero's child object as obj_tick_state calls it. */
struct ChildTable
{
    u8 filler0[8];
    s16 off8;
    u8 filler0A[0xC - 0xA];
    void (*release)(void *obj, u32 mode);
    s16 off10;
    u8 filler12[0x14 - 0x12];
    u32 (*update)(void *obj, void *ctx, s16 speed, u32 arg3, u32 msg);
    s16 off18;
    u8 filler1A[0x1C - 0x1A];
    void (*idle)(void *obj, u32 arg3);
};

struct ChildObj
{
    u8 filler0[0x30];
    struct ChildTable *table;
};

#define CHAR_FLAG_HURT 1
#define CHAR_FLAG_JUMP_HELD 0x100 /* the jump key is down: a hero on the ground jumps */

#define KEY_A 1
#define KEY_B 2

/* HeroObj.state values that obj_tick_state switches on */
enum HeroState
{
    HERO_STATE_GROUND = 2, /* on the floor: follows the slope, waits for a jump */
    HERO_STATE_AIR = 3,    /* jumping or falling until it reaches the floor */
    HERO_STATE_SLOPE = 4,  /* landed on a slope too steep to stand on: slides */
};

/* A C++ (GCC 2) vtable: entry 1 is the destructor; off8 is the `this` adjustment it needs. */
struct ReleaseTable
{
    u8 filler0[8];
    s16 off8;
    u8 filler0A[0xC - 0xA];
    void (*release)(void *obj, u32 mode); /* mode 3: destroy and free */
};

struct ReleaseObj
{
    u8 filler0[0x30];
    struct ReleaseTable *table; /* vtable */
};

/* An object that bobs in place until hero A comes near, then walks at it (obj_behavior_e220).
   Positions are 24.8 fixed point, the u16 speeds are read as s16. */
struct BobObj
{
    u8 filler0[4];
    s32 x;
    s32 y;
    u8 filler0C[0x14 - 0x0C];
    u16 vx;
    u8 filler16[2];
    u16 vy;
    u8 filler1A[2];
    u16 accelX;
    u8 filler1E[2];
    u16 accelY; /* added to the frame's gravity */
    u8 filler22[2];
    u8 state;
    u8 filler25;
    u8 unk26; /* 1: starts once hero A is less than 180 px left of it, else once it is past it */
    u8 filler27[0x2E - 0x27];
    u8 unk2E; /* bit 0 clear: gone */
    u8 filler2F;
    struct ModeTable *table;
    u8 filler34[2];
    u16 timer;
    u16 bobPhase; /* index into gCosineTable for the up-and-down bob */
};

struct BobSprite
{
    u8 filler0[0xC];
    u16 offsetY;
    u8 filler0E[0x11 - 0x0E];
    u8 lo6 : 6;
    u8 bit6 : 1;
    u8 bit7 : 1;
};

struct SpriteFlags11
{
    u8 filler0[0x11];
    u8 flags11; /* 0x40: flipped */
};

u32 obj_point_in_iris(void *iris, s32 *a, s32 *b);
void obj_enter_state2(void *obj);
void obj_start_fall(void *obj, s32 speed);

extern const struct SceneStateRow gSceneStateTable_083CCAC0[];
extern struct GameState *gGamePtr;

void *obj_get_sprite(void *obj);
void obj_add_value(void *obj, s32 value);
u32 obj_tick_state(struct HeroObj *obj, void *ctx, s16 speed, u32 arg3);

// Destroys and frees everything the scene holds: its 256 objects (through each one's virtual
// destructor), the main object, the objects at 0x1CA0/0x1CA4, the window, and the three tile buffers.
// Mode 3 asks each destructor to free the memory as well.
void scene_release_objects(struct GameState *state)
{
    s32 i;
    struct ReleaseObj *obj;
    struct ReleaseTable *vtable;

    for (i = 0; i < 0x100; i++)
    {
        obj = state->objects[i];
        if (obj != 0)
        {
            vtable = obj->table;
            vtable->release((u8 *)obj + vtable->off8, 3);
        }
        state->objects[i] = 0;
    }
    if (state->mainObj != 0)
    {
        obj_release_all(state->mainObj, 3);
        state->mainObj = 0;
    }
    if (state->unk1CA0 != 0)
    {
        obj_release_child(state->unk1CA0, 3);
        state->unk1CA0 = 0;
    }
    if (state->unk1CA4 != 0)
    {
        obj_release_two_children(state->unk1CA4, 3);
        state->unk1CA4 = 0;
    }
    if (state->window != 0)
    {
        window_destroy(state->window, 3);
        state->window = 0;
    }
    obj_free_tile_bufs(state->tileBufs[0]);
    obj_free_tile_bufs(state->tileBufs[1]);
    obj_free_tile_bufs(state->tileBufs[2]);
}

/* One of the scene's objects as transition_scene_update drives it. */
struct SceneObj
{
    u8 filler0[4];
    s32 x;
    u8 filler08[0x25 - 0x08];
    u8 kind; /* ObjRecord.kind */
    u8 unk26;
    u8 filler27[0x2E - 0x27];
    u8 flags2E; /* bit 0: near the screen */
    u8 filler2F;
    struct ChildTable *table;
    s16 unk34;
};

void game_countdown_1f2a(struct GameState *game);
void game_set_1f28(struct GameState *game, s32 value);
u32 mt19937_next(void);
void obj_update_view_pos(void *obj, void *pos);
u32 hitboxes_overlap(void *a, void *b);
s32 obj_get_value(void *obj);
void obj_clear_field20(void *obj);
void obj_set_value_steps(void *obj, s32 value);
void obj_shake_or_countdown(void *obj);
void game_update_camera(struct GameState *game);
void game_clamp_camera(struct GameState *game);

u32 transition_scene_update(struct GameState *game)
{
    s32 result;
    struct Vec2 cam;
    s32 i;
    s32 j;

    result = 0;
    game_countdown_1f2a(game);
    cam = *(struct Vec2 *)&game->camX;
    if (!(game->flags & 0x10))
    {
        s32 dx = game->charA->x - game->charB->x;

        if (dx > 0)
        {
            if ((dx >> 8) > 0)
                game->charB->unk14 += mt19937_next() % 3;
        }
        else if (dx < 0)
        {
            if ((-dx >> 8) > 0)
                game->charB->unk14 -= mt19937_next() % 3;
        }
    }
    game_clamp_camera(game);
    {
        struct CharObj **hero = &game->charA;

        if ((*hero)->table->update((u8 *)*hero + (*hero)->table->off10, game->tileBufs[0], game->speed, (u32)&game->camX, 0))
            result = 3;
        game_update_camera(game);
        obj_update_view_pos(*hero, game->tileBufs[0]);
    }
    {
        struct CharObj **hero = &game->charB;

        if ((*hero)->table->update((u8 *)*hero + (*hero)->table->off10, game->tileBufs[1], game->speed, (u32)&game->camX, 0))
            result = 3;
        obj_update_view_pos(*hero, game->tileBufs[1]);
    }

    for (i = 2; i < 0x100; i++)
    {
        struct SceneObj *obj = game->objects[i];
        s32 visible;
        u8 *flags;

        if (obj == NULL)
            continue;
        if (obj->x >= game->camX - 0x2000 && obj->x <= game->camX + 0x11000)
            visible = 1;
        else
            visible = 0;
        if (visible)
        {
            union { u8 v; } __attribute__((packed)) cur;
            u8 bit;
            register u32 one asm("r0");
            s32 on;

            cur.v = obj->flags2E;
            bit = 1;
            one = 1;
            on = (u8)one & cur.v;
            flags = &obj->flags2E;
            if (!on)
            {
                *flags = bit | *flags;
                obj->table->update((u8 *)obj + obj->table->off10, 0, 0, (u32)&game->camX, 3);
            }
        }
        else
        {
            s32 on = obj->flags2E & 1;

            flags = &obj->flags2E;
            if (on)
            {
                *flags &= 0xFE;
                obj->table->update((u8 *)obj + obj->table->off10, 0, 0, (u32)&game->camX, 4);
            }
        }

        switch (obj->kind)
        {
        case 2:
            if (*flags & 1)
                obj->table->update((u8 *)obj + obj->table->off10, game->tileBufs[0], game->speed, (u32)&game->camX, 0);
            break;
        case 4:
            if (obj->unk26 == 1)
                obj->unk34 = (game->camX - cam.x) * 3;
            else
                obj->unk34 = (game->camX - cam.x) * 3 / 2;
            obj->table->update((u8 *)obj + obj->table->off10, 0, 0, (u32)&game->camX, 0);
            break;
        case 5:
            if (*flags & 1)
            {
                struct CharObj **hero = &game->charA;

                if (hitboxes_overlap(obj, *hero) && !(game->flags & 0x10))
                {
                    game_set_1f28(game, 0x46);
                    (*hero)->table->update((u8 *)*hero + (*hero)->table->off10, game->tileBufs[0], game->speed, (u32)&game->camX, 5);
                }
                obj->table->update((u8 *)obj + obj->table->off10, game->tileBufs[0], game->speed, (u32)&game->camX, 0);
            }
            break;
        case 6:
            if (*flags & 1)
            {
                struct CharObj **hero = &game->charB;

                if (hitboxes_overlap(obj, *hero) && !(game->flags & 0x10))
                {
                    game_set_1f28(game, 0x46);
                    (*hero)->table->update((u8 *)*hero + (*hero)->table->off10, game->tileBufs[1], game->speed, (u32)&game->camX, 5);
                }
                obj->table->update((u8 *)obj + obj->table->off10, game->tileBufs[1], game->speed, (u32)&game->camX, 0);
            }
            break;
        case 7:
            if (*flags & 1)
            {
                if (hitboxes_overlap(game->objects[i], game->charA))
                    game->charA->table->update((u8 *)game->charA + game->charA->table->off10, game->tileBufs[0], game->speed, (u32)&game->camX, 5);
                if (obj->table->update((u8 *)obj + obj->table->off10, game->tileBufs[0], game->speed, (u32)&game->camX, 0))
                {
                    struct ReleaseObj *dead = game->objects[i];

                    if (dead != NULL)
                        dead->table->release((u8 *)dead + dead->table->off8, 3);
                    game->objects[i] = NULL;
                }
            }
            break;
        case 9:
            if (*flags & 1)
            {
                if (hitboxes_overlap(game->objects[i], game->charA))
                    game->charA->table->update((u8 *)game->charA + game->charA->table->off10, game->tileBufs[0], game->speed, (u32)&game->camX, 5);
                if (obj->table->update((u8 *)obj + obj->table->off10, game->tileBufs[0], game->speed, (u32)&game->camX, 0))
                {
                    struct ReleaseObj *dead = game->objects[i];

                    if (dead != NULL)
                        dead->table->release((u8 *)dead + dead->table->off8, 3);
                    game->objects[i] = NULL;
                }
            }
            break;
        case 8:
        case 16:
            if (*flags & 1)
            {
                if (obj->unk26 == 1)
                {
                    u32 r = obj->table->update((u8 *)obj + obj->table->off10, game->tileBufs[1], game->speed, (u32)&game->camX, 0);

                    if (r == 1)
                    {
                        struct ReleaseObj *dead = game->objects[i];

                        if (dead != NULL)
                            dead->table->release((u8 *)dead + dead->table->off8, 3);
                        game->objects[i] = NULL;
                    }
                    else if (r == 2)
                    {
                        result = 3;
                    }
                }
                else
                {
                    u32 r = obj->table->update((u8 *)obj + obj->table->off10, game->tileBufs[0], game->speed, (u32)&game->camX, 0);

                    if (r == 1)
                    {
                        struct ReleaseObj *dead = game->objects[i];

                        if (dead != NULL)
                            dead->table->release((u8 *)dead + dead->table->off8, 3);
                        game->objects[i] = NULL;
                    }
                    else if (r == 2)
                    {
                        result = 3;
                    }
                }
            }
            break;
        case 12:
            if (*flags & 1)
            {
                if (obj->table->update((u8 *)obj + obj->table->off10, game->tileBufs[0], game->speed, (u32)&game->camX, 0))
                {
                    if (gGamePtr->flags & 0x20)
                    {
                        s16 value = obj_get_value(gGamePtr->mainObj);

                        if (value >= gSceneStateTable_083CCAC0[gGamePtr->sceneState].unk1A)
                            result = 1;
                        else
                            result = 3;
                    }
                    else
                    {
                        s16 value = obj_get_value(gGamePtr->mainObj);

                        if (value >= gSceneStateTable_083CCAC0[gGamePtr->sceneState].unk1A)
                            result = 2;
                        else
                            result = 3;
                    }
                    obj_clear_field20(gGamePtr->mainObj);
                }
            }
            break;
        case 13:
            if (*flags & 1)
                obj->table->update((u8 *)obj + obj->table->off10, game->tileBufs[1], game->speed, (u32)&game->camX, 0);
            break;
        case 14:
            if (*flags & 1)
            {
                struct CharObj **hero = &game->charA;

                if (hitboxes_overlap(obj, *hero))
                    (*hero)->table->update((u8 *)*hero + (*hero)->table->off10, game->tileBufs[0], game->speed, (u32)&game->camX, 5);
                obj->table->update((u8 *)obj + obj->table->off10, game->tileBufs[0], game->speed, (u32)&game->camX, 0);
            }
            break;
        case 15:
            obj->table->update((u8 *)obj + obj->table->off10, game->tileBufs[0], game->speed, (u32)&game->camX, 0);
            break;
        case 17:
        {
            u32 hit = hitboxes_overlap(obj, game->charA);

            if (hit)
            {
                struct ReleaseObj *dead;

                set_slot_value(0x49, -1);
                obj_set_value_steps(game->camTarget, 0x10000);
                dead = game->objects[i];
                if (dead != NULL)
                    dead->table->release((u8 *)dead + dead->table->off8, 3);
                game->objects[i] = NULL;
            }
            else
            {
                obj->table->update((u8 *)obj + obj->table->off10, game->tileBufs[0], game->speed, (u32)&game->camX, hit);
            }
            break;
        }
        case 18:
            obj->table->update((u8 *)obj + obj->table->off10, game->tileBufs[1], game->speed, (u32)&game->camX, 0);
            break;
        case 19:
            obj->table->update((u8 *)obj + obj->table->off10, game->tileBufs[0], game->speed, (u32)&game->camX, 0);
            break;
        }
    }

    for (j = 0; j < 0x100; j++)
    {
        struct ChildObj *o = game->objects[j];

        if (o != NULL)
            o->table->idle((u8 *)o + o->table->off18, (u32)&game->camX);
    }
    obj_shake_or_countdown(game->mainObj);
    if (result == 1)
        return 1;
    if (result == 2)
        return 2;
    if (result == 3)
        return 3;
    return 0;
}

/* While the scene's flag 8 is set, lets the player steer the spotlight (camTarget, an iris
 * window) with the d-pad, and while hero A isn't hurt turns the hero towards it: sprite kind 0
 * when the light is more than 10 px to the right, 4 above 4 px, 5 down to -4 px, else 6.
 * Then draws the light around hero A's position on screen (relative to the camera). */
void game_update_camera(struct GameState *game)
{
    struct Vec2 heroPos;
    s32 *screenPos;
    s32 lightX;

    if (game->flags & 8)
    {
        cam_update(game->camTarget, 1);
        if (((game->charA->flags ^ CHAR_FLAG_HURT) & CHAR_FLAG_HURT) != 0)
        {
            lightX = game->camTarget->ofsX >> 8;
            if (lightX > 10)
            {
                obj_set_sprite_kind(game->charA, 0);
            }
            else if (lightX > 4)
            {
                obj_set_sprite_kind(game->charA, 4);
            }
            else if (lightX > -5)
            {
                obj_set_sprite_kind(game->charA, 5);
            }
            else
            {
                obj_set_sprite_kind(game->charA, 6);
            }
        }
    }

    heroPos = *(struct Vec2 *)&game->charA->x;
    screenPos = &heroPos.x;
    screenPos[0] -= game->camX;
    screenPos[1] -= game->camY;
    obj_place_on_screen(game->camTarget, screenPos);
}

/* Centres the camera between the two characters (camX in 1/256 px, with 0x7800 offset), clamped to
 * the scene's width (from gSceneStateTable_083CCAC0) and to the vertical range 0..0x6000. */
void game_clamp_camera(struct GameState *game)
{
    s32 dx;
    s32 cam;
    s32 *cam_p;
    s32 limit;
    s32 cam_y;

    dx = game->charA->x - game->charB->x;
    cam_p = &game->camX;
    cam = game->charB->x + dx / 2 - 0x7800;
    *cam_p = cam;
    if (cam < 0)
    {
        *cam_p = 0;
    }
    else
    {
        s32 hi = cam >> 8;

        limit = gSceneStateTable_083CCAC0[game->sceneState].unk18 - 1;
        if (hi >= (limit << 8))
        {
            *cam_p = limit << 16;
        }
    }

    cam_y = game->camY;
    if (cam_y < 0)
    {
        game->camY = 0;
    }
    else if ((cam_y >> 8) > 0x5F)
    {
        game->camY = 0x6000;
    }
}

/* Creates the field object a placement record describes: allocates an object of the size its
   kind needs (record->kind picks the class and the heap tag) and runs that class's constructor
   on it. Kinds 0 and 1 share one class and also get their class's slot-0x10 message right away;
   kind 4 sets up its sprites. Kinds 3, 10 and unknown kinds create nothing and return NULL. */
void *obj_create(void *unused, struct ObjRecord *record)
{
    void *obj;
    const void *heapTag;
    struct CreateTable *klass;

    switch (record->kind)
    {
    case 0:
        heapTag = gHeapTagObjKind0;
        goto generic;
    case 1:
        heapTag = gHeapTagObjKind1;
    generic:
        obj = obj_create_e3c0(heap_alloc2(0x48, 1, heapTag, 0), record, 0);
        klass = ((struct CreateObj *)obj)->table;
        klass->fn14((u8 *)obj + klass->off10, 0, 0, 0, 1);
        return obj;
    case 2:
        obj = obj_init_e380(heap_alloc2(0x44, 1, gHeapTagObjKind2, 0), record, 0);
        return obj;
    case 4:
        obj = set_class_e300_ex(heap_alloc2(0x40, 1, gHeapTagObjKind4, 0), record, 0);
        transition_states_obj_setup_sprites(obj);
        return obj;
    case 5:
        obj = obj_create_e2c0(heap_alloc2(0x44, 1, gHeapTagObjKind5, 0), record, 0);
        return obj;
    case 6:
        obj = obj_create_e280(heap_alloc2(0x44, 1, gHeapTagObjKind6, 0), record, 0);
        return obj;
    case 7:
        obj = obj_create_e240_random(heap_alloc2(0x3C, 1, gHeapTagObjKind7, 0), record, 0);
        return obj;
    case 9:
        obj = obj_create_e200(heap_alloc2(0x3C, 1, gHeapTagObjKind9, 0), record, 0);
        return obj;
    case 8:
        obj = set_class_e1c0_ex(heap_alloc2(0x38, 1, gHeapTagObjKind8, 0), record, 0);
        return obj;
    case 16:
        /* shares kind 8's heap tag */
        obj = set_class_e180_ex(heap_alloc2(0x38, 1, gHeapTagObjKind8, 0), record, 0);
        return obj;
    case 11:
        obj = set_class_e140_ex(heap_alloc2(0x38, 1, gHeapTagObjE140, 0), record, 0);
        return obj;
    case 12:
        obj = obj_init_e100(heap_alloc2(0x3C, 1, gHeapTagObjE100, 0), record, 0);
        return obj;
    case 13:
        obj = set_class_e0c0_ex(heap_alloc2(0x38, 1, gHeapTagObjE0c0, 0), record, 0);
        return obj;
    case 14:
        obj = obj_init_e080(heap_alloc2(0x40, 1, gHeapTagObjE080, 0), record, 0);
        return obj;
    case 17:
        obj = set_class_e000_ex(heap_alloc2(0x40, 1, gHeapTagObjE000, 0), record, 0);
        return obj;
    case 15:
        obj = set_class_e040_ex(heap_alloc2(0x3C, 1, gHeapTagObjE040, 0), record, 0);
        return obj;
    case 18:
        obj = set_class_dfc0_ex(heap_alloc2(0x38, 1, gHeapTagObjDfc0, 0), record, 0);
        return obj;
    case 19:
        obj = set_class_df80_ex(heap_alloc2(0x3C, 1, gHeapTagObjDf80, 0), record, 0);
        return obj;
    case 3:
    case 10:
    default:
        return NULL;
    }
}

/* Turns the two characters (charA, charB) on or off. On: the game flags lose bits 0x9 and gain
 * 0x10, and both characters' offsets are cleared. Off: the bits swap back and both characters'
 * offsets are set. */
void game_set_chars_active(struct GameState *game, u32 active)
{
    u16 clearMask = 0xFFEF;
    u16 setMask = 9;
    if (active != 0)
    {
        game->flags = (game->flags & 0xFFF6) | 0x10;
        obj_clear_offset_14(game->charA);
        obj_clear_offset_14(game->charB);
    }
    else
    {
        game->flags = (game->flags | setMask) & clearMask;
        obj_set_char_offset(game->charA);
        obj_set_char_offset(game->charB);
    }
}

void update_obj_list(void);
void obj_list_pass_0a8c(void);
void obj_scroll_tile_ring(u8 *bufs, s32 x, s32 y);
extern u8 gSys[];
extern u32 gUnk_03000D48;
extern u32 gUnk_03000D4C;
extern u8 gUnk_0203FFB8[];
extern u16 gUnk_02000010;
extern u16 gUnk_02000012;
extern u16 gUnk_02000014;
extern u16 gUnk_02000018;
extern struct WaveRows *gUnk_03001014;
extern u8 *gMemRoutines;
extern s16 gSineTable[];
extern s16 gCosineTable[];
/* Per-frame screen update of the scene: refreshes the object lists and the OAM, scrolls the background
   tile rings to the camera (BG1, BG3, and BG3 at quarter speed when flag 4 is set), writes the BG scroll
   registers, and builds the wave table for the horizontal wobble when the game has a wave amplitude. */
void scene_update_screen(void *node)
{
    struct GameState *game = *(struct GameState **)((u8 *)node + 0x14);
    u8 *base;
    u32 *oamSlot;
    u32 oam;
    vu16 *dst;
    vu16 *bg2;
    s32 x;
    s32 y;
    s32 wave_amp;
    s32 scroll_x;
    u16 phase;
    s32 row;

    update_obj_list();
    obj_list_pass_0a8c();
    base = gSys;
    oamSlot = (u32 *)(base + 0x880);
    oam = *oamSlot;
    ((void (*)(u32, u32))gUnk_03000D48)(((struct ListHead *)gUnk_0203FFB8)->head3C,
        ((struct ListHead *)gUnk_0203FFB8)->head3C + 0xA14);
    oam = ((u32 (*)(u32, u32))gUnk_03000D4C)(((struct ListHead *)gUnk_0203FFB8)->head3C, oam);
    *oamSlot = oam;

    obj_scroll_tile_ring(game->tileBufs[0], (game->bg1OffsetX + *(vs32 *)&game->camX) >> 8,
                         (game->bg1OffsetY + *(vs32 *)&game->camY) >> 8);
    obj_scroll_tile_ring(game->tileBufs[1], (game->bg3OffsetX + *(vs32 *)&game->camX) >> 8,
                         (game->bg3OffsetY + *(vs32 *)&game->camY) >> 8);
    if (game->flags & 4)
    {
        obj_scroll_tile_ring(game->tileBufs[2], (game->bg3OffsetX + *(vs32 *)&game->camX) / 4 >> 8,
                             (game->bg3OffsetY + *(vs32 *)&game->camY) / 4 >> 8);
        x = (game->bg3OffsetX + *(vs32 *)&game->camX) / 4 >> 8;
        gUnk_02000010 = x;
        y = (game->bg3OffsetY + *(vs32 *)&game->camY) / 4 >> 8;
        gUnk_02000012 = y;
    }

    dst = &gUnk_02000014;
    *dst++ = (game->bg1OffsetX + *(vs32 *)&game->camX) >> 8;
    *dst = (game->bg1OffsetY + *(vs32 *)&game->camY) >> 8;
    bg2 = &gUnk_02000018;
    *bg2++ = 0;
    *bg2 = 0;
    dst += 3;
    *dst++ = (game->bg3OffsetX + *(vs32 *)&game->camX) >> 8;
    *dst = (game->bg3OffsetY + *(vs32 *)&game->camY) >> 8;

    wave_amp = game->waveAmp;
    scroll_x = game->camX >> 8;
    if (wave_amp != 0)
    {
        gUnk_03001014->phase += 4;
        phase = gUnk_03001014->phase;
        gUnk_03001014->start = ((gSineTable[(phase >> 1) & 0xFF] / 0x40) * 2 + (wave_amp << 8)) >> 8;
        ((void (*)(u32, s32, u32))gMemRoutines)(0, gUnk_03001014->start, 0x1C8);
        for (row = gUnk_03001014->start; row < 0xA0; row++)
        {
            gUnk_03001014->rows[row] = scroll_x + (gCosineTable[phase & 0xFF] / 0x40 >> 7);
            phase += 4;
        }
    }
}

// Message handler of a scene hero. Message 1 calls the class's slot-0x34 method, 2 is ignored.
// Message 5 hurts the hero unless it is already hurt: it sets the hurt flag for 100 frames,
// keeps sprite byte 0x21, shows the hurt sprite (kind 0x28 or 0x29 by hero) and takes 3 off
// the scene's counter (obj_add_value). 12 starts a jump (vy = -1000, state 2), 13 sets state 8.
// Anything else goes to the base handler, obj_tick_state.
u32 obj_mode_switch(struct HeroObj *hero, void *ctx, u16 speed, u32 arg3, u8 msg)
{
  int notHurt;
  switch (msg)
  {
    case 1:
    {
      struct ModeTable *table = hero->table;
      table->fn34(((u8 *) hero) + table->off30);
      break;
    }

    case 2:
      break;

    case 5:
    {
      void *sprite;
      u16 hurtFlag;
      notHurt = hero->flags ^ CHAR_FLAG_HURT;
      if ((((long) ((u16) notHurt)) & CHAR_FLAG_HURT) != 0)
      {
        hurtFlag = CHAR_FLAG_HURT;
        hero->flags = hero->flags | hurtFlag;
        hero->hurtTimer = 100;
        sprite = obj_get_sprite(hero);
        hero->savedSpriteByte21 = ((u8 *) sprite)[0x21];
        if (hero->heroId == 0)
        {
          obj_set_sprite_kind(hero, 0x28);
        }
        else
        {
          obj_set_sprite_kind(hero, 0x29);
        }
        obj_add_value(gGamePtr->mainObj, -3);
      }
      break;
    }

    case 13:
      hero->state = 8;
      break;

    case 12:
      hero->vy = -1000;
      hero->state = 2;
      break;

    default:
      return obj_tick_state(hero, ctx, speed, arg3);

  }

  return 0;
}

s32 view_angle(void *ctx, s32 a, s32 b);
void obj_step_by_speed(void *obj, void *ctx, s16 speed);
// Per-frame update of a scene hero's body: it jumps when the jump key is down and it stands on the
// floor, falls back to the floor, slides down a slope too steep to stand on, and flashes while hurt.
// It moves the hero by its speed and ticks the child object the hero carries.
u32 obj_tick_state(struct HeroObj *hero, void *view, s16 speed, u32 childArg)
{
    s32 angle;
    s32 timer;

    switch (hero->state)
    {
    case 0:
    case 9:
        break;
    case HERO_STATE_GROUND:
        if (gGamePtr->flags & 1)
        {
            if (hero->heroId == 0)
            {
                if (!(hero->flags & 4))
                {
                    if (((struct SysKeys2A *)gSys)->keys & KEY_A)
                        hero->flags |= CHAR_FLAG_JUMP_HELD;
                    else
                        hero->flags &= ~CHAR_FLAG_JUMP_HELD;
                }
            }
            else if (hero->heroId == 1)
            {
                if (!(hero->flags & 4))
                {
                    if (((struct SysKeys2A *)gSys)->keys & KEY_B)
                        hero->flags |= CHAR_FLAG_JUMP_HELD;
                    else
                        hero->flags &= ~CHAR_FLAG_JUMP_HELD;
                }
            }
        }
        if (hero->flags & CHAR_FLAG_JUMP_HELD)
        {
            set_slot_value(0x69, -1);
            hero->vy = -gGamePtr->jumpSpeed;
            hero->state = HERO_STATE_AIR;
        }
        else
        {
            hero->y = hero->floorY;
            hero->vy = 0;
            if (hero->heroId == 0)
                angle = -view_angle(view, hero->x - 0x800, hero->x + 0x800);
            else if (hero->heroId == 1)
                angle = -view_angle(view, hero->x - 0x400, hero->x + 0x400);
            ((struct HeroSprite *)obj_get_sprite(hero))->rotation = angle << 8;
        }
        break;
    case HERO_STATE_AIR:
        if (hero->y >= hero->floorY)
        {
            s32 slope;

            hero->flags &= ~CHAR_FLAG_JUMP_HELD;
            if (hero->heroId == 0)
                obj_set_vy_if_free(gGamePtr->camTarget, (s16)hero->vy);
            slope = view_angle(view, hero->x - 0x800, hero->x + 0x800);
            if (slope <= 0x30 || slope >= 0xD0)
            {
                hero->state = HERO_STATE_GROUND;
            }
            else
            {
                hero->unk14 = 0;
                hero->state = HERO_STATE_SLOPE;
            }
        }
        break;
    case HERO_STATE_SLOPE:
        if ((hero->y >> 8) > 0xFF)
        {
            hero->state = 5;
            hero->vy = 0;
        }
        hero->unk14 = 0;
        hero->unk1C = 0;
        hero->unk20 = 0;
        ((struct HeroSprite *)obj_get_sprite(hero))->rotation = hero->baseSprite->rotation - 0x100;
        break;
    case 5:
        hero->state = 6;
        break;
    case 8:
    {
        s32 floorY;

        ((struct HeroSprite *)obj_get_sprite(hero))->rotation = 0;
        hero->unk14 = 0;
        floorY = hero->floorY;
        if (hero->y > floorY)
        {
            hero->y = floorY;
            hero->vy = 0;
        }
        break;
    }
    }
    obj_step_by_speed(hero, view, speed);
    if (obj_get_sprite(hero) != 0 && (hero->flags & CHAR_FLAG_HURT))
    {
        if (hero->child != 0)
        {
            struct ChildTable *childTable = ((struct ChildObj *)hero->child)->table;

            if (childTable->update((u8 *)hero->child + childTable->off10, view, speed, childArg, 0) != 0)
            {
                if (hero->child != 0)
                {
                    struct ChildTable *table = ((struct ChildObj *)hero->child)->table;

                    table->release((u8 *)hero->child + table->off8, 3);
                }
                hero->child = 0;
            }
            else
            {
                struct ChildTable *table = ((struct ChildObj *)hero->child)->table;

                table->idle((u8 *)hero->child + table->off18, childArg);
            }
        }
        timer = (s16)--hero->hurtTimer;
        if (timer < 0)
        {
            hero->flags &= ~CHAR_FLAG_HURT;
            ((struct HeroSprite *)obj_get_sprite(hero))->bit5 = 0;
        }
        else if (timer <= 0x45)
        {
            obj_set_sprite_kind(hero, hero->savedSpriteByte21);
            if (hero->hurtTimer & 8)
                ((struct HeroSprite *)obj_get_sprite(hero))->bit5 = 0;
            else
                ((struct HeroSprite *)obj_get_sprite(hero))->bit5 = 1;
        }
    }
    return 0;
}

/* Handler of a dropping object. Message 3 arms it (table slot 0x34), message 4 disarms it
   (slot 0x3C) and sets sub->bit5; anything else but 1 and 2 is a frame update: armed, it
   waits until it is at most 0x81 px right of hero A, shakes for 15 frames (sprite kind 0x19),
   then falls (kind 0x1A) with its own acceleration plus `gravity` until it is below the ground
   height under it (view_coord). Landing plays sound 0x38, knocks the camera target with the
   fall speed and clears sub->bit5 for 20 frames. */
u32 obj_mode_step(struct DropObj *obj, void *ctx, u16 gravity, u32 arg3, u8 mode)
{
    struct ModeTable *table;
    s32 timer;
    s32 dist_x;
    s32 ground;
    s32 accel;

    switch (mode)
    {
    case 1:
    case 2:
        break;
    case 3:
        table = obj->table;
        table->fn34((u8 *)obj + table->off30);
        obj->state = DROP_STATE_ARMED;
        break;
    case 4:
        table = obj->table;
        table->fn3C((u8 *)obj + table->off38);
        obj->sub->bit5 = 1;
        obj->state = DROP_STATE_IDLE;
        break;
    default:
        ground = view_coord(ctx, obj->x);
        obj->groundY = (s32)((u32)ground << 16) >> 8;
        switch (obj->state)
        {
        case DROP_STATE_IDLE:
        case DROP_STATE_DONE:
            break;
        case DROP_STATE_ARMED:
            dist_x = obj->x - gGamePtr->charA->x;
            if (dist_x <= 0x81FF)
            {
                obj->timer = 15;
                obj_set_sprite_kind(obj, 0x19);
                obj->state = DROP_STATE_SHAKING;
            }
            break;
        case DROP_STATE_SHAKING:
            timer = obj->timer;
            timer--;
            obj->timer = timer;
            if ((s16)timer > 0)
            {
                break;
            }
            obj_set_sprite_kind(obj, 0x1A);
            obj->vx += obj->accelX;
            accel = (s16)gravity;
            accel += obj->accelY;
            obj->vy += accel;
            obj->x += (s16)obj->vx;
            obj->y += (s16)obj->vy;
            if (obj->y > obj->groundY)
            {
                set_slot_value(0x38, -1);
                ((struct SpriteBits1F *)obj_get_sprite(obj))->lo2 = obj->landedBits;
                ((struct SpriteBits1F *)obj_get_sprite(obj))->b2 = obj->landedBits;
                ((struct SpriteBits1F *)obj_get_sprite(obj))->b4 = obj->landedBits;
                obj->sub->bit5 = 0;
                obj_set_vy_if_free(gGamePtr->camTarget, (s16)obj->vy);
                obj->timer = 20;
                obj->state = DROP_STATE_LANDED;
            }
            break;
        case DROP_STATE_LANDED:
            timer = obj->timer;
            timer--;
            obj->timer = timer;
            if ((s16)timer > 0)
            {
                break;
            }
            obj->sub->bit5 = 1;
            obj->state = DROP_STATE_DONE;
            break;
        default:
            break;
        }
        break;
    }
    return 0;
}

/* Handler of a dropping object that watches hero B (obj_mode_step watches hero A). Message 3 arms
   it (table slot 0x34), message 4 disarms it (slot 0x3C) and sets sub->bit5; anything else but 1
   and 2 is a frame update: armed, it waits until it is at most 0x81 px right of hero B, shakes for
   15 frames (sprite kind 0x19), then falls (kind 0x1A) with its own acceleration plus `gravity`
   until it is below the ground height under it (view_coord). Landing plays sound 0x38 and clears
   sub->bit5 for 20 frames. */
u32 obj_mode_step_alt(struct DropObj *obj, void *ctx, u16 gravity, u32 arg3, u8 mode)
{
    struct ModeTable *table;
    s32 timer;
    s32 dist_x;
    s32 ground;
    s32 accel;

    switch (mode)
    {
    case 1:
    case 2:
        break;
    case 3:
        table = obj->table;
        table->fn34((u8 *)obj + table->off30);
        obj->state = DROP_STATE_ARMED;
        break;
    case 4:
        table = obj->table;
        table->fn3C((u8 *)obj + table->off38);
        obj->sub->bit5 = 1;
        obj->state = DROP_STATE_IDLE;
        break;
    default:
        ground = view_coord(ctx, obj->x);
        obj->groundY = (s32)((u32)ground << 16) >> 8;
        switch (obj->state)
        {
        case DROP_STATE_IDLE:
        case DROP_STATE_DONE:
            break;
        case DROP_STATE_ARMED:
            dist_x = obj->x - gGamePtr->charB->x;
            if (dist_x <= 0x81FF)
            {
                obj->timer = 15;
                obj_set_sprite_kind(obj, 0x19);
                obj->state = DROP_STATE_SHAKING;
            }
            break;
        case DROP_STATE_SHAKING:
            timer = obj->timer;
            timer--;
            obj->timer = timer;
            if ((s16)timer > 0)
            {
                break;
            }
            obj_set_sprite_kind(obj, 0x1A);
            obj->vx += obj->accelX;
            accel = (s16)gravity;
            accel += obj->accelY;
            obj->vy += accel;
            obj->x += (s16)obj->vx;
            obj->y += (s16)obj->vy;
            if (obj->y > obj->groundY)
            {
                set_slot_value(0x38, -1);
                obj->sub->bit5 = 0;
                obj->timer = 20;
                obj->state = DROP_STATE_LANDED;
            }
            break;
        case DROP_STATE_LANDED:
            timer = obj->timer;
            timer--;
            obj->timer = timer;
            if ((s16)timer > 0)
            {
                break;
            }
            obj->sub->bit5 = 1;
            obj->state = DROP_STATE_DONE;
            break;
        default:
            break;
        }
        break;
    }
    return 0;
}

/* Behaviour of a bob object (a sprite that bobs, falls and is knocked away from hero A). States: 0 idle,
 * 1 knocked (falling after a hit), 2 stunned (timer counting down), 3 waiting, 4 falling towards the
 * floor, 5 bouncing off it, 6 done. Returns 1 when the object is finished. */
u32 obj_behavior_e220(struct BobObj *obj, void *view, u16 gravity, u32 unused, u32 msg)
{
    struct ModeTable *table;
    register u32 grav asm("r8") = gravity;

    switch ((u8)msg)
    {
    case 3:
        table = obj->table;
        table->fn34((u8 *)obj + table->off30);
        obj->state = 3;
        break;
    case 4:
        table = obj->table;
        table->fn3C((u8 *)obj + table->off38);
        obj->y = -0xA0;
        obj->state = 6;
        break;
    default:
        if (obj->state == 0)
            break;
        if (obj->state == 3)
        {
            obj->bobPhase += 4;
            ((struct BobSprite *)obj_get_sprite(obj))->offsetY = (gCosineTable[obj->bobPhase & 0xFF] / 512) << 8;
            if (obj->unk26 == 1)
            {
                if (obj->x - gGamePtr->charA->x <= 0xB3FF)
                    obj_start_fall(obj, (s16)grav);
            }
            else if (obj->x - gGamePtr->charA->x < 0)
            {
                obj_start_fall(obj, (s16)grav);
            }
        }
        else if (obj->state == 2)
        {
            s32 timer;

            timer = obj->timer;
            timer--;
            obj->timer = timer;
            if ((s16)timer < 0)
            {
                if (obj->x > gGamePtr->charA->x)
                    obj->vx = 0x200;
                else
                    obj->vx = 0xFE00;
                obj->vy = 0;
                obj->state = 1;
            }
        }
        else if (obj->state == 1)
        {
            s32 y;
            s32 fall;

            obj->bobPhase += 4;
            y = obj->y + ((gCosineTable[obj->bobPhase & 0xFF] / 64) >> 1);
            obj->vx += obj->accelX;
            fall = (s16)grav + obj->accelY;
            obj->vy = obj->vy + fall;
            obj->x += (s16)obj->vx;
            obj->y = y + (s16)obj->vy;
            if ((obj->unk2E & 1) == 0)
            {
                obj->x = 0;
                obj->state = 6;
            }
        }
        else if (obj->state == 4)
        {
            if (obj_point_in_iris(gGamePtr->camTarget, &obj->x, &gGamePtr->charA->x) != 0)
            {
                obj_enter_state2(obj);
            }
            else
            {
                s32 fall;

                if (obj_get_sprite(obj) != 0)
                {
                    obj_set_sprite_kind(obj, 4);
                    if (obj->x > gGamePtr->charA->x)
                        ((struct BobSprite *)obj_get_sprite(obj))->bit6 = 0;
                    else
                        ((struct BobSprite *)obj_get_sprite(obj))->bit6 = 1;
                }
                ((struct BobSprite *)obj_get_sprite(obj))->offsetY = 0;
                obj->vx += obj->accelX;
                fall = (s16)grav + obj->accelY;
                obj->vy = obj->vy + fall;
                obj->x += (s16)obj->vx;
                obj->y += (s16)obj->vy;
                if (obj->y >= ((s32)(view_coord(view, obj->x) << 16) >> 8) - 0x1000)
                {
                    if (obj->x > gGamePtr->charA->x)
                        obj->vx = 0xFE70;
                    else
                        obj->vx = 400;
                    obj->vy = 0;
                    obj->state = 5;
                }
            }
            obj->bobPhase += 4;
            obj->y += (gCosineTable[obj->bobPhase & 0xFF] / 64) >> 1;
        }
        else if (obj->state == 5)
        {
            if (obj_point_in_iris(gGamePtr->camTarget, &obj->x, &gGamePtr->charA->x) != 0)
            {
                obj_enter_state2(obj);
            }
            else
            {
                s32 y;
                s32 fall;

                obj->bobPhase += 6;
                y = obj->y + ((gCosineTable[obj->bobPhase & 0xFF] / 64) >> 1);
                obj->vx += obj->accelX;
                fall = (s16)grav + obj->accelY;
                obj->vy = obj->vy + fall;
                obj->x += (s16)obj->vx;
                obj->y = y + (s16)obj->vy;
                if ((obj->unk2E & 1) == 0)
                {
                    obj->x = 0;
                    obj->state = 6;
                }
            }
        }
        else if (obj->state == 6)
        {
            obj->y = -100;
            return 1;
        }
        break;
    }
    return 0;
}
