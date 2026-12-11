#include "global.h"
#include "ram_routines.h"

struct SubBits12
{
    u8 lo4 : 4;
    u8 bit4 : 1;
    u8 hi3 : 3;
};

struct SubObj
{
    u8 filler0[4];
    u16 unk4;
    u16 unk6;
    u8 filler8[0xE - 8];
    u16 unkE;
    u8 filler10[2];
    u8 unk12;
};

/* An object with one sprite (obj_init_big, 0x6C bytes), as the time bar uses it. */
struct BigObj
{
    u8 filler0[0x10];
    struct SubObj *sprite;
    u8 filler14[4];
    u32 x;           /* 1/0x100 px */
    u32 y;
    u8 filler20[0x56 - 0x20];
    u16 animMode;     /* the animation it should play */
    u16 prevAnimMode; /* last frame's animMode (obj_copy_mode_fields) */
};

/* The time bar (obj_init_counter): an icon that crosses the screen towards a label as time runs. */
struct TimeBar
{
    s32 limit;       /* frames the bar takes to fill: 0x1C20 (2 minutes) */
    s32 elapsed;     /* frames counted so far */
    s32 boostFrames; /* while nonzero, time runs 4 times as fast */
    struct BigObj *icon;
    struct BigObj *label;
};

struct VtA
{
    u8 filler0[8];
    s16 thisOff;
    u16 filler_a;
    void (*fn)(void *, u32);
};

struct VtB
{
    u8 filler0[0x10];
    s16 thisOff;
    u16 filler_b;
    void (*fn)(void *, u32);
};

struct ObjA
{
    u8 filler0[0xC];
    struct VtA *vt;
};

struct ObjB
{
    u8 filler0[0x14];
    void *owner; // the screen task that made it (obj_init_screen)
    struct VtB *vt;
    s32 unk1C;
    s32 unk20;
};

struct HolderObj
{
    u8 filler0[0xC];
    struct ObjA *unkC;
    struct ObjA *unk10;
};

struct PosXY
{
    s32 x;
    u8 filler4[4];
    s32 y;
};

/* Shot states (ProjObj.unk6C). */
enum ProjState
{
    PROJ_ENEMY = 0,        // fired by an enemy: checked against the pair's two parts
    PROJ_PLAYER = 1,       // fired by the player: bounces off the pair's line
    PROJ_REFLECT = 2,      // bounced: hits orbiters within 10 (18) px
    PROJ_REFLECT_WIDE = 3, // bounced: hits orbiters within 12 (24) px
    PROJ_VANISH = 4,       // hit or missed: sets up the fade
    PROJ_FADE = 5,         // shrinks away
    PROJ_HIT = 6,          // stops moving, then fades
    PROJ_HIT_FADE = 7,
};

/* A shot (obj_init_projectile, stepped by obj_line_bounce_step). */
struct ProjObj
{
    u8 filler0[0xC];
    void *unkC;             // class table (gClassEbb8)
    struct SubObj *unk10;   // sprite
    u8 filler14[4];
    struct PosXY pos18;     // position (x, height, y), moved by unk70-unk78 every frame
    u8 filler24[0x6C - 0x24];
    u32 unk6C;              // state: 0 enemy shot, 1 player shot, 2-3 reflected, 4-5 fading, 6-7 hit
    s32 unk70;              // velocity x
    s32 unk74;              // velocity height (always 0)
    s32 unk78;              // velocity y
    u32 unk7C;              // direction angle (0-255)
    s32 unk80;              // frames left before it fades, then the fade/hit timer
    s32 unk84;
    u16 unk88;
    u16 unk8A;
    u16 unk8C;
    u16 unk8E;
    u16 unk90;
    u8 filler92[6];
    u16 unk98;
};

struct GridPart
{
    u8 filler0[0x18];
    struct PosXY pos18;
    u8 filler24[0x6C - 0x24];
    u16 flags6C;
    s16 ctr6E;
    u8 filler70[4];
    s32 unk74;
    s32 unk78;
    s32 unk7C;
};

struct Flags6C
{
    u16 b0 : 1;
    u16 b1 : 1;
    u16 b2 : 1;
    u16 b3 : 1;
    u16 rest : 12;
};

/* A player-steered pair of parts (grid_lines_obj_step_motion): the d-pad moves it, A/B turn it,
   R/L fire from the first/second part. */
struct GridLinesObj
{
    struct GridPart *unk0;  // first part, fires with R
    struct GridPart *unk4;  // second part, fires with L
    struct BigObj *unk8;    // its sprite is reset when a shot bounces off the line
    u8 fillerC[0x14 - 0xC];
    struct PosXY pos14;
    struct PosXY vel20;     // this frame's d-pad step
    s32 unk2C;              // angle (0-255)
    s32 unk30;              // sine of the angle, also copied to both parts
    s32 unk34;              // cosine of the angle, also copied to both parts
    struct PosXY lineA;     // the segment shots bounce off (obj_line_bounce_step)
    struct PosXY lineB;
    s32 unk50;              // nonzero: input is ignored
};

extern s16 gSineTable[];
extern s16 gCosineTable[];
extern const u8 gClassEbb8[];
u32 rand_scaled(u32 count, u32 base);
u32 arc_tan2(s32 x, s32 y);
void obj_set_fields_18(void *obj, s32 x, s32 y, s32 z);
extern const u8 gClassEba8[];
extern const u8 gObjScript08217b64[];
typedef union __attribute__((packed)) { u8 value; } ByteArg __attribute__((transparent_union));
void obj_setup_slot(void *obj, u32 a, u32 b, u32 c, s32 offset, ByteArg flag);
void obj_set_table_44(void *obj, const void *table);
void triple_set(void *dst, s32 a, s32 b, s32 c);
extern u16 gUnk_03000374[];
extern const s16 gKeyStepTable[];
extern const u8 gHeapTagProjectile[];
struct ProjObj *obj_init_projectile(struct ProjObj *obj, struct PosXY *src, struct PosXY *dst, u32 mode);
void list_insert(void *list, void *node);
void obj_set_speed_from(void *obj, void *other);
void obj_script_step(void *obj);
void obj_place_pair(void *obj, u32 mode);
void obj_clamp_pos(void *region, struct PosXY *pos, struct PosXY *vel);
void obj_copy_mode_fields(void *obj);

/* The start of gSys. */
struct SysHead
{
    u16 unk0;
    u16 unk2; // set to 0xFFFF when a screen starts
};

/* The screen's text window (window_obj_setup). */
struct ScreenWindow
{
    u8 filler0[0xA2];
    u16 unkA2;
};

/* The screen task run by child_states_obj_run_state (built by obj_init_screen, class gClassEb68,
   destroyed by obj_destroy_all). */
