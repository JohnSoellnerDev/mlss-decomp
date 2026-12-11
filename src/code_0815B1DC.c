#include "global.h"

struct LayerSetup
{
    const void *bg1Map;     /* BG1 tile map and its extra word (obj_setup_tiles) */
    u32 bg1Extra;
    const void *bg3Map;     /* BG3 tile map and its extra word */
    u32 bg3Extra;
    u8 *records;            /* object placement records, 0x10 bytes each, ended by a zero word */
    const void *bg0Map;     /* BG0 tile map */
    u16 unk18;              /* level width in 256 px units */
    u8 filler1A;
    u8 unk1B;
    u8 filler1C[0x20 - 0x1C];
};

extern const struct LayerSetup gSceneLayerSetupTable[];

extern u8 gGameMode;

struct GameModeFlags
{
    u16 mode : 5;
    u16 bit5 : 1;
    u16 bit6 : 1;
    u16 sub7 : 3;
    u16 sub10 : 5;
    u16 bit15 : 1;
};

struct CamChar
{
    u32 unk00;
    s32 x;
    s32 y;
};

struct ClassObj
{
    u8 filler0[4];
    s32 posX;
    s32 posY;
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
    u8 kind;
    u8 filler26[0x2C - 0x26];
    u8 byte2C;
    u8 byte2D;
    u8 filler2E[0x30 - 0x2E];
    void *klass;
    u16 classIdx;
    u16 timer;                  /* bit 0: blinking/animating, bit 8: the button for this object is held */
    u32 angle;                  /* low half: frames left of the blink */
    struct SpriteObj *childA;
    struct SpriteObj *childB;
    s32 floorY;      /* the floor under the object (its y when it lands) */
};

struct SpriteObj
{
    u8 filler0[0x0C];
    u16 rotation; /* high byte: angle 0-255 */
    u16 counter;
    u8 filler10[0x12 - 0x10];
    u8 flags12;
    u8 filler13[0x1F - 0x13];
    u8 lo2 : 2;
    u8 b2 : 2;
    u8 b4 : 2;
    u8 b6 : 2;
    u8 filler20;
    u8 kind;
};

struct Bits12
{
    u8 filler0[0x12];
    u8 low : 5;
    u8 bit5 : 1;
    u8 high : 2;
};

struct ObjClassVt
{
    u8 filler0[0x30];
    s16 thisOffset30;
    u16 filler32;
    void (*fn34)(void *self, void *fn);
};

struct ClassVt
{
    u8 filler0[8];
    s16 thisOffset;
    u16 filler0A;
    void (*destroy)(void *self, u32 flags); /* flags bit 0: free the object too */
};

/* An object in the scene's pool: its class table sits at 0x30. */
struct PoolEntry
{
    u8 filler0[0x30];
    struct ClassVt *table;
};

/* The transition scene (code_081599D8 HblankFxState, code_0815E288 TransScene). */
struct GameVars
{
    u8 filler0[0x1C];
    u8 tileBufs[3][0x824];      /* tile buffer sets (code_081612F0 TileObj) */
    s32 bg1OffsetX;             /* BG1 offset added to the camera scroll, 24.8 fixed point */
    s32 bg1OffsetY;
    s32 bg3OffsetX;             /* BG3 offset; BG0 scrolls at a quarter of it */
    s32 bg3OffsetY;
    struct PoolEntry *objects[0x100];
    struct CamChar *heroA;      /* the lead character (code_0815CA80 LEAD_CHAR) */
    struct CamChar *heroB;      /* the second character */
    s16 unk1CA0;                /* speed passed to every object's update */
    u8 filler1CA2[0x1CA4 - 0x1CA2];
    s32 scrollX;                /* BG1 scroll (camera), 24.8 fixed point */
    s32 scrollY;
    u8 filler1CAC[0x1CB0 - 0x1CAC];
    u16 unk1CB0;
    u8 filler1CB2[0x1CB4 - 0x1CB2];
    u16 flags1CB4;              /* bit 0: the camera follows the lead character */
    u8 filler1CB6[0x1CB8 - 0x1CB6];
    void *spriteObj1CB8;        /* obj_update_sprites_e130 */
    void *cam1CBC;              /* the camera object (cam_start_wobble, cam_follow_target) */
    u8 filler1CC0[0x1CC2 - 0x1CC0];
    u16 unk1CC2;
    u8 filler1CC4[0x1E88 - 0x1CC4];
    void *banner;               /* five-part banner (obj_release_children_5) */
    void *group9;               /* nine more sprites (obj_release_children_9) */
    void *window;               /* text window (window_destroy) */
    u8 filler1E94[0x1E9C - 0x1E94];
    u16 unk1E9C;
    u16 jumpSpeed;              /* upward speed a jumping object starts with */
    u8 filler1EA0[0x1EA2 - 0x1EA0];
    u8 level;                   /* index into gSceneLayerSetupTable */
};

