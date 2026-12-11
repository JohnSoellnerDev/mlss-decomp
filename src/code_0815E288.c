#include "global.h"
#include "ram_routines.h"

struct Obj
{
    void *unk00;
    void *klass04;
    void *unk08;
    void *child0C;
    void *unk10;
    void *unk14;
    u8 filler18[0x1A - 0x18];
    u8 unk1A;
};

struct ClassVt
{
    u8 filler0[8];
    s16 thisOffset;
    u16 filler0A;
    void (*fn0C)(void *self, u32 mode);
};

/* A sprite of the transition's banners */
struct Part
{
    u16 unk00;  /* X, px */
    u16 unk02;  /* Y, px */
    u16 unk04;  /* scale (0x100 = full size) */
};

/* The scene transition's banner: five sprites side by side, 16 px apart, moved by obj_anim_e620. */
struct Anim
{
    u16 unk00;          /* frames it has waited on screen */
    u8 filler02[2];
    void *child04;      /* the five parts (struct Part), left to right */
    void *child08;
    void *child0C;
    void *child10;
    void *child14;
    u16 unk18[5];
    s16 unk22[5];
    s16 unk2C[5];
    s16 state36;        /* 0 sliding in, 1 waiting, 2 sliding out */
    s32 pos38;          /* X of the leftmost part, 8.8 */
    s32 pos3C;          /* Y of the parts, 8.8 */
    s32 speed40;        /* X speed, 8.8 px a frame */
    s32 unk44;
    s32 accel48;
};

/* what obj_anim_e620 returns */
enum BannerResult
{
    BANNER_BUSY = 0,
    BANNER_GONE = 2,    /* it has left the screen and its parts are released */
    BANNER_LEAVING = 3, /* the wait is over, it starts to slide out (returned once) */
};

struct Obj9
{
    void *unk00;
    void *unk04;
    void *unk08;
    void *unk0C;
    void *unk10;
    void *unk14;
    void *unk18;
    void *unk1C;
    void *unk20;
    void *unk24;
};

/* The second banner: nine sprites in a row (a gap after the fourth) that pop up one after the
   other, growing to full size (obj_timer_e7c8). */
struct Group9
{
    u16 unk00;          /* frames left, from 1000 */
    u8 filler02[2];
    void *parts04[9];   /* struct Part, left to right */
    u16 unk28[9];       /* the part has reached full size */
    u16 unk3A[9];       /* frames before the part starts to grow */
    u16 unk4C[9];       /* the part's growth phase (gCosineTable index, +4 a frame) */
};

/* Five sprites that pop up one after the other, growing to full size (sprite_group5_update). */
struct Group5
{
    u16 unk00;          /* frames left */
    u8 filler02[2];
    void *parts04[5];   /* struct Part, left to right */
    u16 unk18[5];       /* frames before the part starts to grow */
    s16 unk22[5];       /* the part has reached full size */
    s16 unk2C[5];       /* the part's growth phase (gCosineTable index, +4 a frame) */
    s16 unk36;
};

/* Another five sprites that grow in one after the other once the wait (state 0) is over
   (obj_timer_ea04). */
struct GrowGroup5
{
    void *parts00[5];   /* struct Part, left to right */
    s16 unk14[5];       /* the part has reached full size */
    u16 unk1E[5];       /* the part's growth phase (gCosineTable index, +4 a frame) */
    u16 unk28[5];       /* frames before the part starts to grow */
    u8 filler32[0x3A - 0x32];
    s16 state3A;        /* 0 waiting, 1 growing */
    u16 timer3C;
};

extern s16 gCosineTable[];
extern const u8 gClassE440[];
extern const u8 gTransitionTagPhaz[];
extern const u8 gClassE460[];

void *create_obj_de4(u32 a, u32 b, u32 c, s32 d, s32 e, s32 f, s32 g);
void obj_load_record(void *obj, u32 a, s32 b, u32 c, u32 d);
void release_obj_131c(void *p);
void sprite_update_cd0(void *sprite);
void heap_free_b(void *p);
void *heap_alloc2(u32 size, u32 a, const void *table, u32 c);
s32 transition_scene_step(u8 *game);
void *transition_children_obj_init_scan_pool(struct Obj *obj, u8 *game);
void obj_reset_e920(struct Obj *obj);
struct Obj *obj_init_e4a0(struct Obj *obj);
void obj_release_slots(void *sprite);

extern const u8 gReleaseVtableE920[];
extern const u8 gClassE4a0[];
extern const u8 gClassE480[];

struct GameModeFlags
{
    u16 mode : 5;
    u16 bit5 : 1;
    u16 bit6 : 1;
    u16 sub7 : 3;
    u16 sub10 : 5;
    u16 bit15 : 1;
};

struct LayerSetupRec
{
    u8 filler0[0x1C];
    u16 unk1C;
    u8 filler1E[2];
};

/* An x, y pair (8.8), as TransChar keeps its position */
struct TransPos
{
    s32 x;
    s32 y;
};

/* The heroes' (and the scene objects') class: two virtual calls with this-adjustments */
struct TransClass
{
    u8 filler0[0x10];
    s16 thisOffset10;
    u16 filler12;
    void (*fn14)(void *self, void *view, s32 speed, void *cam, u32 seq);
    s16 thisOffset18;
    u16 filler1A;
    void (*fn1C)(void *self, void *cam);
};

struct TransChar
{
    void *sprite;
    s32 posX;
    s32 posY;
    s32 prevX;
    s32 prevY;
    s16 speedX;
    u8 filler16[0x18 - 0x16];
    s16 speedY;
    u8 filler1A[0x24 - 0x1A];
    u8 state;
    u8 filler25;
    u8 filler26[0x30 - 0x26];
    const struct TransClass *klass;
    u8 filler34[0x44 - 0x34];
    s32 groundY;        /* the view's ground height under posX, 8.8 (transition_setup) */
};