struct ChildStatesObj
{
    u8 filler0[0x14];
    void *unk14;                    // passed to set_flags_2_3 when the screen is destroyed
    struct VtB *vtbl;               // slot fn(this, 3) destroys it
    struct ObjA *list;              // third argument of grid_lines_obj_step_motion (obj_init_empty)
    struct GridLinesObj *controls;  // the player-steered pair
    void *region;                   // second argument of grid_lines_obj_step_motion
    void *group5005;                // create_obj_group_5005
    struct ObjB *childTask;         // task of class gClassEb80 that points back at the screen
    void *tween;                    // copied to its shadow every frame
    u8 filler34[0x38 - 0x34];
    void *window;                   // window_obj_setup
    struct HolderObj *counter;      // the TimeBar from obj_init_counter
    u8 filler40[0x6C - 0x40];
    void *group500B;                // create_obj_group_500b
    s32 timer;                      // timer_tick: fade-in (state 1) and fade-out (state 6)
    s16 scroll[0x100][2];           // BG3 HBlank scroll rows (x, y) for start_hblank_scroll_dma (gUnk_03001030)
    u32 state;                      // 0-7, see child_states_obj_run_state
    s32 unk478;
    s32 unk47C;
    s32 unk480;
    s32 result;                     // written to var 0x1CE1 when the screen ends (at least 20)
    s32 unk488;
    u32 wavePhase;                  // advanced by obj_update_children
    u32 flags;                      // 0x11: flag 0x1EE was unset; 2: flag 0x1EF; 8: reload scaled anims
};

extern u16 gUnk_02000050[];
void palette_fill(u32 v);
void slot_reset(u32 id);
void set_slot_target(u32 a, u32 b, u32 c);
void write_var(u16 id, u16 value);
u8 timer_tick(void *timer);
void obj_copy_pos_to_shadow(void *src);
void grid_lines_obj_step_motion(struct GridLinesObj *obj, void *region, void *list);
void child_states_obj_run_stage(void *obj);
void obj_run_phases(void *obj);
void obj_run_substates(void *obj);
void child_states_obj_state4_if_flag8(void *obj);
void obj_update_children(void *obj);


extern const u8 gClassEb68[];
void set_irq_callback(u32 kind, void *cb);
void free_if_bit0(void *ptr, u32 flags);
void free_if_bit0_b(void *ptr, u32 flags);
void heap_free_b(void *p);
void obj_run_children_free(void *obj, u32 flags);
void obj_run_children3_free(void *obj, u32 flags);
void window_destroy(void *win, u32 flags);
void obj_run_callbacks(void);
void set_flags_2_3(void *p);
void task_remove(void *node, u32 kind);

extern const u8 gHeapTagProjectile[];
extern const u8 gHeapTagCounterB[];
extern const s16 gCounterSpriteRecordByLang[];
extern u8 gSys[];
#define SYS_LANGUAGE 0x8C0 /* gSys[SYS_LANGUAGE]: the game's language, 0-4 */
void *heap_alloc2(u32 size, u32 a, const void *table, u32 c);
void *obj_init_big(void *obj, u32 first);
void obj_create_sprite_10(void *obj, u32 a, u32 kind, u32 b, u32 c, u32 d);
void obj_counter_step(struct TimeBar *bar);
void obj_copy_mode_fields(void *obj);
void update_obj_sprite_pos(void *obj, u32 camX, u32 camY);
void obj_load_record(void *obj, u32 a, s32 b, u32 c, u32 d);
s32 lerp_step_08164EE0(s32 a, s32 b, s32 steps, s32 t);

struct NodeAttr
{
    u8 b0 : 1;
    u8 mode : 2;
    u8 b3 : 1;
    u8 bit4 : 1;
    u8 hi3 : 3;
};


// The sprite of an orbiter (obj_node_update).
struct OrbiterSprite
{
    u8 filler0[4];
    u16 scaleX;
    u16 scaleY;
    u8 filler8[4];
    u16 rotation;
    u8 fillerE[4];
    u8 attr; // struct NodeAttr; 0x10: the animation has finished
};

// The object the orbiters circle (obj_node_update's owner).
struct OrbiterHub
{
    u8 filler0[0x14];
    s32 x;
    u8 filler18[4];
    s32 y;
    u8 filler20[0x50 - 0x20];
    u32 mode; // enum OrbiterHubMode
    s32 hitCountA;
    s32 hitCountB;
    s32 turnSpeed; // reversed each time an orbiter is hit
};

enum OrbiterHubMode
{
    ORBITER_HUB_ENDING = 2, // orbiters fade out or vanish
    ORBITER_HUB_FROZEN = 3, // orbiters stop moving
};

// An enemy circling its hub on an ellipse (built by obj_init_bullet).
struct Orbiter
{
    u32 phase;
    u8 filler4[4];
    struct Orbiter *next; // next node in the screen's object list
    struct VtA *vtable;
    struct OrbiterSprite *sprite;
    u8 filler14[4];
    struct PosXY pos;
    u8 filler24[0x6C - 0x24];
    s32 centerX;
    u8 filler70[4];
    s32 centerY;
    s32 baseAngle;
    u32 angle; // baseAngle plus the hub's turn
    s32 radiusX;
    s32 radiusY;
    u16 idleTime; // frames spent orbiting
    s16 hitTimer;
    s16 state; // enum OrbiterState
    s16 stateTimer;
    u16 unk90; // cleared by obj_init_bullet
    u16 shotMode;
    void *shotTarget;
    u16 hits; // after the first hit, the damaged animations are used
};

enum OrbiterState
{
    ORBITER_APPEAR = 0,    // grows in while it moves onto its orbit
    ORBITER_ORBIT = 1,
    ORBITER_HIT = 2,       // set from outside when it gets hit
    ORBITER_KNOCKED = 3,   // flies outward, leaving a trail
    ORBITER_CHARGE = 4,    // set by obj_init_fields_8c_load: fires after 30 frames
    ORBITER_FIRED = 5,     // waits for the firing animation to end
    ORBITER_FADE_OUT = 6,  // the hub ends: shrinks away
    ORBITER_GONE = 7,      // hidden for 120 frames
    ORBITER_REAPPEAR = 8,
};

extern const u8 gHeapTagRingShotSub[];
u8 obj_is_done(void *obj);
void set_slot_value(u32 id, s32 value);
u32 smoothstep_lerp(s32 start, s32 end, s32 steps, s32 step);
void obj_release_sprites(void *obj);
void obj_update_sprites(void *obj);
void child_states_obj_orbit_step(void *obj);
void obj_list_unlink(void *list, void *obj);
void *obj_init_sprite_offset(void *obj, void *src, s32 dx, s32 dz);

/* Tests a flag bit of a part's flag halfword. */
static inline u32 part_has_flag(struct GridPart *p, u16 mask)
{
    return p->flags6C & mask;
}

/* Sets flag bits of a part's flag halfword. */
static inline void part_set_flag(struct GridPart *p, u16 mask)
{
    p->flags6C |= mask;
}

/* Plays sound `id` at the current volume. */
static inline void play_sound(u32 id)
{
    set_slot_value(id, -1);
}

/* Clears flag bits of a part's flag halfword. */
static inline void part_clear_flag(struct GridPart *p, u32 mask)
{
    p->flags6C &= ~mask;
}

/* One frame of the player-steered part pair: unless input is locked (unk50), the d-pad gives this
   frame's step (gKeyStepTable), A/B turn the pair (by 2, or by 4 on their own while a part's
   counter runs), and a new R or L press fires a projectile from the first or second part when it
   is active. Then the angle's sine/cosine go to both parts, the pair is moved and clamped to the
   region, the parts' scripts run and obj_place_pair lays them out (moved: anything changed). */