extern u8 gClassE7a0[];
extern u8 gClassE7e0[];
extern u8 *gUnk_03001020;
extern u8 gSys[];
struct SysKeys2A
{
    u8 filler0[0x2A];
    u16 keys;
};
extern u8 gUnk_0203FFB8[];
/* gUnk_0203FFB8: the object list, its head at 0x3C */
struct ListHeadX
{
    u8 filler0[0x3C];
    u32 head3C;
};
extern u32 gUnk_03000D48;
extern u32 gUnk_03000D4C;
extern u16 gUnk_02000010;
extern u16 gUnk_02000012;
extern u16 gUnk_02000014;
extern u16 gUnk_02000016;
extern u16 gUnk_0200001C;
extern u16 gUnk_0200001E;
extern u16 gUnk_02000050;
void update_obj_list(void);
void obj_list_pass_0a8c(void);
void obj_scroll_tile_ring(u8 *game, s32 x, s32 y);
extern const u8 gSlotTable[];
u32 mt19937_next(void);
u32 obj_step_by_state(struct ClassObj *obj, u32 view, s16 speed, u32 cmd_arg);
s32 rand_below(s32 n, u32 seed);
void set_slot_value(u32 id, s32 value);
void obj_step_pos18(void *pos, s32 delta);
struct SpriteObj *obj_get_sprite(void *obj);
void obj_set_sprite_kind(void *obj, u32 kind);
void obj_init_from_record(void *obj, void *record);
void obj_finish_sprites_c0(void *obj);
void obj_create_sprite(void *obj, u32 zero);
void *create_obj_de4(u32 a, u32 b, u32 c, s32 d, s32 e, s32 f, s32 g);
void obj_load_record(void *obj, u32 a, s32 b, u32 c, u32 d);
void sprite_update_cd0(void *sprite);
void obj_release_children_5(void *obj, u32 flags);
void obj_release_children_9(void *obj, u32 flags);
void window_destroy(void *win, u32 flags);
void obj_free_tile_bufs(void *obj);
void obj_release_sprite(void *obj);
u32 view_coord(u32 a, s32 b);
void cam_start_wobble(void *cam, s32 value);
void *heap_alloc2(u32 size, u32 pool, const u8 *tag, u32 zero);
void obj_finish_sprites(void *obj);
void *set_class_e8e0_ex(void *obj, void *rec, u32 idx);
void *set_class_e820_ex(void *obj, void *rec, u32 idx);
void *set_class_e760_ex(void *obj, void *rec, u32 idx);
void *set_class_e720_ex(void *obj, void *rec, u32 idx);
void *set_class_e6e0_ex(void *obj, void *rec, u32 idx);
void *set_class_e6a0_ex(void *obj, void *rec, u32 idx);
void *set_class_e660_ex(void *obj, void *rec, u32 idx);
void *set_class_e5e0_ex(void *obj, void *rec, u32 idx);
void *set_class_e5a0_ex(void *obj, void *rec, u32 idx);
void *set_class_e560_ex(void *obj, void *rec, u32 idx);
void *set_class_e520_ex(void *obj, void *rec, u32 idx);
void *set_class_e4e0_ex(void *obj, void *rec, u32 idx);
u32 obj_init_e8a0(void *obj, void *rec, u32 idx);
u32 obj_init_e620(void *obj, void *rec, u32 idx);
struct ClassObj *set_class_e7e0_ex(struct ClassObj *obj, void *rec, u16 idx);
struct ClassObj *set_class_e7a0_ex(struct ClassObj *obj, void *rec, u16 idx);
extern const u8 gHeapTagSpawnE8e0A[];
extern const u8 gHeapTagSpawnE8e0B[];
extern const u8 gHeapTagSpawnE8a0[];
extern const u8 gHeapTagSpawnE820[];
extern const u8 gHeapTagSpawnE7e0[];
extern const u8 gHeapTagSpawnE7a0[];
extern const u8 gSpawnTagKoum[];
extern const u8 gSpawnTagKoub[];
extern const u8 gSpawnTagCoin[];
extern const u8 gSpawnTagCgoa[];
extern const u8 gSpawnTagJump[];
extern const u8 gSpawnTagJumb[];
extern const u8 gSpawnTagPuku[];
extern const u8 gSpawnTagDenc[];
extern const u8 gSpawnTagLamp[];
extern const u8 gSpawnTagFlam[];

/* States of the class-E7e0 dropping object (obj_cmd_follow_a). */
enum DropState
{
    DROP_STATE_IDLE,    /* inactive, nothing to do */
    DROP_STATE_WAIT,    /* hangs until the lead character comes near */
    DROP_STATE_FALL,    /* short wind-up, then falls under gravity */
    DROP_STATE_LANDED,  /* landing sprite shown for a moment */
    DROP_STATE_DONE     /* landed and settled */
};

struct KlassInit
{
    u8 filler0[0x10];
    s16 thisOffset10;
    u16 filler12;
    u32 (*fn14)(void *self, u32 a, u32 b, u32 c, u32 d);
};

struct KlassUpdate
{
    u8 filler0[0x18];
    s16 thisOffset18;
    u16 filler1A;
    void (*fn1C)(void *self, u32 arg);
};

void obj_setup_tiles(void *obj, const void *src, u32 w, u32 h, u32 x, u32 y, void *vram, u32 extra);
void *obj_create_group_e4a0(void *banner);
void *obj_create_group_e714(void *group);
void *obj_spawn_by_kind(void *game, u8 *record);
extern const u8 gHeapTagGroupA[];
extern const u8 gHeapTagGroupB[];
extern u8 gGameMode;
/* Starts a scene for its level: resets the scrolling and the layer state, spawns one object per
   record of the level's setup (up to 256; the list ends at a record whose first word is 0) and
   clears the rest, uploads the three background maps into their tile buffers, creates the banner
   and group objects, and clears the window. Levels above 3 clear the game-mode bit 5. */
void scene_init_objects(struct GameVars *scene)
{
    u8 *objRecord;
    void **groupSlot;
    s32 i;

    scene->bg1OffsetX = 0;
    scene->bg1OffsetY = 0;
    scene->bg3OffsetX = 0;
    scene->bg3OffsetY = 0;
    scene->unk1CA0 = scene->unk1E9C;
    scene->scrollX = 0;
    scene->scrollY = 0;
    scene->unk1CB0 = 0;
    scene->unk1CC2 = gSceneLayerSetupTable[scene->level].unk1B;

    objRecord = gSceneLayerSetupTable[scene->level].records;
    for (i = 0; i < 0x100 && *(u32 *)objRecord != 0; i++)
    {
        scene->objects[i] = obj_spawn_by_kind(scene, objRecord);
        objRecord += 0x10;
    }
    for (; i < 0x100; i++)
        scene->objects[i] = 0;

    scene->heroA = (struct CamChar *)scene->objects[0];
    scene->heroB = (struct CamChar *)scene->objects[1];

    obj_setup_tiles(scene->tileBufs[0], gSceneLayerSetupTable[scene->level].bg1Map,
                    (s16)(gSceneLayerSetupTable[scene->level].unk18 << 5), 0x20, 0, 0, (void *)0x0600A000,
                    gSceneLayerSetupTable[scene->level].bg1Extra);
    obj_setup_tiles(scene->tileBufs[1], gSceneLayerSetupTable[scene->level].bg3Map,
                    (s16)(gSceneLayerSetupTable[scene->level].unk18 << 5), 0x20, 0, 0, (void *)0x06008800,
                    gSceneLayerSetupTable[scene->level].bg3Extra);
    obj_setup_tiles(scene->tileBufs[2], gSceneLayerSetupTable[scene->level].bg0Map, 0x60, 0x20, 0, 0,
                    (void *)0x0600F000, 0);

    groupSlot = &scene->banner;
    *groupSlot = obj_create_group_e4a0(heap_alloc2(0x4C, 1, gHeapTagGroupA, 0));
    groupSlot = &scene->group9;
    *groupSlot = obj_create_group_e714(heap_alloc2(0x60, 1, gHeapTagGroupB, 0));
    scene->window = 0;

    if (scene->level > 3)
        ((struct GameModeFlags *)&gGameMode)->bit5 = 0;
}