/* Iris-in step of the scene transition: once the banner has dropped in, both heroes start
   running and a circle closes on them over 30 frames. */
struct TransIrisStep
{
    s32 state;
    const struct ClassVt *klass04;
    s32 unk08;
    s32 timer;          /* frames of the iris left */
    s32 radius;         /* 8.8 */
    s32 unk14;
    s32 stepX;          /* added to the iris offset each frame */
    s32 stepY;
    s32 shrink;         /* taken off the radius each frame */
    s32 bg2Priority;    /* BG2CNT priority before the iris */
};

/* The scene's hblank circle (code_081599D8 CamObj): centred on a point plus this offset. */
struct TransIris
{
    u8 filler0[0x508];
    s32 offsetX;
    s32 offsetY;
};

struct TransScene
{
    u8 filler0[0x1C98];
    struct TransChar *heroA;
    struct TransChar *heroB;
    s16 speed;
    u8 filler1CA2[0x1CA4 - 0x1CA2];
    s32 camX;
    s32 camY;
    u8 filler1CAC[0x1CB4 - 0x1CAC];
    u16 flags;
    u8 filler1CB6[0x1CBC - 0x1CB6];
    struct TransIris *iris;
    u8 filler1CC0[0x1E88 - 0x1CC0];
    struct Anim *banner;        /* the five-part banner obj_anim_e620 moves */
    struct Obj9 *group9;        /* nine more sprites (released by obj_release_children_9) */
    u8 filler1E90[0x1E94 - 0x1E90];
    void *step;                 /* the transition step running now */
    u8 filler1E98[0x1EA2 - 0x1E98];
    u8 sceneIndex;
};

#define BG2CNT_SHADOW (*(vu16 *)&gUnk_0200000C)
#define DISPCNT_SHADOW (*(u16 *)EWRAM_START)

extern const struct LayerSetupRec gSceneLayerSetupTable[];
extern u8 *gUnk_03001020;
extern u8 gGameMode;
extern u16 gUnk_0200000C;

void obj_set_sprite_kind(void *obj, s16 kind);
void cam_set_factor(void *cam, s32 factor);
void cam_build_line_table(void *cam, void *arg);

static inline void trans_char_start(struct TransChar *obj)
{
    if (obj->filler25 == 0)
        obj->speedX = gSceneLayerSetupTable[*((u8 *)gUnk_03001020 + 0x1EA2)].unk1C;
    else
        obj->speedX = gSceneLayerSetupTable[*((u8 *)gUnk_03001020 + 0x1EA2)].unk1C - 0x64;
    obj->state = 2;
}

/* Sets up the five-sprite banner group: creates each part at its row position, staggers their growth
   (each part starts 5 frames after the one before), and starts the group's 150-frame wait. */
struct Group5 *sprite_group5_init(struct Group5 *group)
{
    s32 i;
    s32 delay;
    s32 unset;
    void *part;

    i = 0;
    unset = -1;
    delay = 0;
    do
    {
        part = create_obj_de4(4, 0x5005, 0, unset, unset, unset, unset);
        group->parts04[i] = part;
        obj_load_record(part, i, unset, 0, 0);
        ((struct Part *)group->parts04[i])->unk00 = (i << 4) + 0x58;
        ((struct Part *)group->parts04[i])->unk02 = 0x3C;
        group->unk22[i] = 0;
        group->unk18[i] = delay;
        group->unk2C[i] = 0;
        delay += 5;
        i++;
    } while (i <= 4);
    group->unk00 = 150;
    group->unk36 = 0;
    return group;
}

/* Runs one frame of the five-sprite banner: counts down the group's frames and,
 * when they run out, releases all five parts and returns 2. Until then each part
 * waits out its own delay (unk18), then grows by 4 a frame along gCosineTable
 * until it passes 0x100, where it stays at full size. Returns 0 while running. */
s32 sprite_group5_update(struct Group5 *group)
{
  s32 part;
  s16 cosine;
  u16 scale;
  void **parts;
  do {
    if (((s16)(--group->unk00)) < 0)
    {
      parts = group->parts04;
      obj_release_slots(group->parts04[0]);
      obj_release_slots(parts[1]);
      obj_release_slots(group->parts04[2]);
      obj_release_slots(group->parts04[3]);
      obj_release_slots(group->parts04[4]);
      return 2;
    }
    for (part = 0; part <= 4; part++)
    {
      if ((((s16)(--group->unk18[part])) <= 0) && (group->unk22[part] == 0))
      {
        group->unk2C[part] += 4;
        cosine = gCosineTable[group->unk2C[part] & 0xFF] / 64;
        if (cosine != 0)
        {
          scale = cosine;
        }
        else
        {
          scale = 10;
        }
        ((struct Part *)group->parts04[part])->unk04 = scale;
        if (((s16)group->unk2C[part]) > 0x100)
        {
          group->unk22[part] = 1;
          ((struct Part *)group->parts04[part])->unk04 = 0x100;
        }
      }
    }
    return 0;
  } while (0);
}

/* Sets up the scene transition's banner: its slide-in start (32 px left of the screen, 60 px down,
 * speed from accel48), then creates its five sprites (struct Part), 16 px apart, each set to start
 * 5 frames after the one before it (unk18), with the banner in the sliding-in state. */
struct Anim *obj_create_group_e4a0(struct Anim *banner)
{
    s32 i;
    s32 delay;
    s32 none;
    void *part;