void grid_lines_obj_step_motion(struct GridLinesObj *obj, void *region, void *list)
{
    u16 *keys = gUnk_03000374; /* [0] held, [1] newly pressed */
    u32 moved;
    s32 stepY;
    u32 turn;
    s32 stepX;
    u32 dpad;
    struct ProjObj *proj;
    struct GridPart *partA;
    struct GridPart *partB;
    s32 sinValue;
    s32 cosValue;

    moved = 0;
    turn = 0;
    stepY = 0;
    stepX = 0;
    if (obj->unk50 == 0)
    {
        if ((keys[0] & (DPAD_RIGHT | DPAD_LEFT | DPAD_UP | DPAD_DOWN)) != 0)
        {
            dpad = (keys[0] >> 4) & 0xF;
            stepX = gKeyStepTable[dpad << 1];
            stepY = (gKeyStepTable + 1)[dpad << 1];
        }
        if (obj->unk0->ctr6E + obj->unk4->ctr6E > 0)
        {
            if (obj->unk0->ctr6E != 0)
            {
                turn = 4;
            }
            if (obj->unk4->ctr6E != 0)
            {
                turn -= 4;
            }
        }
        else
        {
            if ((keys[0] & B_BUTTON) != 0)
            {
                turn = 2;
            }
            if ((keys[0] & A_BUTTON) != 0)
            {
                turn -= 2;
            }
        }
        if (stepX != 0 || stepY != 0 || turn != 0)
        {
            moved = 1;
        }
        if ((keys[1] & R_BUTTON) && part_has_flag(obj->unk0, 1))
        {
            proj = obj_init_projectile(heap_alloc2(0x84, 0, gHeapTagProjectile, 0), &obj->unk0->pos18, &obj->pos14, 1);
            list_insert(list, proj);
            obj_set_speed_from(proj, obj->unk0);
        }
        else
        {
            if ((keys[1] & L_BUTTON) && part_has_flag(obj->unk4, 1))
            {
                proj = obj_init_projectile(heap_alloc2(0x84, 0, gHeapTagProjectile, 0), &obj->unk4->pos18, &obj->pos14, 1);
                list_insert(list, proj);
                obj_set_speed_from(proj, obj->unk4);
            }
        }
    }
    obj->unk2C = (obj->unk2C + turn) & 0xFF;
    partA = obj->unk0;
    partB = obj->unk4;
    sinValue = gSineTable[obj->unk2C & 0xFF] / 0x40;
    obj->unk30 = sinValue;
    partB->unk74 = sinValue;
    partA->unk74 = sinValue;
    cosValue = gCosineTable[obj->unk2C & 0xFF] / 0x40;
    obj->unk34 = cosValue;
    partB->unk78 = cosValue;
    partA->unk78 = cosValue;
    obj->vel20.x = stepX;
    obj->vel20.y = stepY;
    obj_clamp_pos(region, &obj->pos14, &obj->vel20);
    obj_copy_mode_fields(obj->unk0);
    obj_script_step(obj->unk0);
    obj_copy_mode_fields(obj->unk4);
    obj_script_step(obj->unk4);
    obj_place_pair(obj, moved);
}

/* Sets up a shot (class Ebb8) at src aimed at dst, with 120 frames to live. A player shot
 * (fromPlayer != 0) uses sprite 7, flies at 9/8 of a unit per frame and starts one step ahead
 * of src; an enemy shot uses sprite 9 and flies at 13/16 of a unit. Returns obj. */
struct ProjObj *obj_init_projectile(struct ProjObj *obj, struct PosXY *src, struct PosXY *dst, u32 fromPlayer)
{
    s32 dx;
    s32 dy;
    u32 angle;
    s32 sinValue;
    s32 cosValue;

    obj_init_big(obj, 5);
    obj->unkC = (void *)gClassEbb8;
    dx = (s32)((u32)(dst->x - src->x) << 8) >> 16;
    dy = (s32)((u32)(dst->y - src->y) << 8) >> 16;
    angle = ((u32)arc_tan2(dx, dy) << 16) >> 24;
    obj->unk7C = angle;
    sinValue = gSineTable[angle] / 0x40;
    cosValue = gCosineTable[angle] / 0x40;
    obj->unk74 = 0;
    obj->unk80 = 120;
    if (fromPlayer != 0)
    {
        obj_create_sprite_10(obj, 4, 0x5006, 0, 7, 2);
        obj->unk6C = 1;
        obj->unk70 = (cosValue * 9) >> 3;
        obj->unk78 = (sinValue * 9) >> 3;
        obj_set_fields_18(obj, src->x + obj->unk70, 0, src->y + obj->unk78);
    }
    else
    {
        obj_create_sprite_10(obj, 4, 0x5006, 0, 9, 2);
        obj->unk6C = fromPlayer;
        obj->unk70 = (cosValue * 0xD0) >> 8;
        obj->unk78 = (sinValue * 0xD0) >> 8;
    }
    return obj;
}

void triple_add(void *dst, void *src);
u8 obj_near_mark(void *obj, void *other);
u8 obj_check_contact(struct ProjObj *obj, struct GridPart *target);
/* One frame of a shot: moves it, then by state. Enemy shots (PROJ_ENEMY) check the pair's two parts;
   player shots (PROJ_PLAYER) bounce off the pair's line and turn into PROJ_REFLECT, which hits orbiters
   (PROJ_REFLECT_WIDE uses a wider hit radius). The shot then fades (PROJ_VANISH, PROJ_FADE) or stops on a
   hit (PROJ_HIT, PROJ_HIT_FADE), and is unlinked from the orbiter list when it is done. */