/* The class table (GCC 2 vtable) of a scene object as transition_scene_step calls it: each entry
   has the `this` adjustment it needs before it. */
struct StepVt
{
    u8 filler0[8];
    s16 off8;
    u16 filler0A;
    void (*release)(void *obj, u32 mode); /* mode 3: destroy and free */
    s16 off10;
    u16 filler12;
    u32 (*update)(void *obj, void *tiles, s16 speed, void *scroll, u32 msg);
    s16 off18;
    u16 filler1A;
    void (*idle)(void *obj, void *scroll);
};

/* A scene character (GameVars.heroA / heroB) as transition_scene_step drives it. */
struct StepChar
{
    u8 filler0[4];
    s32 x;
    s32 y;
    u8 filler0C[0x14 - 0x0C];
    u16 unk14;
    u8 filler16[0x24 - 0x16];
    u8 state;
    u8 filler25[0x30 - 0x25];
    struct StepVt *table;
    u8 filler34[0x36 - 0x34];
    u16 flags; /* bit 0: hurt */
};

/* One of the scene's pooled objects as transition_scene_step drives it. */
struct StepObj
{
    u8 filler0[4];
    s32 x;
    u8 filler08[0x25 - 0x08];
    u8 kind; /* the placement record's kind (obj_spawn_by_kind) */
    u8 unk26;
    u8 filler27[0x2E - 0x27];
    u8 flags2E; /* bit 0: near the screen */
    u8 filler2F;
    struct StepVt *table;
    s16 unk34;
};

/* a position in 24.8 fixed point */
struct StepPos
{
    s32 x;
    s32 y;
};

struct HalfBit0
{
    u16 b0 : 1;
    u16 rest : 15;
};

/* gGameMode bit 6, read as a signed bit */
struct GameModeBit6
{
    s8 lo6 : 6;
    s8 bit6 : 1;
    s8 bit7 : 1;
};

/* Frees everything the transition scene owns: each pooled object through its class's
   destructor, then the banner, the nine-sprite group, the text window and the three tile
   buffer sets' tiles. */
void scene_free_objects(struct GameVars *scene)
{
    struct PoolEntry *obj;
    struct ClassVt *table;
    void **slot;
    s32 i;

    for (i = 0; i < 0x100; i++)
    {
        obj = scene->objects[i];
        if (obj != 0)
        {
            table = obj->table;
            table->destroy((u8 *)obj + table->thisOffset, 3);
        }
        scene->objects[i] = 0;
    }

    slot = &scene->banner;
    if (*slot != 0)
    {
        obj_release_children_5(*slot, 3);
        *slot = 0;
    }
    slot = &scene->group9;
    if (*slot != 0)
    {
        obj_release_children_9(*slot, 3);
        *slot = 0;
    }
    slot = &scene->window;
    if (*slot != 0)
    {
        window_destroy(*slot, 3);
        *slot = 0;
    }
    obj_free_tile_bufs(scene->tileBufs[0]);
    obj_free_tile_bufs(scene->tileBufs[1]);
    obj_free_tile_bufs(scene->tileBufs[2]);
}