    banner->accel48 = 30;
    banner->pos38 = -0x2000;
    banner->pos3C = 0x3C00;
    banner->speed40 = MATH_ROUTINE(s32 (*)(s32), iwram_sqrt)(banner->accel48 * 0xF000);
    banner->unk44 = 0;
    i = 0;
    none = -1;
    delay = 0;
    do
    {
        part = create_obj_de4(4, 0x5005, 0, none, none, none, none);
        ((struct Group5 *)banner)->parts04[i] = part;
        obj_load_record(part, i, none, 0, 0);
        ((struct Part *)((struct Group5 *)banner)->parts04[i])->unk00 = (banner->pos38 >> 8) + (i << 4);
        ((struct Part *)((struct Group5 *)banner)->parts04[i])->unk02 = banner->pos3C >> 8;
        banner->unk22[i] = 0;
        banner->unk18[i] = delay;
        banner->unk2C[i] = 0;
        delay += 5;
        i++;
    } while (i <= 4);
    banner->unk00 = 0;
    banner->state36 = 0;
    return banner;
}

/*
 * Moves the transition banner one frame: it slides in with its speed falling by accel48 a frame
 * until the speed turns negative, waits 60 frames (then returns BANNER_LEAVING), and slides out
 * speeding up until it is past X 240, when its parts are released (BANNER_GONE).
 */
s32 obj_anim_e620(struct Anim *banner)
{
    void **parts;

    switch (banner->state36)
    {
    case 0:
        banner->speed40 = banner->speed40 - banner->accel48;
        banner->pos38 = banner->pos38 + banner->speed40;
        ((struct Part *)banner->child04)->unk00 = banner->pos38 >> 8;
        ((struct Part *)banner->child08)->unk00 = (banner->pos38 >> 8) + 0x10;
        ((struct Part *)banner->child0C)->unk00 = (banner->pos38 >> 8) + 0x20;
        ((struct Part *)banner->child10)->unk00 = (banner->pos38 >> 8) + 0x30;
        ((struct Part *)banner->child14)->unk00 = (banner->pos38 >> 8) + 0x40;
        if (banner->speed40 < 0)
        {
            banner->unk00 = 0;
            banner->state36 = 1;
        }
        return BANNER_BUSY;
    case 1:
        banner->unk00++;
        if ((s16)banner->unk00 > 59)
        {
            banner->unk00 = 0;
            banner->state36 = 2;
            return BANNER_LEAVING;
        }
        return BANNER_BUSY;
    case 2:
        banner->speed40 = banner->speed40 + banner->accel48;
        banner->pos38 = banner->pos38 + banner->speed40;
        parts = &banner->child04;
        ((struct Part *)banner->child04)->unk00 = banner->pos38 >> 8;
        ((struct Part *)parts[1])->unk00 = (banner->pos38 >> 8) + 0x10;
        ((struct Part *)banner->child0C)->unk00 = (banner->pos38 >> 8) + 0x20;
        ((struct Part *)banner->child10)->unk00 = (banner->pos38 >> 8) + 0x30;
        ((struct Part *)banner->child14)->unk00 = (banner->pos38 >> 8) + 0x40;
        if (banner->pos38 > 0xEFFF) /* past X 240 */
        {
            obj_release_slots(banner->child04);
            obj_release_slots(parts[1]);
            obj_release_slots(banner->child0C);
            obj_release_slots(banner->child10);
            obj_release_slots(banner->child14);
            return BANNER_GONE;
        }
        return BANNER_BUSY;
    }
    return BANNER_BUSY;
}

/* Sets up the transition's second banner: nine sprites (records 10-18) 16 px apart from X 0x28 at
   Y 0x3C, with a 16 px gap after the fourth, each waiting 5 frames longer than the one before it
   to grow in; the banner lasts 1000 frames. */
struct Group9 *obj_create_group_e714(struct Group9 *group)
{
    s32 index;
    s32 next;
    s32 none;
    u32 zero;
    void *part;

    index = 0;
    none = -1;
    do
    {
        part = create_obj_de4(4, 0x5005, 0, none, none, none, none);
        group->parts04[index] = part;
        zero = 0;
        if (index > 3)
        {
            ((struct Part *)part)->unk00 = ((index + 1) << 4) + 0x28;
            next = index + 1;
        }
        else
        {
            ((struct Part *)part)->unk00 = (index << 4) + 0x28;
            next = index + 1;
        }
        ((struct Part *)group->parts04[index])->unk02 = 0x3C;
        obj_load_record(group->parts04[index], index + 0xA, -1, 0, zero);
        group->unk28[index] = zero;
        group->unk3A[index] = (index << 2) + index; /* index * 5 */
        group->unk4C[index] = zero;
        index = next;
    } while (index <= 8);
    group->unk00 = 1000;
    return group;
}

extern s16 gCosineTable[];
s32 obj_timer_e7c8(struct Group9 *group)
{
    s32 i;
    s16 left;
    s16 grow;
    u16 scale;

    do
    {
        left = --group->unk00;
        if (left <= 0x31F)
            return 2;
        if (left > 0x3B6)
            return 1;
        for (i = 0; i <= 8; i++)
        {
            if ((s16)--group->unk3A[i] <= 0 && (s16)group->unk28[i] == 0)
            {
                group->unk4C[i] += 4;
                grow = gCosineTable[group->unk4C[i] & 0xFF] / 64;
                if (grow != 0)
                    scale = grow;
                else
                    scale = 10;
                ((struct Part *)group->parts04[i])->unk04 = scale;
                if ((s16)group->unk4C[i] > 0x100)
                {
                    group->unk28[i] = 1;
                    ((struct Part *)group->parts04[i])->unk04 = 0x100;
                }
            }
        }
        return 0;
    } while (0);
}

/*
 * Creates the group's five parts (one per row, each loaded with record i + 5 and spaced 16 units apart
 * from x = 0x50), sets each part's start values, and starts the group's timer at 90 frames.
 */