void obj_line_bounce_step(struct ProjObj *shot, struct GridLinesObj *pair, void *orbiterList)
{
    struct Orbiter *orbiter;
    s32 dx;
    s32 dy;
    s32 distSq;
    s32 relX;
    s32 relY;
    s32 proj;
    s32 cross;
    s32 dist;
    s32 insideSegment;

    triple_add(&shot->pos18, &shot->unk70);
    switch (shot->unk6C)
    {
    case PROJ_ENEMY:
        if (!obj_near_mark(shot, pair->unk0))
            obj_near_mark(shot, pair->unk4);
        if (--shot->unk80 <= 0)
            shot->unk6C = PROJ_VANISH;
        break;
    case PROJ_PLAYER:
        dx = (pair->lineB.x - pair->lineA.x) >> 8;
        dy = (pair->lineB.y - pair->lineA.y) >> 8;
        distSq = dx * dx + dy * dy;
        relX = (shot->pos18.x - pair->lineA.x) >> 8;
        relY = (shot->pos18.y - pair->lineA.y) >> 8;
        proj = relX * dx + relY * dy;
        if (distSq < proj)
        {
            relX = (pair->lineB.x - shot->pos18.x) >> 8;
            relY = (pair->lineB.y - shot->pos18.y) >> 8;
            proj = relX * dx + relY * dy;
        }
        if (proj < 0)
        {
            dist = ((s32 (*)(s32))gMathRoutines)(relX * relX + relY * relY);
            insideSegment = 0;
        }
        else
        {
            dist = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(
                (cross = relX * dy - relY * dx) < 0 ? -cross : cross, ((s32 (*)(s32))gMathRoutines)(distSq));
            insideSegment = 1;
        }
        if (dist <= 3)
        {
            set_slot_value(0x36, -1);
            shot->unk80 = 120;
            obj_load_record(shot->unk10, 8, 0, 0, 0);
            obj_load_record(pair->unk8->sprite, 0, 0, 0, 0);
            ((struct NodeAttr *)&pair->unk8->sprite->unk12)->mode = 1;
            dx = pair->lineB.x - pair->lineA.x;
            dy = pair->lineB.y - pair->lineA.y;
            proj = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)((shot->unk70 * dx + shot->unk78 * dy) << 4,
                                                              (dx * dx + dy * dy) >> 8);
            dx = (((dx * proj) >> 12) - shot->unk70) << 1;
            dy = (((dy * proj) >> 12) - shot->unk78) << 1;
            if (insideSegment)
            {
                shot->unk70 += dx;
                shot->unk78 += dy;
            }
            else
            {
                shot->unk70 = -shot->unk70;
                shot->unk78 = -shot->unk78;
            }
            shot->unk70 += pair->vel20.x >> 1;
            shot->unk78 += pair->vel20.y >> 1;
            shot->unk6C = PROJ_REFLECT;
        }
        else if (dist <= 6)
        {
            if (!obj_check_contact(shot, pair->unk0))
                obj_check_contact(shot, pair->unk4);
        }
        if (--shot->unk80 <= 0)
            shot->unk6C = PROJ_VANISH;
        break;
    case PROJ_REFLECT:
        for (orbiter = *(struct Orbiter **)orbiterList; orbiter != NULL; orbiter = orbiter->next)
        {
            if (orbiter->phase == 3)
            {
                dx = (shot->pos18.x - orbiter->pos.x) >> 8;
                dy = (shot->pos18.y - orbiter->pos.y) >> 8;
                distSq = dx * dx + dy * dy;
                if (orbiter->hits > 1)
                {
                    if (distSq < 10 * 10)
                    {
                        orbiter->phase = 4;
                        orbiter->state = ORBITER_HIT;
                        shot->unk80 = 120;
                        shot->unk6C = PROJ_HIT;
                        break;
                    }
                }
                else
                {
                    if (distSq < 18 * 18)
                    {
                        orbiter->phase = 4;
                        orbiter->state = ORBITER_HIT;
                        shot->unk80 = 120;
                        shot->unk6C = PROJ_HIT;
                        break;
                    }
                }
            }
        }
        if (--shot->unk80 <= 0)
            shot->unk6C = PROJ_VANISH;
        break;
    case PROJ_REFLECT_WIDE:
        for (orbiter = *(struct Orbiter **)orbiterList; orbiter != NULL; orbiter = orbiter->next)
        {
            if (orbiter->phase == 3)
            {
                dx = (shot->pos18.x - orbiter->pos.x) >> 8;
                dy = (shot->pos18.y - orbiter->pos.y) >> 8;
                distSq = dx * dx + dy * dy;
                if (orbiter->hits > 1)
                {
                    if (distSq < 12 * 12)
                    {
                        orbiter->phase = 4;
                        orbiter->state = ORBITER_HIT;
                        shot->unk80 = 120;
                        shot->unk6C = PROJ_HIT;
                        break;
                    }
                }
                else
                {
                    if (distSq < 24 * 24)
                    {
                        orbiter->phase = 4;
                        orbiter->state = ORBITER_HIT;
                        shot->unk80 = 120;
                        shot->unk6C = PROJ_HIT;
                        break;
                    }
                }
            }
        }
        if (--shot->unk80 <= 0)
            shot->unk6C = PROJ_VANISH;
        break;
    case PROJ_VANISH:
        shot->unk80 = 0;
        shot->unk6C = PROJ_FADE;
    case PROJ_FADE:
        if (++shot->unk80 > 9)
            goto destroy;
        shot->unk10->unk4 = shot->unk10->unk6 = smoothstep_lerp(0x100, 0x10, 10, shot->unk80);
        break;
    case PROJ_HIT:
        shot->unk78 = 0;
        shot->unk70 = 0;
        shot->unk80 = 0;
        shot->unk6C = PROJ_HIT_FADE;
    case PROJ_HIT_FADE:
        if (++shot->unk80 > 19)
        {
        destroy:
            obj_list_unlink(orbiterList, shot);
            if (shot != NULL)
                ((struct VtA *)shot->unkC)->fn((u8 *)shot + ((struct VtA *)shot->unkC)->thisOff, 3);
            return;
        }
        shot->unk10->unk4 = shot->unk10->unk6 = smoothstep_lerp(0x200, 0x10, 20, shot->unk80);
        break;
    }
}

/*
 * A shot against a grid part. If the part is not cooling down (ctr6E == 0) and the shot is within range, the
 * contact counts: flag 1 on the part reflects the shot (sound 0x4C, it flies off at the part's angle, state 3);
 * with neither flag 1 nor 2 the part is hit (slot 0x50, cooldown 0x3C, flag 8, state 6). Returns 1 on contact.
 */
u8 obj_check_contact(struct ProjObj *shot, struct GridPart *target)
{
    s32 dx;
    s32 dy;
    s32 angle;

    if (target->ctr6E == 0) {
        dx = shot->pos18.x - target->pos18.x;
        dy = shot->pos18.y - target->pos18.y;
        if ((dx * dx + dy * dy) >> 8 <= 0x30FF) {
            if (!part_has_flag(target, 1)) {
                if (!part_has_flag(target, 2)) {
                    set_slot_value(0x50, -1);
                    target->ctr6E = 0x3C;
                    part_set_flag(target, 8);
                    shot->unk6C = 6;
                }
            } else {
                part_clear_flag(target, 1);
                play_sound(0x4C);
                shot->unk80 = 0x78;
                obj_load_record(shot->unk10, 0xB, 0, 0, 0);
                angle = target->unk7C;
                shot->unk70 = -angle * (target->unk78 >> 3);
                shot->unk78 = angle * (target->unk74 >> 3);
                shot->unk6C = 3;
            }
            return 1;
        }
    }
    return 0;
}
// Sets up an orbiter (class Eba8) circling (centerX, centerY) on an ellipse with radii radiusX,
// radiusY at the given angle: it starts at twice the radius and moves onto its orbit over
// moveTime + 60 frames, at double size, in the ORBITER_APPEAR state.
struct Orbiter *obj_init_bullet(struct Orbiter *obj, u32 centerX, u32 centerY, u32 angle, s32 radiusX, s32 radiusY, s32 moveTime)
{
    u8 one = 1;
    s32 orbitX;
    s32 orbitY;
    s32 startX;
    s32 startY;
    struct OrbiterSprite *sprite;