void camera_follow_chars(struct GameVars *scene);
u32 obj_overlap_box(void *a, void *b);
u32 cam_target_within_range(void *cam, s32 *a, s32 *b);
void cam_start_scroll_to(void *cam, s32 value);
void obj_set_child_flag20(void *obj);
void obj_update_sprites_e130(void *obj);
void obj_update_y_limit(void *obj, void *tiles);
void cam_scroll_anim(void *cam, u8 flag);
void cam_follow_target(void *cam, struct StepPos *pos);
s32 transition_scene_step(struct GameVars *game)
{
    s32 result;
    struct StepPos cam;
    s32 pos[2];
    s32 i;
    s32 j;

    result = 0;
    cam = *(struct StepPos *)&game->scrollX;
    {
        s32 dx = ((struct StepChar *)game->heroA)->x - ((struct StepChar *)game->heroB)->x;

        if (dx > 0)
        {
            if ((dx >> 8) > 0)
                ((struct StepChar *)game->heroB)->unk14 += mt19937_next() % 3;
        }
        else if (dx < 0)
        {
            if ((-dx >> 8) > 0)
                ((struct StepChar *)game->heroB)->unk14 -= mt19937_next() % 3;
        }
    }
    camera_follow_chars(game);
    {
        struct StepChar **hero = (struct StepChar **)&game->heroA;
        u32 mode;
        u32 follow;

        (*hero)->table->update((u8 *)*hero + (*hero)->table->off10, game->tileBufs[0], game->unk1CA0, &game->scrollX, 0);
        mode = game->flags1CB4;
        follow = 1;
        follow &= mode;
        if (follow)
        {
            cam_scroll_anim(game->cam1CBC, ((struct GameModeBit6 *)&gGameMode)->bit6);
            if (((*hero)->flags ^ 1) & 1)
            {
                s32 v = *(s32 *)((u8 *)game->cam1CBC + 0x508) >> 8;

                if (v > 10)
                    obj_set_sprite_kind(*hero, 0);
                else if (v > 4)
                    obj_set_sprite_kind(*hero, 4);
                else if (v > -5)
                    obj_set_sprite_kind(*hero, 5);
                else
                    obj_set_sprite_kind(*hero, 6);
            }
            *(struct StepPos *)pos = *(struct StepPos *)&((struct StepChar *)game->heroA)->x;
            pos[0] -= game->scrollX;
            pos[1] -= game->scrollY;
            cam_follow_target(game->cam1CBC, (struct StepPos *)pos);
        }
        obj_update_y_limit(game->heroA, game->tileBufs[0]);
    }
    {
        struct StepChar **hero = (struct StepChar **)&game->heroB;

        (*hero)->table->update((u8 *)*hero + (*hero)->table->off10, game->tileBufs[1], game->unk1CA0, &game->scrollX, 0);
        obj_update_y_limit(*hero, game->tileBufs[1]);
    }

    for (i = 2; i < 0x100; i++)
    {
        struct StepObj *obj = (struct StepObj *)game->objects[i];
        s32 visible;
        u8 *flags;

        if (obj == NULL)
            continue;
        if (obj->x >= game->scrollX - 0x2000 && obj->x <= game->scrollX + 0x11000)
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
                obj->table->update((u8 *)obj + obj->table->off10, 0, 0, &game->scrollX, 3);
            }
        }
        else
        {
            s32 on = obj->flags2E & 1;

            flags = &obj->flags2E;
            if (on)
            {
                *flags &= 0xFE;
                obj->table->update((u8 *)obj + obj->table->off10, 0, 0, &game->scrollX, 4);
            }
        }

        switch (obj->kind)
        {
        case 2:
            if (*flags & 1)
                obj->table->update((u8 *)obj + obj->table->off10, game->tileBufs[0], game->unk1CA0, &game->scrollX, 0);
            break;
        case 4:
            if (obj->unk26 == 1)
                obj->unk34 = (game->scrollX - cam.x) * 3;
            else
                obj->unk34 = (game->scrollX - cam.x) * 3 / 2;
            obj->table->update((u8 *)obj + obj->table->off10, 0, 0, &game->scrollX, 0);
            break;
        case 5:
            if (*flags & 1)
            {
                struct StepChar **hero = (struct StepChar **)&game->heroA;

                if (obj_overlap_box(obj, *hero))
                    (*hero)->table->update((u8 *)*hero + (*hero)->table->off10, game->tileBufs[0], game->unk1CA0, &game->scrollX, 5);
                obj->table->update((u8 *)obj + obj->table->off10, game->tileBufs[0], game->unk1CA0, &game->scrollX, 0);
            }
            break;
        case 6:
            if (*flags & 1)
            {
                struct StepChar **hero = (struct StepChar **)&game->heroB;

                if (obj_overlap_box(obj, *hero))
                    (*hero)->table->update((u8 *)*hero + (*hero)->table->off10, game->tileBufs[1], game->unk1CA0, &game->scrollX, 5);
                obj->table->update((u8 *)obj + obj->table->off10, game->tileBufs[1], game->unk1CA0, &game->scrollX, 0);
            }
            break;
        case 7:
            if (*flags & 1)
            {
                struct StepChar *heroA;

                if (obj_overlap_box(game->objects[i], game->heroA))
                {
                    heroA = (struct StepChar *)game->heroA;
                    heroA->table->update((u8 *)heroA + heroA->table->off10, game->tileBufs[0], game->unk1CA0, &game->scrollX, 5);
                }
                if (obj->table->update((u8 *)obj + obj->table->off10, game->tileBufs[0], game->unk1CA0, &game->scrollX, 0))
                {
                    struct StepObj *dead = (struct StepObj *)game->objects[i];

                    if (dead != NULL)
                        dead->table->release((u8 *)dead + dead->table->off8, 3);
                    game->objects[i] = NULL;
                }
            }
            break;
        case 9:
            if (cam_target_within_range(game->cam1CBC, &obj->x, &((struct StepChar *)game->heroA)->x))
                obj->table->update((u8 *)obj + obj->table->off10, game->tileBufs[0], game->unk1CA0, &game->scrollX, 7);
            if (obj_overlap_box(game->objects[i], game->heroA))
            {
                struct StepChar *heroA = (struct StepChar *)game->heroA;

                heroA->table->update((u8 *)heroA + heroA->table->off10, game->tileBufs[0], game->unk1CA0, &game->scrollX, 5);
            }
            obj->table->update((u8 *)obj + obj->table->off10, game->tileBufs[0], game->unk1CA0, &game->scrollX, 0);
            break;
        case 8:
        case 16:
            if (*flags & 1)
            {
                if (obj->unk26 == 1)
                {
                    if (obj->table->update((u8 *)obj + obj->table->off10, game->tileBufs[1], game->unk1CA0, &game->scrollX, 0))
                    {
                        struct StepObj *dead = (struct StepObj *)game->objects[i];

                        if (dead != NULL)
                            dead->table->release((u8 *)dead + dead->table->off8, 3);
                        game->objects[i] = NULL;
                    }
                }
                else
                {
                    if (obj->table->update((u8 *)obj + obj->table->off10, game->tileBufs[0], game->unk1CA0, &game->scrollX, 0))
                    {
                        struct StepObj *dead = (struct StepObj *)game->objects[i];

                        if (dead != NULL)
                            dead->table->release((u8 *)dead + dead->table->off8, 3);
                        game->objects[i] = NULL;
                    }
                }
            }
            break;
        case 11:
            if (obj->table->update((u8 *)obj + obj->table->off10, game->tileBufs[0], game->unk1CA0, &game->scrollX, 0))
            {
                struct StepObj *dead = (struct StepObj *)game->objects[i];

                if (dead != NULL)
                    dead->table->release((u8 *)dead + dead->table->off8, 3);
                game->objects[i] = NULL;
                ((struct StepChar *)game->heroA)->state = 6;
                ((struct StepChar *)game->heroB)->state = 6;
                result = 2;
            }
            break;
        case 12:
            if (*flags & 1)
            {
                if (obj->table->update((u8 *)obj + obj->table->off10, game->tileBufs[0], game->unk1CA0, &game->scrollX, 0))
                {
                    result = 1;
                    obj_set_child_flag20(*(void **)(gUnk_03001020 + 0x1CB8));
                }
            }
            break;
        case 13:
            if (*flags & 1)
                obj->table->update((u8 *)obj + obj->table->off10, game->tileBufs[1], game->unk1CA0, &game->scrollX, 0);
            break;
        case 14:
            if (*flags & 1)
            {
                struct StepChar **hero = (struct StepChar **)&game->heroA;

                if (obj_overlap_box(obj, *hero))
                    (*hero)->table->update((u8 *)*hero + (*hero)->table->off10, game->tileBufs[0], game->unk1CA0, &game->scrollX, 5);
                obj->table->update((u8 *)obj + obj->table->off10, game->tileBufs[0], game->unk1CA0, &game->scrollX, 0);
            }
            break;
        case 15:
            obj->table->update((u8 *)obj + obj->table->off10, game->tileBufs[0], game->unk1CA0, &game->scrollX, 0);
            break;
        case 17:
        {
            u32 hit = obj_overlap_box(obj, game->heroA);

            if (hit)
            {
                struct StepObj *dead;

                set_slot_value(0x51, -1);
                cam_start_scroll_to(game->cam1CBC, 0x10000);
                dead = (struct StepObj *)game->objects[i];
                if (dead != NULL)
                    dead->table->release((u8 *)dead + dead->table->off8, 3);
                game->objects[i] = NULL;
            }
            else
            {
                obj->table->update((u8 *)obj + obj->table->off10, game->tileBufs[0], game->unk1CA0, &game->scrollX, hit);
            }
            break;
        }
        case 18:
            obj->table->update((u8 *)obj + obj->table->off10, game->tileBufs[1], game->unk1CA0, &game->scrollX, 0);
            break;
        }
    }

    for (j = 0; j < 0x100; j++)
    {
        struct StepObj *o = (struct StepObj *)game->objects[j];

        if (o != NULL)
            o->table->idle((u8 *)o + o->table->off18, &game->scrollX);
    }
    obj_update_sprites_e130(game->spriteObj1CB8);
    if (result == 1)
        return 1;
    if (result == 2)
        return 2;
    return 0;
}