struct GrowGroup5 *obj_create_group_e890(struct GrowGroup5 *group)
{
    s32 i;

    for (i = 0; i <= 4; i++)
    {
        group->parts00[i] = create_obj_de4(4, 0x5005, 1, -1, -1, -1, -1);
        ((struct Part *)group->parts00[i])->unk00 = (i << 4) + 0x50;
        ((struct Part *)group->parts00[i])->unk02 = 0x3C;
        obj_load_record(group->parts00[i], i + 5, -1, 0, 0);
        sprite_update_cd0(group->parts00[i]);
        group->unk14[i] = 0;
        group->unk28[i] = i * 5;
        group->unk1E[i] = 0;
    }
    group->state3A = 0;
    group->timer3C = 90;
    return group;
}

/* Runs the group's wait (state 0, 200 frames), then grows its five parts one after
 * another (state 1): each part starts after its own delay, its growth phase
 * advances 4 a frame, and it is set to full size (0x100) once it passes that.
 * Returns 1 when the growing time is over, else 0. */
s32 obj_timer_ea04(struct GrowGroup5 *group)
{
    s32 part;
    s16 cosine;
    u16 scale;

    switch (group->state3A)
    {
    case 0:
        if ((s16)--group->timer3C <= 0)
        {
            group->timer3C = 200;
            group->state3A++;
        }
        break;
    case 1:
        for (part = 0; part <= 4; part++)
        {
            if ((s16)--group->unk28[part] <= 0 && group->unk14[part] == 0)
            {
                group->unk1E[part] += 4;
                cosine = gCosineTable[group->unk1E[part] & 0xFF] / 64;
                if (cosine != 0)
                    scale = cosine;
                else
                    scale = 10;
                ((struct Part *)group->parts00[part])->unk04 = scale;
                if ((s16)group->unk1E[part] > 0x100)
                {
                    group->unk14[part] = 1;
                    ((struct Part *)group->parts00[part])->unk04 = 0x100;
                }
            }
        }
        if ((s16)--group->timer3C <= 0)
            return 1;
        break;
    }
    return 0;
}

extern u8 gSys[];
extern vu16 gUnk_02000004;
void scene_init_objects(struct TransScene *scene);
s32 view_coord(void *ctx, s32 pos);
void cam_setup_relative(struct TransIris *cam, struct TransPos *ref, struct TransPos *pos, u32 size);
void cam_enable_scroll(struct TransIris *cam);
void set_slot_target(u32 slot, u32 value, s32 mode);
void set_irq_callback(u32 kind, void *cb);
void bg_update_wave(void);
void irq_hblank_fx_bg(void);
/* Sets up a scene transition: places both heroes on the ground of their views, aims the scene's
   iris camera from heroB to heroA's midpoint, turns on the hblank effects, ends the previous step
   (if any) and creates the iris step. */
s32 transition_setup(struct Obj *prevStep, struct TransScene *scene)
{
    u8 *sys;
    struct TransChar *heroA;
    struct TransChar *heroB;
    struct ClassVt *prevClass;
    struct TransPos ref;
    struct TransPos pos;
    struct TransPos *rel;

    scene_init_objects(scene);
    sys = gSys;
    *(s32 *)(sys + 0x884) = -1;
    heroA = scene->heroA;
    heroA->posY = heroA->groundY = (s16)view_coord((u8 *)scene + 0x1C, heroA->posX) << 8;
    heroA->state = 9;
    heroB = scene->heroB;
    heroB->posY = heroB->groundY = (s16)view_coord((u8 *)scene + 0x840, heroB->posX) << 8;
    heroB->state = 9;
    ref.x = 0x7800;
    ref.y = scene->heroB->posY;
    /* "*&pos": pos has to be addressable before it is used (it lives on the stack from here on) */
    *&pos = *(struct TransPos *)&scene->heroA->posX;
    pos.x -= scene->camX;
    rel = &pos;
    rel->y -= scene->camY;
    cam_setup_relative(scene->iris, &ref, rel, 0x7E);
    cam_enable_scroll(scene->iris);
    set_slot_target(0, 1, -1);
    REG_IME = 0;
    gUnk_02000004 &= ~DISPSTAT_HBLANK_IRQ;
    REG_IE &= ~IRQ_HBLANK;
    REG_IF |= IRQ_HBLANK;
    REG_IME = 1;
    set_irq_callback(2, bg_update_wave);
    set_irq_callback(4, irq_hblank_fx_bg);
    REG_IME = 0;
    gUnk_02000004 |= DISPSTAT_HBLANK_IRQ;
    REG_IE |= IRQ_HBLANK;
    REG_IF |= IRQ_HBLANK;
    REG_IME = 1;
    if (prevStep != NULL)
    {
        prevClass = prevStep->klass04;
        prevClass->fn0C((u8 *)prevStep + prevClass->thisOffset, 3);
    }
    scene->step = obj_init_e4a0(heap_alloc2(0x28, 1, gTransitionTagPhaz, 0));
    return 1;
}

/* Transition step: shows the banner, and when it starts to leave, sets both heroes running
   and closes an iris on hero A over 30 frames, its centre drifting from the screen centre
   towards hero B (hero A's sprite turns to follow it). Once the banner is gone, hands over to
   the next step (class E480). */