    obj_init_big(obj, 3);
    obj->vtable = (struct VtA *)gClassEba8;
    obj_create_sprite_10(obj, 4, 0x5006, 0, 5, 2);
    ((struct NodeAttr *)&obj->sprite->attr)->bit4 = 1;
    sprite = obj->sprite;
    sprite->scaleY = 0x200;
    sprite->scaleX = 0x200;
    obj->stateTimer = 0;
    obj->hitTimer = 0;
    obj->angle = angle;
    obj->baseAngle = angle;
    obj->radiusX = radiusX;
    obj->radiusY = radiusY;
    obj->unk90 = 0;
    obj->hits = 0;
    obj->idleTime = rand_scaled(0, 0x80);
    triple_set(&obj->centerX, centerX, 0, centerY);
    startX = centerX + (((gSineTable[angle & 0xFF] / 0x40) * radiusX) << 1);
    startY = (((gCosineTable[angle & 0xFF] / 0x40) * radiusY) << 1) + centerY;
    obj_set_fields_18(obj, startX, 0, startY);
    orbitX = centerX + (gSineTable[angle & 0xFF] / 0x40) * radiusX;
    orbitY = (gCosineTable[angle & 0xFF] / 0x40) * radiusY + centerY;
    obj_setup_slot(obj, orbitX, 0, orbitY, moveTime + 60, one);
    obj_set_table_44(obj, gObjScript08217b64);
    obj->state = ORBITER_APPEAR;
    return obj;
}

// Per-frame update of an orbiter: runs its state machine (appear, orbit, charge and
// fire at shotTarget, get hit and knocked out, reappear, fade out when the hub ends)
// and turns its sprite to face the hub. Returns 1 while it is orbiting, 0 otherwise
// (also when it destroyed itself).
u32 obj_node_update(struct Orbiter *obj, struct OrbiterHub *hub, u32 turn, void *list)
{
    struct ProjObj *proj;
    struct OrbiterSprite *sprite;
    void *trail;
    u32 hubMode;
    s32 scale;
    u8 zeroFlag = 0;
    u8 oneFlag = 1;

    obj->angle = (turn + obj->baseAngle) & 0xFF;
    obj_copy_mode_fields(obj);
    obj_script_step(obj);
    switch (obj->state)
    {
    case ORBITER_APPEAR:
        if (obj_is_done(obj))
        {
            set_slot_value(0x120, -1);
            obj->phase = 3;
            obj->state = ORBITER_ORBIT;
            sprite = obj->sprite;
            sprite->scaleY = 0x100;
            sprite->scaleX = 0x100;
        }
        else
        {
            scale = smoothstep_lerp(0x200, 0x100, 60, obj->stateTimer);
            sprite = obj->sprite;
            sprite->scaleY = scale;
            sprite->scaleX = scale;
            obj->stateTimer++;
        }
        break;
    case ORBITER_ORBIT:
        hubMode = hub->mode;
        if (hubMode == ORBITER_HUB_ENDING)
        {
            obj->state = ORBITER_FADE_OUT;
            obj->phase = 4;
        }
        else if (hubMode != ORBITER_HUB_FROZEN)
        {
            obj->idleTime++;
            child_states_obj_orbit_step(obj);
        }
        break;
    case ORBITER_CHARGE:
        hubMode = hub->mode;
        if (hubMode == ORBITER_HUB_ENDING)
        {
            obj_list_unlink(list, obj);
            if (obj != 0)
                obj->vtable->fn((u8 *)obj + obj->vtable->thisOff, 3);
            return 0;
        }
        if (hubMode != ORBITER_HUB_FROZEN)
            child_states_obj_orbit_step(obj);
        if (++obj->stateTimer > 29)
        {
            proj = obj_init_projectile(heap_alloc2(0x84, 0, gHeapTagProjectile, 0), &obj->pos, obj->shotTarget, obj->shotMode);
            list_insert(list, proj);
            if (obj->hits > 1)
            {
                obj_set_fields_18(proj, obj->pos.x + (proj->unk70 << 3), 0, obj->pos.y + (proj->unk78 << 3));
                obj_load_record(obj->sprite, 0x11, 0, 0, 0);
            }
            else
            {
                obj_set_fields_18(proj, obj->pos.x + (proj->unk70 << 4), 0, obj->pos.y + (proj->unk78 << 4));
                obj_load_record(obj->sprite, 5, 0, 0, 0);
            }
            ((struct NodeAttr *)&obj->sprite->attr)->mode = 1;
            obj->state = ORBITER_FIRED;
        }
        break;
    case ORBITER_FIRED:
        hubMode = hub->mode;
        if (hubMode == ORBITER_HUB_ENDING)
        {
            obj_list_unlink(list, obj);
            if (obj != 0)
                obj->vtable->fn((u8 *)obj + obj->vtable->thisOff, 3);
            return 0;
        }
        if (hubMode != ORBITER_HUB_FROZEN)
            child_states_obj_orbit_step(obj);
        if (obj->sprite->attr & 0x10)
        {
            obj->idleTime = rand_scaled(0, 0x80);
            if (obj->hits > 1)
                obj_load_record(obj->sprite, 0x11, 0, 0, 0);
            else
                obj_load_record(obj->sprite, 5, 0, 0, 0);
            ((struct NodeAttr *)&obj->sprite->attr)->bit4 = 1;
            obj->state = ORBITER_ORBIT;
        }
        break;
    case ORBITER_HIT:
        set_slot_value(0x40, -1);
        hub->turnSpeed = -hub->turnSpeed;
        hub->hitCountA++;
        hub->hitCountB++;
        if (obj->hits > 1)
            obj_load_record(obj->sprite, 0x12, 0, 0, 0);
        else
            obj_load_record(obj->sprite, 6, 0, 0, 0);
        // Fly out to twice the orbit's radius over 60 frames.
        obj_setup_slot(obj, obj->centerX + (((gSineTable[obj->angle & 0xFF] / 0x40) * obj->radiusX) << 1), 0,
                       obj->centerY + (((gCosineTable[obj->angle & 0xFF] / 0x40) * obj->radiusY) << 1), 60, zeroFlag);
        obj->state = ORBITER_KNOCKED;
        obj->hits++;
        /* fall through */
    case ORBITER_KNOCKED:
        if (++obj->hitTimer > 59)
        {
            obj->stateTimer = 0;
            obj_release_sprites(obj);
            obj->state = ORBITER_GONE;
        }
        else if ((obj->hitTimer & 7) == 1)
        {
            trail = heap_alloc2(0x6C, 1, gHeapTagRingShotSub, 0);
            list_insert(list, obj_init_sprite_offset(trail, &obj->pos, (gSineTable[obj->angle & 0xFF] / 0x40) << 3,
                                                     (gCosineTable[obj->angle & 0xFF] / 0x40) << 3));
        }
        break;
    case ORBITER_FADE_OUT:
        if (++obj->hitTimer > 59)
        {
            obj_list_unlink(list, obj);
            if (obj != 0)
                obj->vtable->fn((u8 *)obj + obj->vtable->thisOff, 3);
            return 0;
        }
        scale = smoothstep_lerp(0x100, 0x10, 60, obj->hitTimer);
        sprite = obj->sprite;
        sprite->scaleY = scale;
        sprite->scaleX = scale;
        break;
    case ORBITER_GONE:
        if (hub->mode == ORBITER_HUB_ENDING)
        {
            obj_list_unlink(list, obj);
            if (obj != 0)
                obj->vtable->fn((u8 *)obj + obj->vtable->thisOff, 3);
            return 0;
        }
        if (++obj->stateTimer > 119)
        {
            obj->hitTimer = 0;
            obj->stateTimer = 0;
            obj->state = ORBITER_REAPPEAR;
        }
        break;
    case ORBITER_REAPPEAR:
        if (hub->mode == ORBITER_HUB_ENDING)
        {
            obj_list_unlink(list, obj);
            if (obj != 0)
                obj->vtable->fn((u8 *)obj + obj->vtable->thisOff, 3);
            return 0;
        }
        obj->idleTime = rand_scaled(0, 0x80);
        obj_update_sprites(obj);
        if (obj->hits > 1)
            obj_load_record(obj->sprite, 0x11, 0, 0, 0);
        else
            obj_load_record(obj->sprite, 5, 0, 0, 0);
        ((struct NodeAttr *)&obj->sprite->attr)->bit4 = 1;
        // Start at twice the orbit's radius and move back onto it over 60 frames.
        obj_set_fields_18(obj, obj->centerX + (((gSineTable[obj->angle & 0xFF] / 0x40) * obj->radiusX) << 1), 0,
                          obj->centerY + (((gCosineTable[obj->angle & 0xFF] / 0x40) * obj->radiusY) << 1));
        obj_setup_slot(obj, obj->centerX + (gSineTable[obj->angle & 0xFF] / 0x40) * obj->radiusX, 0,
                       obj->centerY + (gCosineTable[obj->angle & 0xFF] / 0x40) * obj->radiusY, 60, oneFlag);
        obj->state = ORBITER_APPEAR;
        break;
    }
    obj->sprite->rotation = arc_tan2((s32)((hub->y - obj->pos.y) << 8) >> 16,
                                     (s32)((hub->x - obj->pos.x) << 8) >> 16);
    if (obj->state == ORBITER_ORBIT)
        return 1;
    return 0;
}