/* Centres the scene's camera (BG1 scroll) between the two characters: 120 px left of and 140 px
   above their midpoint, kept within 0..(level width - 1) * 256 px horizontally (the level's
   gSceneLayerSetupTable entry gives its width in 256 px units) and 0..96 px vertically. */
void camera_follow_chars(struct GameVars *scene)
{
    /* the character slots are read as words, so they are read again after the scroll store */
    u32 *heroA = (u32 *)&scene->heroA;
    u32 *heroB;
    s32 *scrollX;
    u32 a;
    u32 b;
    s32 ax;
    s32 bx;
    s32 x;
    s32 y;
    s32 dx;

    a = *heroA;
    heroB = (u32 *)&scene->heroB;
    b = *heroB;
    ax = ((struct CamChar *)a)->x;
    bx = ((struct CamChar *)b)->x;
    dx = ax - bx;
    /* positions are 24.8 fixed point */
    scene->scrollX = bx + dx / 2 - 0x7800;
    scrollX = &scene->scrollX;
    scene->scrollY = (((struct CamChar *)*heroB)->y + ((struct CamChar *)*heroA)->y) / 2 - 0x8C00;

    x = *scrollX;
    if (x < 0)
    {
        *scrollX = 0;
    }
    else
    {
        s32 xPixels = x >> 8;
        s32 lastBlock = gSceneLayerSetupTable[scene->level].unk18 - 1;
        if (xPixels >= (lastBlock << 8))
        {
            *scrollX = lastBlock << 16;
        }
    }

    y = scene->scrollY;
    if (y < 0)
    {
        scene->scrollY = 0;
    }
    else if ((y >> 8) > 0x5F)
    {
        scene->scrollY = 0x6000;
    }
}

/*
 * Allocates and constructs the scene object a placement record asks for (its kind is
 * record[0xC]); each kind has its own size, heap tag and constructor. Returns the new
 * object, or NULL for an unknown kind (3, 10).
 */