s32 transition_children_transition_step_b(struct TransIrisStep *step, struct TransScene *scene)
{
    struct Anim *banner;
    void **parts;
    s32 offsetX;
    const struct ClassVt *cls;
    struct Obj *next;

    transition_scene_step((u8 *)scene);
    switch (step->state)
    {
    case 0:
        DISPCNT_SHADOW &= ~DISPCNT_BG2_ON;
        step->unk08 = 0;
        step->state++;
    case 1:
        banner = scene->banner;
        parts = &banner->child04;
        sprite_update_cd0(banner->child04);
        sprite_update_cd0(parts[1]);
        sprite_update_cd0(banner->child0C);
        sprite_update_cd0(banner->child10);
        sprite_update_cd0(banner->child14);
        step->state++;
    case 2:
        if (obj_anim_e620(scene->banner) != BANNER_LEAVING) /* still sliding in or waiting */
            break;
        trans_char_start(scene->heroA);
        trans_char_start(scene->heroB);
        if (((struct GameModeFlags *)&gGameMode)->bit5)
            DISPCNT_SHADOW |= DISPCNT_BG2_ON;
        step->bg2Priority = BG2CNT_SHADOW & BGCNT_PRIORITY_MASK;
        if (((struct GameModeFlags *)&gGameMode)->sub7 == 3)
            BG2CNT_SHADOW &= ~BGCNT_PRIORITY_MASK;
        step->stepX = (((struct TransScene *)gUnk_03001020)->heroB->posX - 0x7800) / 30;
        step->stepY = (((struct TransScene *)gUnk_03001020)->heroB->posY - 0x5000) / 30;
        step->radius = 0x7E00;
        step->shrink = 0x288;
        step->timer = 30;
        step->state++;
    case 3:
        obj_anim_e620(scene->banner);
        if (--step->timer > 0)
        {
            scene->flags |= 1;
            cam_set_factor(scene->iris, step->radius >> 8);
            cam_build_line_table(scene->iris, &scene->heroA->posX);
            scene->iris->offsetX += step->stepX;
            scene->iris->offsetY += step->stepY;
            step->radius -= step->shrink;
            if (step->radius <= 0x3200)
                step->radius = 0x3200;
            offsetX = scene->iris->offsetX >> 8;
            if (offsetX > 10)
                obj_set_sprite_kind(scene->heroA, 0);
            else if (offsetX > 4)
                obj_set_sprite_kind(scene->heroA, 4);
            else if (offsetX > -5)
                obj_set_sprite_kind(scene->heroA, 5);
            else
                obj_set_sprite_kind(scene->heroA, 6);
            break;
        }
        step->state++;
    case 4:
        if (obj_anim_e620(scene->banner) == 2) /* banner gone */
        {
            cls = step->klass04;
            cls->fn0C((u8 *)step + cls->thisOffset, 3);
            next = heap_alloc2(8, 1, gTransitionTagPhaz, 0);
            obj_reset_e920(next);
            next->klass04 = (void *)gClassE480;
            scene->step = next;
        }
        break;
    }
    return 1;
}

/* Runs the scene transition's step while obj is active. When the step returns 1 or 2 (the step is
 * over), obj is released (mode 3) and the game's child slot at +0x1E94 gets the next object: a
 * scan-pool child for 1, a fresh E440-class object for 2. Always returns 1. */
s32 transition_spawn_child(struct Obj *obj, u8 *game)
{
    const struct ClassVt *klass;
    void *child;
    s32 stepResult;

    if (obj->unk00 == 0)
    {
        stepResult = transition_scene_step(game);
        if (stepResult == 1)
        {
            klass = obj->klass04;
            klass->fn0C((u8 *)obj + klass->thisOffset, 3);
            *(void **)(game + 0x1E94) = transition_children_obj_init_scan_pool(heap_alloc2(0x1C, 1, gTransitionTagPhaz, 0), game);
        }
        else if (stepResult == 2)
        {
            klass = obj->klass04;
            klass->fn0C((u8 *)obj + klass->thisOffset, 3);
            child = heap_alloc2(0x18, 1, gTransitionTagPhaz, 0);
            obj_reset_e920(child);
            ((struct Obj *)child)->klass04 = (void *)gClassE440;
            *(void **)(game + 0x1E94) = child;
        }
    }
    return 1;
}

struct Entry25
{
    u8 filler0[0x25];
    u8 type25;
};

struct PoolGame
{
    u8 filler0[0x1898];
    struct Entry25 *pool[0x100];
};

/* First object of the given kind in the game's object pool, or 0. */
static inline struct Entry25 *pool_find_kind(struct PoolGame *game, u8 kind)
{
    s32 i;

    for (i = 0; i <= 0xFF; i++)
    {
        if (game->pool[i] != 0 && game->pool[i]->type25 == kind)
            return game->pool[i];
    }
    return 0;
}

/* Sets up the transition step of class E460 (transition_spawn_child makes it on mode 1): clears
   its fields, finds the scene's pool objects of kind 0xC and 0xD, and shows (sprite_update_cd0)
   each of the nine sprites of the scene's group9 that exists. Returns the step. */
void *transition_children_obj_init_scan_pool(struct Obj *step, u8 *game)
{
    struct Obj9 *group;
    void **sprites;

    step->unk00 = 0;
    step->klass04 = (void *)gClassE460;
    step->unk10 = 0;
    step->unk14 = 0;
    *(void **)&step->filler18 = 0;
    step->unk08 = pool_find_kind((struct PoolGame *)game, 0xC);
    step->child0C = pool_find_kind((struct PoolGame *)game, 0xD);
    group = ((struct TransScene *)game)->group9;
    sprites = &group->unk04;
    if (group->unk04 != 0)
        sprite_update_cd0(group->unk04);
    if (sprites[1] != 0)
        sprite_update_cd0(sprites[1]);
    if (group->unk0C != 0)
        sprite_update_cd0(group->unk0C);
    if (group->unk10 != 0)
        sprite_update_cd0(group->unk10);
    if (group->unk14 != 0)
        sprite_update_cd0(group->unk14);
    if (group->unk18 != 0)
        sprite_update_cd0(group->unk18);
    if (group->unk1C != 0)
        sprite_update_cd0(group->unk1C);
    if (group->unk20 != 0)
        sprite_update_cd0(group->unk20);
    if (group->unk24 != 0)
        sprite_update_cd0(group->unk24);
    return step;
}