/* Creates the time bar: its icon (animation 0xE) at y 0xA0 and the current language's label at
   x 0xE0, y 0xA0 (positions in 8.8 fixed point), with 0x1C20 frames to fill, and places them. */
struct TimeBar *obj_init_counter(struct TimeBar *bar)
{
    bar->icon = obj_init_big(heap_alloc2(0x6C, 0, gHeapTagProjectile, 0), 0);
    obj_create_sprite_10(bar->icon, 4, 0x5006, 0, 0xE, 2);
    bar->icon->y = 0xA0 << 8;
    bar->label = obj_init_big(heap_alloc2(0x6C, 0, gHeapTagCounterB, 0), 0);
    obj_create_sprite_10(bar->label, 4, 0x5006, 0, gCounterSpriteRecordByLang[gSys[SYS_LANGUAGE]], 2);
    bar->label->x = 0xE0 << 8;
    bar->label->y = 0xA0 << 8;
    bar->boostFrames = 0;
    bar->elapsed = 0;
    bar->limit = 0x1C20; /* 2 minutes at 60 frames a second */
    obj_counter_step(bar);
    return bar;
}

/* One frame of the time bar (see obj_init_counter): until it is full, time runs on by 4 frames
   while boostFrames last (the icon on its fast animation 0x14), else by 1 (animation 0xE), and the
   icon moves from x 0x10 to 0xE0 with it. Then the icon and the label are placed. */
void obj_counter_step(struct TimeBar *bar)
{
    s32 boost;
    s32 elapsed;
    u16 *animMode;
    u16 mode;

    obj_copy_mode_fields(bar->icon);
    elapsed = bar->elapsed;
    if (elapsed < bar->limit)
    {
        boost = bar->boostFrames;
        if (boost != 0)
        {
            bar->boostFrames = boost - 1;
            bar->elapsed = elapsed + 4;
            animMode = &bar->icon->animMode;
            boost = 1;
        }
        else
        {
            bar->elapsed = elapsed + 1;
            animMode = &bar->icon->animMode;
        }
        // 1 while boosted, else 0
        *animMode = boost;
        bar->icon->x = lerp_step_08164EE0(0x1000, 0xE000, bar->limit, bar->elapsed);
    }
    else
    {
        bar->icon->animMode = 0;
    }
    if (bar->icon->animMode != bar->icon->prevAnimMode)
    {
        mode = bar->icon->animMode;
        switch (mode)
        {
        case 0:
            obj_load_record(bar->icon->sprite, 0xE, 0, 0, mode);
            break;
        case 1:
            obj_load_record(bar->icon->sprite, 0x14, 0, 0, 0);
            break;
        }
    }
    update_obj_sprite_pos(bar->icon, 0, 0);
    bar->icon->sprite->unkE = 0;
    update_obj_sprite_pos(bar->label, 0, 0);
    bar->label->sprite->unkE = 4;
}