void *obj_spawn_by_kind(void *game, u8 *record)
{
    struct ClassObj *obj;
    struct KlassInit *klass;
    const u8 *heapTag;

    switch (record[0xC])
    {
    case 0:
        heapTag = gHeapTagSpawnE8e0A;
        goto spawn_e8e0;
    case 1:
        heapTag = gHeapTagSpawnE8e0B;
    spawn_e8e0:
        obj = set_class_e8e0_ex(heap_alloc2(0x48, 1, heapTag, 0), record, 0);
        klass = (struct KlassInit *)obj->klass;
        klass->fn14((u8 *)obj + klass->thisOffset10, 0, 0, 0, 1);
        return obj;
    case 2:
        obj = (struct ClassObj *)obj_init_e8a0(heap_alloc2(0x44, 1, gHeapTagSpawnE8a0, 0), record, 0);
        return obj;
    case 4:
        obj = set_class_e820_ex(heap_alloc2(0x40, 1, gHeapTagSpawnE820, 0), record, 0);
        obj_finish_sprites(obj);
        return obj;
    case 5:
        obj = (struct ClassObj *)set_class_e7e0_ex(heap_alloc2(0x44, 1, gHeapTagSpawnE7e0, 0), record, 0);
        return obj;
    case 6:
        obj = (struct ClassObj *)set_class_e7a0_ex(heap_alloc2(0x44, 1, gHeapTagSpawnE7a0, 0), record, 0);
        return obj;
    case 7:
        obj = (struct ClassObj *)set_class_e760_ex(heap_alloc2(0x3C, 1, gSpawnTagKoum, 0), record, 0);
        return obj;
    case 9:
        obj = (struct ClassObj *)set_class_e720_ex(heap_alloc2(0x3C, 1, gSpawnTagKoub, 0), record, 0);
        return obj;
    case 8:
        obj = (struct ClassObj *)set_class_e6e0_ex(heap_alloc2(0x38, 1, gSpawnTagCoin, 0), record, 0);
        return obj;
    case 16:
        /* shares kind 8's heap tag */
        obj = (struct ClassObj *)set_class_e6a0_ex(heap_alloc2(0x38, 1, gSpawnTagCoin, 0), record, 0);
        return obj;
    case 11:
        obj = (struct ClassObj *)set_class_e660_ex(heap_alloc2(0x38, 1, gSpawnTagCgoa, 0), record, 0);
        return obj;
    case 12:
        obj = (struct ClassObj *)obj_init_e620(heap_alloc2(0x3C, 1, gSpawnTagJump, 0), record, 0);
        return obj;
    case 13:
        obj = (struct ClassObj *)set_class_e5e0_ex(heap_alloc2(0x38, 1, gSpawnTagJumb, 0), record, 0);
        return obj;
    case 14:
        obj = (struct ClassObj *)set_class_e5a0_ex(heap_alloc2(0x38, 1, gSpawnTagPuku, 0), record, 0);
        return obj;
    case 17:
        obj = (struct ClassObj *)set_class_e520_ex(heap_alloc2(0x40, 1, gSpawnTagDenc, 0), record, 0);
        return obj;
    case 15:
        obj = (struct ClassObj *)set_class_e560_ex(heap_alloc2(0x3C, 1, gSpawnTagLamp, 0), record, 0);
        return obj;
    case 18:
        obj = (struct ClassObj *)set_class_e4e0_ex(heap_alloc2(0x38, 1, gSpawnTagFlam, 0), record, 0);
        return obj;
    default:
        return NULL;
    }
}


/* Per-frame scroll update of the transition scene: runs the object list passes, refreshes the
   three tile rings from the camera scroll, and writes the BG0/BG1/BG3 scroll and BLDCNT shadows. */
void update_bg_scroll_shadows(void *node)
{
    struct GameVars *game = *(struct GameVars **)((u8 *)node + 0x14);
    u8 *sys;
    u32 *oamCurSlot;
    struct ListHeadX *list;
    u32 oamCur;
    vu16 *bg1Shadow;
    vu16 *bg3Shadow;
    s32 bg0ScrollX;
    s32 bg0ScrollY;

    update_obj_list();
    obj_list_pass_0a8c();
    sys = gSys;
    oamCurSlot = (u32 *)(sys + 0x880);
    oamCur = *oamCurSlot;
    ((void (*)(u32, u32))gUnk_03000D48)(((struct ListHeadX *)gUnk_0203FFB8)->head3C,
        ((struct ListHeadX *)gUnk_0203FFB8)->head3C + 0xA14);
    list = (struct ListHeadX *)gUnk_0203FFB8;
    oamCur = ((u32 (*)(u32, u32))gUnk_03000D4C)(list->head3C, oamCur);
    *oamCurSlot = oamCur;

    obj_scroll_tile_ring(game->tileBufs[0], (game->bg1OffsetX + *(vs32 *)&game->scrollX) >> 8,
                         (game->bg1OffsetY + *(vs32 *)&game->scrollY) >> 8);
    obj_scroll_tile_ring(game->tileBufs[1], (game->bg3OffsetX + *(vs32 *)&game->scrollX) >> 8,
                         (game->bg3OffsetY + *(vs32 *)&game->scrollY) >> 8);
    obj_scroll_tile_ring(game->tileBufs[2], (game->bg3OffsetX + *(vs32 *)&game->scrollX) / 4 >> 8,
                         (game->bg3OffsetY + *(vs32 *)&game->scrollY) / 4 >> 8);

    bg1Shadow = &gUnk_02000014;
    *bg1Shadow++ = (game->bg1OffsetX + *(vs32 *)&game->scrollX) >> 8;
    *bg1Shadow = (game->bg1OffsetY + *(vs32 *)&game->scrollY) >> 8;
    bg3Shadow = &gUnk_0200001C;
    *bg3Shadow++ = (game->bg3OffsetX + *(vs32 *)&game->scrollX) >> 8;
    *bg3Shadow = (game->bg3OffsetY + *(vs32 *)&game->scrollY) >> 8;
    bg0ScrollX = (game->bg3OffsetX + *(vs32 *)&game->scrollX) / 4 >> 8;
    gUnk_02000010 = bg0ScrollX;
    bg0ScrollY = (game->bg3OffsetY + *(vs32 *)&game->scrollY) / 4 >> 8;
    gUnk_02000012 = bg0ScrollY;
    gUnk_02000050 = 0x1F44;
}

/* Runs one command on an object: 1 calls its class hook, 5 arms the timer and switches the
 * sprite kind, 12 drops it to state 2 after picking a random slot for kind-0 objects; any
 * other command is passed on to obj_step_by_state. */
u32 obj_command(struct ClassObj *obj, u32 view, u16 speed, u32 cmd_arg, u8 cmd)
{
    struct ObjClassVt *cls;
    u8 *arg;
    struct SpriteObj *sprite;
    const u8 *slotTable;
    u8 kind;
    s32 slotIndex;
    u32 random;
    int timerClear;

    switch (cmd)
    {
    case 1:
        cls = (struct ObjClassVt *)obj->klass;
        arg = (u8 *)obj + cls->thisOffset30;
        ((void (*)(void *))cls->fn34)(arg);
        break;
    case 2:
        break;
    case 5:
        timerClear = obj->timer ^ 1;
        if ((((long)((u16)timerClear)) & 1) != 0)
        {
            u16 flag = 1;
            obj->timer = obj->timer | flag;
            *(u16 *)&obj->angle = 0x96;
            obj_step_pos18(*(void **)(gUnk_03001020 + 0x1CB8), -3);
            sprite = obj_get_sprite(obj);
            kind = sprite->kind;
            *((u8 *)obj + 0x42) = kind;
            if (obj->kind == 0)
                obj_set_sprite_kind(obj, 0x28);
            else
                obj_set_sprite_kind(obj, 0x29);
        }
        break;
    case 13:
        obj->state = 8;
        break;
    case 12:
        if (obj->kind == 0)
        {
            slotTable = gSlotTable;
            random = mt19937_next();
            slotIndex = rand_below(0x24, random);
            set_slot_value(slotTable[slotIndex], -1);
        }
        obj->vy = 0xFC18;
        obj->state = 2;
        break;
    default:
        return obj_step_by_state(obj, view, (s16)speed, cmd_arg);
    }
    return 0;
}