/* Transition step of class E460 (set up by transition_children_obj_init_scan_pool) */
struct TransFadeStep
{
    s32 state;
    const struct ClassVt *klass04;
    struct TransChar *objA;     /* the pool object of kind 0xC */
    struct TransChar *objB;     /* the pool object of kind 0xD */
    s32 timer;
    s32 unk14;
    s32 fade;                   /* 8.8 */
};

extern vu16 gUnk_02000050; /* shadow of REG_BLDCNT */
extern vu16 gUnk_02000054; /* shadow of REG_BLDY */
/* An entry of the hblank line table (gUnk_0300101C) */
struct LineScroll
{
    s16 y;
    s16 x;
};
extern u16 *gUnk_0300101C;
extern const u8 gClassE4c0[];
void obj_move_by_speed(struct TransChar *obj, s32 speed);
void obj_update_speed(struct TransChar *obj);
void scene_free_objects(struct TransScene *scene);
void slot_reset(u32 id);
void irq_hblank_fx_blend(void);

static inline void trans_track_view(struct TransChar *obj, void *view)
{
    s32 y = (s16)view_coord(view, obj->posX) << 8;

    obj->groundY = y;
    if (obj->posY > y)
    {
        obj->posY = y;
        obj->speedX = obj->posX - obj->prevX;
        obj->speedY = y - obj->prevY;
        obj->prevX = obj->posX;
        obj->prevY = y;
    }
    else
    {
        obj_update_speed(obj);
    }
}

static inline void trans_sync_cam(struct TransChar *obj, struct TransScene *scene)
{
    const struct TransClass *k = obj->klass;

    k->fn1C((u8 *)obj + k->thisOffset18, &scene->camX);
}

static inline void trans_fade_step_call(struct TransFadeStep *step)
{
    const struct ClassVt *cls = step->klass04;

    cls->fn0C((u8 *)step + cls->thisOffset, 3);
}

/* Transition step that ends the stage: the heroes walk on until both are 260 px past the camera
   (or, after the last scene, a GrowGroup5 banner grows in), then the screen fades out and in. */
struct TransEndStep
{
    s32 state;
    const struct ClassVt *klass04;
    s32 unk08;
    s32 fade;                   /* 8.8 */
    s32 timer;
    struct GrowGroup5 *group;
};

/* The sprite of a TransChar */
struct TransCharSprite
{
    u8 filler0[0xC];
    u16 unk0C;
};

extern const u8 gTransitionTagClea[];
/* Transition step of class E460, run by the scene transition each frame (returns 1 while it runs, 0 when
   the last scene is done). State 0 waits for the second banner, then starts both heroes and the two
   objects running (65 frames). State 1 keeps them moving and, when the timer runs out, starts the blend
   fade (HBLANK effect). State 2 raises the fade to 0x5000, then frees the scene's objects and either
   ends the transition or sets up the next step (class E4C0). */
s32 transition_children_transition_step_d(struct TransFadeStep *step, struct TransScene *scene)
{
    vu16 *bldReg;
    struct Obj *nextStep;

    switch (step->state)
    {
    case 0:
        scene->flags &= ~1;
        if (obj_timer_e7c8((struct Group9 *)scene->group9) != 2)
            break;
        scene->heroA->klass->fn14((u8 *)scene->heroA + scene->heroA->klass->thisOffset10, (u8 *)scene + 0x1C, scene->speed, &scene->camX, 0xC);
        scene->heroB->klass->fn14((u8 *)scene->heroB + scene->heroB->klass->thisOffset10, (u8 *)scene + 0x840, scene->speed, &scene->camX, 0xC);
        step->objA->klass->fn14((u8 *)step->objA + step->objA->klass->thisOffset10, (u8 *)scene + 0x1C, scene->speed, &scene->camX, 0xC);
        step->objB->klass->fn14((u8 *)step->objB + step->objB->klass->thisOffset10, (u8 *)scene + 0x1C, scene->speed, &scene->camX, 0xC);
        step->timer = 65;
        step->state++;
        break;
    case 1:
        {
            s32 speed = scene->speed;

            obj_move_by_speed(scene->heroA, speed);
        }
        {
            s32 speed = scene->speed;

            obj_move_by_speed(scene->heroB, speed);
        }
        trans_track_view(scene->heroA, (u8 *)scene + 0x1C);
        trans_track_view(scene->heroB, (u8 *)scene + 0x840);
        scene->heroA->klass->fn1C((u8 *)scene->heroA + scene->heroA->klass->thisOffset18, &scene->camX);
        scene->heroB->klass->fn1C((u8 *)scene->heroB + scene->heroB->klass->thisOffset18, &scene->camX);
        step->objA->klass->fn14((u8 *)step->objA + step->objA->klass->thisOffset10, (u8 *)scene + 0x1C, scene->speed, &scene->camX, 0);
        step->objB->klass->fn14((u8 *)step->objB + step->objB->klass->thisOffset10, (u8 *)scene + 0x1C, scene->speed, &scene->camX, 0);
        if (--step->timer > 0)
            break;
        bldReg = &gUnk_02000050;
        *bldReg = 0xDF;
        bldReg += 2;
        *bldReg = 0x1F;
        step->fade = 0;
        ((struct LineScroll *)gUnk_0300101C)->x = 0;
        REG_IME = 0;
        gUnk_02000004 &= ~DISPSTAT_HBLANK_IRQ;
        REG_IE &= ~IRQ_HBLANK;
        REG_IF |= IRQ_HBLANK;
        REG_IME = 1;
        set_irq_callback(4, irq_hblank_fx_blend);
        REG_IME = 0;
        gUnk_02000004 |= DISPSTAT_HBLANK_IRQ;
        REG_IE |= IRQ_HBLANK;
        REG_IF |= IRQ_HBLANK;
        REG_IME = 1;
        step->state++;
        break;
    case 2:
        ((struct LineScroll *)gUnk_0300101C)->x = step->fade >> 8;
        step->fade += 0x200;
        if (step->fade <= 0x5000)
            break;
        scene_free_objects(scene);
        slot_reset(0);
        if (++scene->sceneIndex > 4)
        {
            bldReg = &gUnk_02000054;
            *bldReg = 0;
            trans_fade_step_call(step);
            return 0;
        }
        trans_fade_step_call(step);
        nextStep = heap_alloc2(8, 1, gTransitionTagPhaz, 0);
        obj_reset_e920(nextStep);
        nextStep->klass04 = (void *)gClassE4c0;
        scene->step = nextStep;
        break;
    }
    return 1;
}