void obj_clamp_pos(void *region, struct PosXY *pos, struct PosXY *vel)
{
    s32 retried;
    s32 x, y;
    s32 dx, dy;
    s32 d;

    retried = 0;
    for (;;)
    {
        x = pos->x + vel->x;
        y = pos->y + vel->y;
        if (vel->x < 0 && vel->y == 0)
        {
            if (y <= 0x6FFF)
            {
                if (x <= 0x6FFF)
                {
                    dx = x - 0x5800;
                    dy = pos->y - 0x5800;
                    if (dx + dy <= 0x17FE)
                    {
                        if (retried != 0)
                        {
                            x = 0x6FFF - dy;
                        }
                        else
                        {
                            vel->x = gKeyStepTable[20];
                            vel->y = gKeyStepTable[21];
                            retried = 1;
                            continue;
                        }
                    }
                }
            }
            else if (y > 0x8FFF && x <= 0x6FFF)
            {
                dx = x - 0x5800;
                d = 0x9000;
                dy = pos->y - d;
                if (pos->y < -0x9000)
                    d = 0;
                if (dx < dy)
                {
                    if (retried != 0)
                    {
                        x = pos->y - 0x3800;
                    }
                    else
                    {
                        vel->x = gKeyStepTable[12];
                        vel->y = gKeyStepTable[13];
                        retried = 1;
                        continue;
                    }
                }
            }
        }
        else if (vel->x > 0 && vel->y == 0)
        {
            if (y <= 0x6FFF)
            {
                if (x > 0x8FFF)
                {
                    dx = x - 0x9000;
                    dy = y - 0x5800;
                    if (dx > dy)
                    {
                        if (retried != 0)
                        {
                            x = y + 0x3800;
                        }
                        else
                        {
                            vel->x = gKeyStepTable[18];
                            vel->y = gKeyStepTable[19];
                            retried = 1;
                            continue;
                        }
                    }
                }
            }
            else if (y > 0x8FFF && x > 0x8FFF)
            {
                dx = x - 0x9000;
                dy = y - 0x9000;
                if (dx + dy > 0x17FF)
                {
                    if (retried != 0)
                    {
                        x = 0xA7FF - dy;
                    }
                    else
                    {
                        vel->x = gKeyStepTable[10];
                        vel->y = gKeyStepTable[11];
                        retried = 1;
                        continue;
                    }
                }
            }
        }
        else if (vel->y < 0 && vel->x == 0)
        {
            if (x <= 0x6FFF)
            {
                if (y <= 0x6FFF)
                {
                    dx = x - 0x5800;
                    dy = y - 0x5800;
                    if (dx + dy <= 0x17FE)
                    {
                        if (retried != 0)
                        {
                            y = 0x6FFF - dx;
                        }
                        else
                        {
                            vel->x = gKeyStepTable[10];
                            vel->y = gKeyStepTable[11];
                            retried = 1;
                            continue;
                        }
                    }
                }
            }
            else if (x > 0x8FFF && y <= 0x6FFF)
            {
                dx = x - 0x9000;
                dy = y - 0x5800;
                if (dx > dy)
                {
                    if (retried != 0)
                    {
                        y = x - 0x3800;
                    }
                    else
                    {
                        vel->x = gKeyStepTable[12];
                        vel->y = gKeyStepTable[13];
                        retried = 1;
                        continue;
                    }
                }
            }
        }
        else if (vel->y > 0 && vel->x == 0)
        {
            if (x <= 0x6FFF)
            {
                if (y > 0x8FFF)
                {
                    dx = x - 0x5800;
                    dy = y - 0x9000;
                    if (dx < dy)
                    {
                        if (retried != 0)
                        {
                            y = x + 0x3800;
                        }
                        else
                        {
                            vel->x = gKeyStepTable[18];
                            vel->y = gKeyStepTable[19];
                            retried = 1;
                            continue;
                        }
                    }
                }
            }
            else if (x > 0x8FFF && y > 0x8FFF)
            {
                dx = x - 0x9000;
                dy = y - 0x9000;
                if (dx + dy > 0x17FF)
                {
                    if (retried != 0)
                    {
                        y = 0xA7FF - dx;
                    }
                    else
                    {
                        vel->x = gKeyStepTable[20];
                        vel->y = gKeyStepTable[21];
                        retried = 1;
                        continue;
                    }
                }
            }
        }
        else if (vel->x < 0 && vel->y < 0)
        {
            if (x <= 0x6FFF && y <= 0x6FFF)
            {
                dx = x - 0x5800;
                dy = y - 0x5800;
                if (dx + dy <= 0x17FE)
                {
                    d = ((0x17FF - dy - dx) >> 1) + 0x5800;
                    x = dx + d;
                    y = dy + d;
                }
            }
        }
        else if (vel->x > 0 && vel->y > 0)
        {
            if (x > 0x8FFF && y > 0x8FFF)
            {
                dx = x - 0x9000;
                dy = y - 0x9000;
                if (dx + dy > 0x17FF)
                {
                    d = ((0x17FF - dy - dx) >> 1) + 0x9000;
                    x = dx + d;
                    y = dy + d;
                }
            }
        }
        else if (vel->x < 0 && vel->y > 0)
        {
            if (x <= 0x6FFF && y > 0x8FFF)
            {
                dx = x - 0x5800;
                dy = y - 0x9000;
                if (dx < dy)
                {
                    d = ((dy - dx) >> 1) + dx;
                    x = d + 0x5800;
                    y = d + 0x9000;
                }
            }
        }
        else if (vel->x > 0 && vel->y < 0)
        {
            if (x > 0x8FFF && y <= 0x6FFF)
            {
                dx = x - 0x9000;
                dy = y - 0x5800;
                if (dx > dy)
                {
                    d = ((dx - dy) >> 1) + dy;
                    x = d + 0x9000;
                    y = d + 0x5800;
                }
            }
        }
        break;
    }
    if (x < 0x5800)
        x = 0x5800;
    if (x > 0xA7FF)
        x = 0xA7FF;
    if (y < 0x5800)
        y = 0x5800;
    if (y > 0xA7FF)
        y = 0xA7FF;
    pos->x = x;
    pos->y = y;
}

void task_insert(void *node, u8 kind, const void *tag);
void timer_init_default(void *timer);
void timer_set(void *timer, u32 limit);
void anim_task_start(void *task, u32 prio, const void *data, u32 mode, u32 duration);
void tween_groups_set_flag_bit(u16 index, u8 value);
u16 read_var(u16 id);
u8 get_flag_bit(u32 id);
u32 lookup_or_alloc_13b4(u32 bank, u32 id, s32 size, u32 reuse);
void lookup_or_alloc_14b8(u32 bank, u32 id, s32 size, u32 reuse);
u32 find_or_alloc_obj_slots(u32 a, u32 b, u32 c, u32 d, u32 e, void *f, s32 g);
void *obj_init_empty(void *obj);
void *window_obj_setup(void *obj, u32 layer, u32 charBlock, u32 screenBlock, u32 palette);
void *create_obj_group_5005(void *obj);
void *create_obj_group_500b(void *obj);
void vram_load_packed(const void *src, void *dst);
void *create_obj_group_main(void *group, void *list, s32 x, s32 y, s32 z);
void *obj_clear(void *obj, u16 flags);
void start_hblank_scroll_dma(void);
extern const u8 gAnimTaskTag[];
extern const u8 gHeapTagScreenEmpty[];
extern const u8 gHeapTagScreenObj[];
extern const u8 gHeapTagScreenTask[];
extern const u8 gClassEb80[];
extern const u8 gHeapTagScreenGroup5005[];
extern const u8 gHeapTagScreenSlot[];
extern const u8 gHeapTagScreenCounter[];
extern const u8 gHeapTagScreenGroup500b[];
extern const u8 gHeapTagScreenGroupMain[];
extern const u8 gTerrainTilesRocksRipples08216e6f[];
extern const u8 gGridScreenMap7000[];
extern const u8 gGridScreenMap7800[];
extern const u8 gUnidentifiedGlyphStrip08217acd[];
extern const u8 gUnidentifiedGlyphStrip08217a77[];
extern u16 gUnk_02000080[];
extern u16 gUnk_0200000C[];
extern void *gUnk_03001030;
struct ChildStatesObj *obj_init_screen(struct ChildStatesObj *screen, u8 prio, const void *tag)
{
    u32 slots;
    struct ObjB *task;
    u16 *reg;
    u8 *sys;
    u16 winPrio;
    s32 i;