s32 view_angle(void *view, s32 x, s32 y);
void obj_apply_092c(void *obj, u32 view, s32 speed);
/* Steps a jumping object by its state: idle (0, 9), ready on the ground (2: the jump button sets
   timer bit 8, a press jumps and the sprite tilts to the slope under it), in the air (3: lands, wobbles
   the camera for kind 0 and either goes back to ready or slides (4) on a steep slope), slides until
   it leaves the screen (5), and settles on the floor (8). Then it runs the physics step, updates the
   child object and counts down the blink. Returns 0. */
u32 obj_step_by_state(struct ClassObj *obj, u32 view, s16 speed, u32 cmd_arg)
{
    s32 angle;

    switch (obj->state)
    {
    case 0:
    case 9:
        break;
    case 2:
        if (obj->kind == 0)
        {
            if (((struct SysKeys2A *)gSys)->keys & 1)
                obj->timer |= 0x100;
            else
                obj->timer &= ~0x100;
        }
        else if (obj->kind == 1)
        {
            if (((struct SysKeys2A *)gSys)->keys & 2)
                obj->timer |= 0x100;
            else
                obj->timer &= ~0x100;
        }
        if (obj->timer & 0x100)
        {
            set_slot_value(0x2F, -1);
            obj->vy = -((struct GameVars *)gUnk_03001020)->jumpSpeed;
            obj->state = 3;
        }
        else if (obj->posY >= obj->floorY)
        {
            if (obj->kind == 0)
                angle = -view_angle((void *)view, obj->posX - 0x800, obj->posX + 0x800);
            else if (obj->kind == 1)
                angle = -view_angle((void *)view, obj->posX - 0x400, obj->posX + 0x400);
            obj_get_sprite(obj)->rotation = angle << 8;
        }
        break;
    case 3:
        if (obj->posY >= obj->floorY)
        {
            s32 slope;

            obj->timer &= ~0x100;
            if (obj->kind == 0)
                cam_start_wobble(((struct GameVars *)gUnk_03001020)->cam1CBC, (s16)obj->vy);
            slope = view_angle((void *)view, obj->posX - 0x800, obj->posX + 0x800);
            if (slope <= 0x30 || slope >= 0xD0)
            {
                obj->state = 2;
            }
            else
            {
                obj->unk14 = 0;
                obj->state = 4;
            }
        }
        break;
    case 4:
        if ((obj->posY >> 8) > 0xFF)
        {
            obj->state = 5;
            obj->vy = 0;
        }
        obj->unk14 = 0;
        obj->unk1C = 0;
        obj->unk20 = 0;
        obj_get_sprite(obj)->rotation = (*(struct SpriteObj **)obj)->rotation - 0x100;
        break;
    case 5:
        obj->state = 6;
        break;
    case 8:
    {
        s32 floor;

        obj_get_sprite(obj)->rotation = 0;
        obj->unk14 = 0;
        floor = obj->floorY;
        if (obj->posY > floor)
        {
            obj->posY = floor;
            obj->vy = 0;
        }
        break;
    }
    }
    obj_apply_092c(obj, view, speed);
    if (obj_get_sprite(obj) != 0 && (obj->timer & 1))
    {
        if (obj->childA != 0)
        {
            struct KlassInit *klass = (struct KlassInit *)((struct PoolEntry *)obj->childA)->table;

            if (klass->fn14((u8 *)obj->childA + klass->thisOffset10, view, speed, cmd_arg, 0) != 0)
            {
                if (obj->childA != 0)
                {
                    struct ClassVt *table = ((struct PoolEntry *)obj->childA)->table;

                    table->destroy((u8 *)obj->childA + table->thisOffset, 3);
                }
                obj->childA = 0;
            }
            else
            {
                struct KlassUpdate *update = (struct KlassUpdate *)((struct PoolEntry *)obj->childA)->table;

                update->fn1C((u8 *)obj->childA + update->thisOffset18, cmd_arg);
            }
        }
        if ((s16)--*(u16 *)&obj->angle < 0)
        {
            obj->timer &= ~1;
            ((struct Bits12 *)obj_get_sprite(obj))->bit5 = 0;
        }
        else if ((s16)*(u16 *)&obj->angle <= 0x81)
        {
            obj_set_sprite_kind(obj, *((u8 *)obj + 0x42));
            if (*(u16 *)&obj->angle & 8)
                ((struct Bits12 *)obj_get_sprite(obj))->bit5 = 0;
            else
                ((struct Bits12 *)obj_get_sprite(obj))->bit5 = 1;
        }
    }
    return 0;
}

/* Constructor of the dropping object (scene object kind 5, class E7e0, commands in obj_cmd_follow_a):
 * sets it up from its placement record, idle, and gives it two hidden child sprites: the hanging
 * marker (record 0x1C, counter byte2C, on the object's layer byte2D - 1) and the landing sprite
 * (record 0x1B). Returns obj. */
struct ClassObj *set_class_e7e0_ex(struct ClassObj *obj, void *record, u16 classIdx)
{
    u32 flags;

    obj_init_from_record(obj, record);
    obj->klass = gClassE7e0;
    obj->classIdx = classIdx;
    obj->state = DROP_STATE_IDLE;
    obj->timer = 0;
    obj->angle = 0;
    obj->childB = 0;
    obj->childA = 0;
    obj_create_sprite(obj, 0);