s32 transition_step_e(struct TransEndStep *step, struct TransScene *scene)
{
    vu16 *reg;
    s32 distA;
    s32 distB;
    const struct ClassVt *cls;

    switch (step->state)
    {
    case 0:
        if (scene->sceneIndex > 3)
        {
            ((struct TransCharSprite *)scene->heroA->sprite)->unk0C = 0;
            ((struct TransCharSprite *)scene->heroB->sprite)->unk0C = 0;
            step->group = obj_create_group_e890(heap_alloc2(0x40, 1, gTransitionTagClea, 0));
            step->state = 3;
            break;
        }
        {
            s32 speed = scene->speed;

            obj_move_by_speed(scene->heroA, speed);
        }
        {
            s32 speed = scene->speed;

            obj_move_by_speed(scene->heroB, speed);
        }
        trans_track_view(scene->heroA, (u8 *)scene + 0x1C);
        trans_track_view(scene->heroB, (u8 *)scene + 0x840);
        scene->heroA->klass->fn1C((u8 *)scene->heroA + scene->heroA->klass->thisOffset18, &scene->camX);
        scene->heroB->klass->fn1C((u8 *)scene->heroB + scene->heroB->klass->thisOffset18, &scene->camX);
        distA = scene->heroA->posX - scene->camX;
        distB = scene->heroB->posX - scene->camX;
        if (distA <= 0x103FF || distB <= 0x103FF)
            break;
        reg = &gUnk_02000050;
        *reg = 0xDF;
        reg += 2;
        *reg = 0x1F;
        step->fade = 0;
        ((struct LineScroll *)gUnk_0300101C)->x = 0;
        REG_IME = 0;
        gUnk_02000004 &= ~DISPSTAT_HBLANK_IRQ;
        REG_IE &= ~IRQ_HBLANK;
        REG_IF |= IRQ_HBLANK;
        REG_IME = 1;
        set_irq_callback(4, irq_hblank_fx_blend);
        REG_IME = 0;
        gUnk_02000004 |= DISPSTAT_HBLANK_IRQ;
        REG_IE |= IRQ_HBLANK;
        REG_IF |= IRQ_HBLANK;
        REG_IME = 1;
        step->state++;
        break;
    case 1:
        ((struct LineScroll *)gUnk_0300101C)->x = step->fade >> 8;
        step->fade += 0x400;
        if (step->fade <= 0x5000)
            break;
        step->timer = 60;
        step->state++;
    case 2:
        if (--step->timer > 0)
            break;
        if (((struct GameModeFlags *)&gGameMode)->bit15)
        {
            vu16 *blend = &gUnk_02000050;

            *blend = 0;
            blend += 2;
            *blend = 0;
        }
        else
        {
            vu16 *shadow = &gUnk_02000050;
            vu16 *io;

            *shadow = 0xDF;
            io = &REG_BLDCNT;
            *io = *shadow;
            shadow += 2;
            *shadow = 0x1F;
            do
            {
                io += 2;
            } while (0);
            *io = *shadow;
        }
        cls = step->klass04;
        cls->fn0C((u8 *)step + cls->thisOffset, 3);
        return 0;
    case 3:
        transition_scene_step((u8 *)scene);
        if (obj_timer_ea04(step->group) == 0)
            break;
        reg = &gUnk_02000050;
        *reg = 0xDF;
        reg += 2;
        *reg = 0x1F;
        step->fade = 0;
        ((struct LineScroll *)gUnk_0300101C)->x = 0;
        REG_IME = 0;
        gUnk_02000004 &= ~DISPSTAT_HBLANK_IRQ;
        REG_IE &= ~IRQ_HBLANK;
        REG_IF |= IRQ_HBLANK;
        REG_IME = 1;
        set_irq_callback(4, irq_hblank_fx_blend);
        REG_IME = 0;
        gUnk_02000004 |= DISPSTAT_HBLANK_IRQ;
        REG_IE |= IRQ_HBLANK;
        REG_IF |= IRQ_HBLANK;
        REG_IME = 1;
        step->state++;
        break;
    case 4:
        transition_scene_step((u8 *)scene);
        ((struct LineScroll *)gUnk_0300101C)->x = step->fade >> 8;
        step->fade += 0x400;
        if (step->fade > 0x5000)
        {
            step->timer = 60;
            step->state = 2;
        }
        break;
    }
    return 1;
}

/* Sets up a scene transition step object: its class is gClassE4a0, its unk10 starts at 0x7E00 and the
 * rest is cleared. Returns obj. */
struct Obj *obj_init_e4a0(struct Obj *obj)
{
    obj->unk00 = 0;
    obj->klass04 = (void *)gClassE4a0;
    obj->unk08 = 0;
    obj->child0C = 0;
    obj->unk10 = (void *)0x7E00;
    obj->unk14 = 0;
    return obj;
}