    task_insert(screen, prio, tag);
    screen->vtbl = (void *)gClassEb68;
    timer_init_default(&screen->timer);
    timer_set(&screen->timer, 0x20);
    anim_task_start(heap_alloc2(0x24, 0, gAnimTaskTag, 0), 8, gAnimTaskTag, 0, 0x20);
    screen->state = 0;
    screen->unk478 = 0;
    screen->unk47C = 0;
    screen->result = 0;
    screen->flags = 0;
    screen->wavePhase = 0;
    screen->unk480 = 0;
    screen->unk488 = 20;
    tween_groups_set_flag_bit(0x1EB, 0);
    write_var(0x1CDB, 0);
    screen->result = read_var(0x1CE1);
    if (screen->result < 20)
        screen->result = 20;
    if (!get_flag_bit(0x1EE))
    {
        tween_groups_set_flag_bit(0x1EE, 1);
        screen->flags |= 0x11;
    }
    if (get_flag_bit(0x1EF))
        screen->flags |= 2;
    lookup_or_alloc_13b4(4, 0x5006, -1, 1);
    lookup_or_alloc_14b8(4, 0x5006, -1, 1);
    find_or_alloc_obj_slots(4, 0x5006, 0, 0, 0, &slots, -1);
    lookup_or_alloc_13b4(3, 0x415A, -1, 1);
    lookup_or_alloc_14b8(3, 0x415A, -1, 1);
    find_or_alloc_obj_slots(3, 0x40CF, 0, 0, 0, &slots, -1);
    screen->list = obj_init_empty(heap_alloc2(0x10, 0, gHeapTagScreenEmpty, 0));
    {
        void *window = window_obj_setup(heap_alloc2(0xA4, 0, gHeapTagScreenObj, 0), 1, 2, 0x17, 0xD);
        screen->window = window;
        winPrio = 0x6F;
        *(u16 *)((u8 *)window + 0xA2) = winPrio;
    }
    task = heap_alloc2(0x24, 0, gHeapTagScreenTask, 0);
    task_insert(task, 8, gHeapTagScreenTask);
    task->vt = (void *)gClassEb80;
    task->unk20 = 0;
    task->unk1C = 0;
    screen->childTask = task;
    task->owner = screen;
    screen->group5005 = create_obj_group_5005(heap_alloc2(0x10, 0, gHeapTagScreenGroup5005, 0));
    screen->region = heap_alloc2(4, 0, gHeapTagScreenSlot, 0);
    screen->counter = (struct HolderObj *)obj_init_counter(heap_alloc2(0x14, 0, gHeapTagScreenCounter, 0));
    screen->group500B = create_obj_group_500b(heap_alloc2(0x10, 0, gHeapTagScreenGroup500b, 0));
    vram_load_packed(gTerrainTilesRocksRipples08216e6f, (void *)0x06000000);
    vram_load_packed(gGridScreenMap7000, (void *)0x06007000);
    vram_load_packed(gGridScreenMap7800, (void *)0x06007800);
    if ((gSys[0x888] & 6) == 2)
        vram_load_packed(gUnidentifiedGlyphStrip08217acd, gUnk_02000080);
    else
        vram_load_packed(gUnidentifiedGlyphStrip08217a77, gUnk_02000080);
    reg = gUnk_0200000C;
    *reg = 0x2E02;
    reg++;
    *reg = 0x2F03;
    reg -= 7;
    *reg = 0x1E40;
    screen->controls = create_obj_group_main(heap_alloc2(0x60, 0, gHeapTagScreenGroupMain, 0), screen->list,
                                             0x8000, 0, 0x8000);
    screen->tween = obj_clear(heap_alloc2(0x30, 0, gHeapTagScreenGroup500b, 0), 4);
    obj_update_children(screen);
    for (i = 0; i < 0x100; i++)
    {
        s32 value;
        s32 sinValue;

        value = gSineTable[(i * 8) & 0xFF];
        if (value < 0)
            value += 0x3F;
        sinValue = value >> 6;
        value = gCosineTable[(i * 8) & 0xFF];
        if (value < 0)
            value += 0x3F;
        value >>= 6;
        screen->scroll[i][0] = (value >> 6) + 8;
        screen->scroll[i][1] = (sinValue >> 7) + 0x30;
    }
    gUnk_03001030 = screen->scroll;
    set_irq_callback(2, start_hblank_scroll_dma);
    reg = gUnk_02000080;
    *reg = 0;
    sys = gSys;
    ((struct SysHead *)sys)->unk2 = 0xFFFF;
    return screen;
}

/* Destructor of the screen task (obj_init_screen): stops the HBlank scroll DMA, destroys or frees
 * everything the screen made (tween, controls, groups, counter, region, child task, window, list),
 * then its timer, and removes the task (freeing it when freeMem says so). */
void obj_destroy_all(struct ChildStatesObj *screen, u32 freeMem)
{
    struct HolderObj *counter;
    struct ObjA *list;
    struct ObjB *childTask;

    screen->vtbl = (void *)gClassEb68;
    set_irq_callback(2, 0);
    REG_DMA0CNT_H = 0;
    if (screen->tween != 0)
    {
        free_if_bit0(screen->tween, 3);
    }
    if (screen->controls != 0)
    {
        heap_free_b(screen->controls);
    }
    if (screen->group500B != 0)
    {
        obj_run_children_free(screen->group500B, 3);
    }
    counter = screen->counter;
    if (counter != 0)
    {
        if (counter->unk10 != 0)
        {
            counter->unk10->vt->fn((u8 *)counter->unk10 + counter->unk10->vt->thisOff, 3);
        }
        if (counter->unkC != 0)
        {
            counter->unkC->vt->fn((u8 *)counter->unkC + counter->unkC->vt->thisOff, 3);
        }
        heap_free_b(counter);
    }
    if (screen->region != 0)
    {
        heap_free_b(screen->region);
    }
    if (screen->group5005 != 0)
    {
        obj_run_children3_free(screen->group5005, 3);
    }
    childTask = screen->childTask;
    if (childTask != 0)
    {
        childTask->vt->fn((u8 *)childTask + childTask->vt->thisOff, 3);
    }
    if (screen->window != 0)
    {
        window_destroy(screen->window, 3);
    }
    list = screen->list;
    if (list != 0)
    {
        list->vt->fn((u8 *)list + list->vt->thisOff, 3);
    }
    obj_run_callbacks();
    set_flags_2_3(screen->unk14);
    free_if_bit0_b(&screen->timer, 2);
    task_remove(screen, freeMem);
}

/* Runs the screen's state machine for a frame: 0 reloads every palette and starts fading in,
 * 1 lets the player steer until the fade-in timer runs out, 2-5 are the screen's stages, 6 waits
 * for the fade-out timer, and 7 ends the screen: clears palettes, the fade and the blend shadow
 * registers, stores the result in var 0x1CE1 and destroys the task. */
void child_states_obj_run_state(struct ChildStatesObj *screen)
{
    rand_scaled(0, 2);
    switch (screen->state)
    {
    case 0:
        {
            u8 *sys = gSys;
            *(s32 *)(sys + 0x884) = -1; /* reload every palette */
        }
        set_slot_target(0, 3, -1);
        screen->state = 1;
    case 1:
        if (timer_tick(&screen->timer))
        {
            screen->state = 2;
        }
        else
        {
            grid_lines_obj_step_motion(screen->controls, screen->region, screen->list);
        }
        break;
    case 2:
        child_states_obj_run_stage(screen);
        break;
    case 3:
        obj_run_phases(screen);
        break;
    case 4:
        obj_run_substates(screen);
        break;
    case 5:
        child_states_obj_state4_if_flag8(screen);
        break;
    case 6:
        if (timer_tick(&screen->timer))
        {
            screen->state = 7;
        }
        break;
    case 7:
        palette_fill(0);
        slot_reset(0);
        write_var(0x1CE1, screen->result);
        {
            u16 *blend = gUnk_02000050; /* shadow of REG_BLDCNT */
            *blend = 0;
            blend += 2;                 /* shadow of REG_BLDY */
            *blend = 0;
        }
        if (screen != 0)
        {
            screen->vtbl->fn((u8 *)screen + screen->vtbl->thisOff, 3);
        }
        return;
    }
    obj_copy_pos_to_shadow(screen->tween);
    obj_update_children(screen);
}