    obj->childA = create_obj_de4(4, 0x5008, 0, -1, -1, -1, -1);
    obj_load_record(obj->childA, 0x1C, -1, 0, 0);
    sprite_update_cd0(obj->childA);
    obj->childA->flags12 |= 0x20; /* hidden until armed */
    obj->childA->counter = obj->byte2C;
    obj->childA->lo2 = obj->byte2D - 1;
    obj->childA->b2 = obj->byte2D - 1;
    obj->childA->b4 = obj->byte2D - 1;
    obj->childA->b6 = obj->byte2D - 1;

    obj->childB = create_obj_de4(4, 0x5008, 0, -1, -1, -1, -1);
    obj_load_record(obj->childB, 0x1B, -1, 0, 0);
    sprite_update_cd0(obj->childB);
    flags = obj->childB->flags12;
    obj->childB->flags12 = flags | 0x20; /* hidden until it lands */
    return obj;
}

/* Command handler of the dropping object (class E7e0): command 3 arms it, 4 disarms it, and any
 * other command except 1 and 2 updates it. Once armed it hangs until the lead character is within
 * 0x82 pixels, then falls under gravity; on hitting the ground it plays sound 0x44, shakes the
 * camera and shows its landing sprite for 20 frames. Always returns 0. */
u32 obj_cmd_follow_a(struct ClassObj *obj, u32 ground, u16 gravity, u32 cmd_arg, u8 cmd)
{
    struct ObjClassVt *klass;
    struct SpriteObj *sprite;
    u8 *layer;
    s32 dist_to_lead;
    s32 fall_accel;

    switch (cmd)
    {
    case 3:
        klass = (struct ObjClassVt *)obj->klass;
        ((void (*)(void *))klass->fn34)((u8 *)obj + klass->thisOffset30);
        ((struct Bits12 *)obj->childA)->bit5 = 0; /* show the hanging marker */
        obj->state = DROP_STATE_WAIT;
        break;
    case 4:
        obj_release_sprite(obj);
        obj->state = DROP_STATE_IDLE;
        break;
    case 1:
    case 2:
        break;
    default:
        /* obj->angle holds the ground height under the object here (24.8 fixed point) */
        obj->angle = (s32)((s16)view_coord(ground, obj->posX) << 8);
        switch (obj->state)
        {
        case DROP_STATE_IDLE:
        case DROP_STATE_DONE:
            break;
        case DROP_STATE_WAIT:
            dist_to_lead = obj->posX - ((struct CamChar *)*(u32 *)(gUnk_03001020 + 0x1C98))->x;
            if (dist_to_lead <= 0x81FF)
            {
                obj->timer = 0xF;
                obj_set_sprite_kind(obj, 0x19);
                obj->state = DROP_STATE_FALL;
                break;
            }
            ((struct Bits12 *)obj->childA)->bit5 = 0;
            obj->childA->counter = 10;
            obj->childA->lo2 = obj_get_sprite(obj)->lo2 - 1;
            break;
        case DROP_STATE_FALL:
            obj->timer--;
            if ((s16)obj->timer > 0)
                break;
            obj_set_sprite_kind(obj, 0x1A);
            obj->unk14 += obj->unk1C;
            fall_accel = (s16)gravity;
            obj->vy += fall_accel + obj->unk20;
            obj->posX += (s16)obj->unk14;
            obj->posY += (s16)obj->vy;
            if (obj->posY > (s32)obj->angle)
            {
                /* landed: hide the marker, play the thud, show the landing sprite */
                ((struct Bits12 *)obj->childA)->bit5 = 1;
                set_slot_value(0x44, -1);
                sprite = obj_get_sprite(obj);
                layer = &obj->byte2D;
                sprite->lo2 = *layer - 1;
                obj_get_sprite(obj)->b2 = *layer - 1;
                obj_get_sprite(obj)->b4 = *layer - 1;
                ((struct Bits12 *)obj->childB)->bit5 = 0;
                cam_start_wobble(*(void **)(gUnk_03001020 + 0x1CBC), (s16)obj->vy);
                obj->timer = 0x14;
                obj->state = DROP_STATE_LANDED;
            }
            break;
        case DROP_STATE_LANDED:
            obj->timer--;
            if ((s16)obj->timer > 0)
                break;
            ((struct Bits12 *)obj->childB)->bit5 = 1;
            obj->state = DROP_STATE_DONE;
            break;
        }
        break;
    }
    return 0;
}

/* Constructor of scene object kind 6 (class E7a0): sets it up from its placement record, idle, and
 * gives it two hidden child sprites: record 0x20 (counter 0, on layer 2) and the landing sprite
 * (record 0x1B), like the dropping object's set_class_e7e0_ex. Returns obj. */
struct ClassObj *set_class_e7a0_ex(struct ClassObj *obj, void *record, u16 classIdx)
{
    obj_init_from_record(obj, record);
    obj->klass = gClassE7a0;
    obj->classIdx = classIdx;
    obj->state = 0;
    obj->timer = 0;
    obj->childB = 0;
    obj->childA = 0;
    obj_finish_sprites_c0(obj);

    obj->childA = create_obj_de4(4, 0x5008, 0, -1, -1, -1, -1);
    obj_load_record(obj->childA, 0x20, -1, 0, 0);
    sprite_update_cd0(obj->childA);
    obj->childA->counter = 0;
    obj->childA->lo2 = 2;
    obj->childA->b2 = 2;
    obj->childA->b4 = 2;
    obj->childA->flags12 |= 0x20; /* hidden */

    obj->childB = create_obj_de4(4, 0x5008, 0, -1, -1, -1, -1);
    obj_load_record(obj->childB, 0x1B, -1, 0, 0);
    sprite_update_cd0(obj->childB);
    {
        u32 flags = obj->childB->flags12;
        obj->childB->flags12 = flags | 0x20; /* hidden */
    }
    return obj;
}