/* Switches the object to the E920 release class (its klass04 becomes gReleaseVtableE920) and clears unk00. */
void obj_reset_e920(struct Obj *obj)
{
    obj->klass04 = (void *)gReleaseVtableE920;
    obj->unk00 = 0;
}

/* Releases each of the object's five owned sub-objects that is set, and frees the object's own
 * memory when bit 0 of freeFlags is set. */
void obj_free_slots_flag(struct Obj *obj, u32 freeFlags)
{
    if (obj->unk00 != 0)
        release_obj_131c(obj->unk00);
    if (obj->klass04 != 0)
        release_obj_131c(obj->klass04);
    if (obj->unk08 != 0)
        release_obj_131c(obj->unk08);
    if (obj->child0C != 0)
        release_obj_131c(obj->child0C);
    if (obj->unk10 != 0)
        release_obj_131c(obj->unk10);
    if (freeFlags & 1)
        heap_free_b(obj);
}

/* Runs sprite_update_cd0 on each of the group's nine sprite parts (unk04..unk24) that is set.
 * The counterpart of obj_release_children_9, which releases them instead. */
void obj_free_ptr_fields_d(struct Obj9 *obj)
{
    void **parts = &obj->unk04;

    if (obj->unk04 != 0)
        sprite_update_cd0(obj->unk04);
    if (parts[1] != 0)
        sprite_update_cd0(parts[1]);
    if (obj->unk0C != 0)
        sprite_update_cd0(obj->unk0C);
    if (obj->unk10 != 0)
        sprite_update_cd0(obj->unk10);
    if (obj->unk14 != 0)
        sprite_update_cd0(obj->unk14);
    if (obj->unk18 != 0)
        sprite_update_cd0(obj->unk18);
    if (obj->unk1C != 0)
        sprite_update_cd0(obj->unk1C);
    if (obj->unk20 != 0)
        sprite_update_cd0(obj->unk20);
    if (obj->unk24 != 0)
        sprite_update_cd0(obj->unk24);
}

/* Releases the nine sprite parts of a group (unk04..unk24, a gap at unk00), each one if it is
 * set; with bit 0 of flags the group block itself is freed too. */
void obj_release_children_9(struct Obj9 *obj, u32 flags)
{
    void **p = &obj->unk04;

    if (obj->unk04 != 0)
        release_obj_131c(obj->unk04);
    if (p[1] != 0)
        release_obj_131c(p[1]);
    if (obj->unk0C != 0)
        release_obj_131c(obj->unk0C);
    if (obj->unk10 != 0)
        release_obj_131c(obj->unk10);
    if (obj->unk14 != 0)
        release_obj_131c(obj->unk14);
    if (obj->unk18 != 0)
        release_obj_131c(obj->unk18);
    if (obj->unk1C != 0)
        release_obj_131c(obj->unk1C);
    if (obj->unk20 != 0)
        release_obj_131c(obj->unk20);
    if (obj->unk24 != 0)
        release_obj_131c(obj->unk24);
    if (flags & 1)
        heap_free_b(obj);
}

/* Releases the sprites this object holds: the slots at klass04 and unk08, child0C, unk10 and unk14. */
void obj_free_ptr_fields_a(struct Obj *obj)
{
    void **links = &obj->klass04;

    sprite_update_cd0(obj->klass04);
    sprite_update_cd0(links[1]);
    sprite_update_cd0(obj->child0C);
    sprite_update_cd0(obj->unk10);
    sprite_update_cd0(obj->unk14);
}

/* Releases the object's five child pointers (+0x04, +0x08, +0x0C, +0x10, +0x14) that are set, then frees
 * the object itself when flags bit 0 is set. */
void obj_release_children_5(struct Obj *obj, u32 flags)
{
    void **links = &obj->klass04;

    if (obj->klass04 != 0)
        release_obj_131c(obj->klass04);
    if (links[1] != 0)
        release_obj_131c(links[1]);
    if (obj->child0C != 0)
        release_obj_131c(obj->child0C);
    if (obj->unk10 != 0)
        release_obj_131c(obj->unk10);
    if (obj->unk14 != 0)
        release_obj_131c(obj->unk14);
    if (flags & 1)
        heap_free_b(obj);
}

/* Refreshes the sprite of each of the object's five child pointers (+0x04, +0x08, +0x0C, +0x10, +0x14)
   with sprite_update_cd0. */
void obj_free_ptr_fields_b(struct Obj *obj)
{
    void **children = &obj->klass04;

    sprite_update_cd0(obj->klass04);
    sprite_update_cd0(children[1]);
    sprite_update_cd0(obj->child0C);
    sprite_update_cd0(obj->unk10);
    sprite_update_cd0(obj->unk14);
}

/* Releases the five child objects of obj (empty slots are skipped). If bit 0 of flags is set,
   obj's own memory is freed too. */
void obj_free_ptr_fields_c(struct Obj *obj, u32 flags)
{
    void **p = &obj->klass04;

    if (obj->klass04 != 0)
        release_obj_131c(obj->klass04);
    if (p[1] != 0)
        release_obj_131c(p[1]);
    if (obj->child0C != 0)
        release_obj_131c(obj->child0C);
    if (obj->unk10 != 0)
        release_obj_131c(obj->unk10);
    if (obj->unk14 != 0)
        release_obj_131c(obj->unk14);
    if (flags & 1)
        heap_free_b(obj);
}

/* Unlinks the child sprite (SpriteEntry flags12 bit 5, SPRITE_ENTRY_UNLINKED) and clears the object's unk1A. */
void obj_set_child_flag20(struct Obj *obj)
{
    ((u8 *)obj->child0C)[0x12] |= 0x20;
    obj->unk1A = 0;
}
