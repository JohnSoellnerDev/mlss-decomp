#include "global.h"

struct MapPose
{
    u8 filler0[0x4];
    u16 unk4;
    u16 unk6;
    u8 filler8[0x11 - 0x8];
    u8 flip;
    u8 flags;
};

struct MapPart
{
    u8 filler0[0xB4];
    s16 flagB4;
    u8 fillerB6[0xD8 - 0xB6];
    s32 targetX;
    s32 targetY;
    s32 targetH;
};

struct MapObj
{
    u8 filler0[0x08];
    struct MapPose *pose;
    u8 filler0C[0x10 - 0x0C];
    s32 posX;
    s32 posY;
    s32 posH;
    u16 loadPhase;
    u16 loadSel;
    u8 filler20[0x28 - 0x20];
    struct MapPart *part;
    struct MapObj *owner;
    struct MapObj *sprite;
    u8 filler34[0x38 - 0x34];
    s32 baseX;
    s32 baseY;
    s32 baseH;
    u8 filler44[0x4C - 0x44];
    void (*state)(struct MapObj *);
    u8 filler50[0x68 - 0x50];
    void (*handler68)(struct MapObj *);
    s32 link;
    u8 filler70[0x74 - 0x70];
    u8 tag;
    u8 filler75[0x77 - 0x75];
    u8 bits77;
    u8 mode78;
    u8 flags79;
    s16 motionStart;
    s16 motionSpeed;
    u8 filler7E[0x80 - 0x7E];
    s32 index;
    s32 targetX;
    s32 targetY;
    s32 targetH;
    u8 filler90[0x94 - 0x90];
    void *bgMap;
    void *unk98;
    s32 param9C;
    s32 radius;
    s32 wait;
    s32 angle;
    u16 timer;
    s16 dx;
    s16 dy;
    s16 dh;
};

void map_obj_begin_move(struct MapObj *obj);
void map_obj_wait_index(struct MapObj *obj);
void map_obj_wait_ready(struct MapObj *obj);
void map_obj_place_and_count(struct MapObj *obj);
void map_obj_count_down(struct MapObj *obj);
void effect_spawn_at(u32 type, s32 x, s32 y, s32 h, struct MapObj *owner);
void sprite_set_action(struct MapObj *obj, u32 action, u32 arg, u32 extra);
void start_motion(struct MapObj *obj);
void set_slot_value(u32 id, s32 value);
void sound_stop_song(u32 song);
s32 is_state_busy(void);
void wait_for_index(struct MapObj *obj);
void load_layer_columns(struct MapObj *obj);
void load_layer12_tiles(struct MapObj *obj, u32 unused);
void draw_layer_metatiles(struct MapObj *obj);
void map_view_load_map_state(struct MapObj *obj, u16 sel);
void dma_copy_or_queue(void *src, void *dst, u32 len, u32 unit, u32 flags);
void task_remove(void *node, u32 kind);
void heap_free_a(void *p);
u32 dma_cancel_request(u32 dst);
void obj_release(struct MapObj *obj);
void offset_three_words_camera(s32 *a, s32 *b, s32 *c, u32 d);
void slide_out_step(struct MapObj *obj);

extern const u8 gMapObjLoaderClass[];

/* Loads the map's layer data and tiles, draws its metatiles, then DMAs the background map to VRAM 0x06000000. */
void load_map_view(struct MapObj *obj)
{
    load_layer_columns(obj);
    load_layer12_tiles(obj, 0);
    draw_layer_metatiles(obj);
    dma_copy_or_queue(obj->bgMap, (void *)0x06000000, 0x3000, 0x20, 0);
}

/* Starts loading map area sel: the load phase is set to -5 (0xFFFB), then the area's map state is loaded. */
void begin_map_load(struct MapObj *obj, u16 sel)
{
    obj->loadPhase = 0xFFFB;
    obj->loadSel = sel;
    map_view_load_map_state(obj, obj->loadSel);
}

/* Tears down a map object loader: marks its class in the H slot, cancels its pending DMA to VRAM 0x06000000,
 * frees the wait, angle, bgMap and unk98 buffers that are set, and removes the object from its task list. */
void destroy_map_obj_loader(struct MapObj *obj, u32 arg)
{
    /* the loader keeps its class pointer in the H slot */
    obj->posH = (s32)gMapObjLoaderClass;
    dma_cancel_request(0x06000000);
    if (obj->wait != 0)
    {
        heap_free_a((void *)obj->wait);
    }
    if (obj->angle != 0)
    {
        heap_free_a((void *)obj->angle);
    }
    if (obj->unk98 != 0)
    {
        heap_free_a(obj->unk98);
    }
    if (obj->bgMap != 0)
    {
        heap_free_a(obj->bgMap);
    }
    task_remove(obj, arg);
}

struct Flags78Bits
{
    u8 low5 : 5;
    u8 kind : 3;
};

struct ObjFlags77
{
    u8 filler0[0x77];
    u8 lo5 : 5;
    u8 bit5 : 1;
    u8 bit6 : 1;
    u8 bit7 : 1;
};

static inline void inherit_flags_77(struct MapObj *parent, struct MapObj *child)
{
    ((struct ObjFlags77 *)child)->bit6 = ((struct ObjFlags77 *)parent)->bit6;
    ((struct ObjFlags77 *)child)->bit5 = ((struct ObjFlags77 *)parent)->bit5;
}

void slide_in_step(struct MapObj *obj);
void map_obj_hide_step(struct MapObj *obj);
void on_arrive(struct MapObj *obj);
void obj_list_push_default(struct MapObj *obj);
struct MapObj *obj_spawn(struct MapPart *part, u32 type, s32 x, s32 y, s32 h, u32 a, u32 b);

/* Once the countdown animation has finished: play action 6 with effect 0x10EE at the object, hand
   over to map_obj_hide_step, and spawn two pieces (types 0x408E and 0x408F, one map unit above and
   below it) that inherit its link, owner and parameters and slide in from 16/256 size. Plays sound 0xD3. */
void map_view_map_obj_setup_sprites(struct MapObj *obj)
{
    struct MapObj *upper;
    struct MapObj *lower;

    if (obj->pose->flags & 8)
    {
        sprite_set_action(obj, 6, 0, 0);
        effect_spawn_at(0x10EE, obj->baseX / 0x100, obj->baseY / 0x100, obj->baseH / 0x100, obj);
        obj->state = map_obj_hide_step;
        upper = obj_spawn(obj->part, 0x408E, obj->baseX / 0x100, obj->baseY / 0x100 + 1,
                          obj->baseH / 0x100 + obj->radius, ((u32)obj->pose->flip << 25) >> 31, 1);
        obj->sprite = upper;
        ((struct Flags78Bits *)&upper->mode78)->kind = 2;
        inherit_flags_77(obj, upper);
        upper->state = slide_in_step;
        upper->handler68 = on_arrive;
        upper->link = obj->link;
        upper->owner = obj->owner;
        obj_list_push_default(upper);
        upper->dx = 0x100;
        upper->timer = 0;
        upper->param9C = obj->param9C;
        upper->radius = obj->radius;
        upper->wait = obj->wait;
        upper->angle = obj->angle;
        upper->tag = obj->tag;
        upper->pose->unk4 = 0x10;
        upper->pose->unk6 = 0x10;
        lower = obj_spawn(obj->part, 0x408F, obj->baseX / 0x100, obj->baseY / 0x100 - 1,
                          obj->baseH / 0x100 + obj->radius, ((u32)obj->pose->flip << 25) >> 31, 1);
        upper->sprite = lower;
        ((struct Flags78Bits *)&lower->mode78)->kind = 2;
        inherit_flags_77(obj, lower);
        lower->state = slide_in_step;
        lower->handler68 = on_arrive;
        lower->link = obj->link;
        lower->owner = obj->owner;
        obj_list_push_default(lower);
        lower->dx = 0x100;
        lower->timer = 0;
        lower->param9C = obj->param9C;
        lower->radius = obj->radius;
        lower->wait = obj->wait;
        lower->angle = obj->angle;
        lower->tag = obj->tag;
        lower->pose->unk4 = 0x10;
        lower->pose->unk6 = 0x10;
        set_slot_value(0xD3, -1);
    }
}

/* Slides the object in from the right edge, 12 pixels per frame, until its slide position passes the
   320-pixel screen width; then it parks at the edge. When the part's active flag is cleared, it parks
   there and switches to slide_out_step. */
void slide_in_step(struct MapObj *obj)
{
    s32 camX;
    s32 camY;
    s32 camH;
    u16 slideX;

    slideX = obj->pose->unk4;
    if ((s16)obj->pose->unk4 <= 0x13F)
    {
        obj->pose->unk4 = slideX + 0xC;
        obj->pose->unk6 += 0xC;
        obj->posX = obj->baseX - 0x80;
        camX = obj->posX / 0x100;
        camY = obj->posY / 0x100;
        camH = obj->posH / 0x100;
        offset_three_words_camera(&camX, &camY, &camH, 0);
    }
    else
    {
        obj->pose->unk4 = 0x140;
        obj->pose->unk6 = 0x140;
    }
    if (obj->part->flagB4 == 0)
    {
        obj->pose->unk4 = 0x140;
        obj->pose->unk6 = 0x140;
        obj->state = slide_out_step;
    }
}

/* One frame of a slide-out: moves the object 0x14 further from its base position and converts its position to screen units (the camera offset applies). Releases the object once it is 16 units past the left edge. */
void slide_out_step(struct MapObj *obj)
{
    s32 screenX;
    s32 screenY;
    s32 screenH;

    obj->dx += 0x14;
    obj->posX = obj->baseX - obj->dx;
    screenX = obj->posX / 0x100;
    screenY = obj->posY / 0x100;
    screenH = obj->posH / 0x100;
    offset_three_words_camera(&screenX, &screenY, &screenH, 0);
    if (screenX < -0x10)
    {
        obj_release(obj);
    }
}

/* Hides a map object whose pose has flag 8 set: plays sprite action 2 and moves it to wait_for_index. */
void map_obj_hide_step(struct MapObj *obj)
{
    if (obj->pose->flags & 8)
    {
        sprite_set_action(obj, 2, 0, 0);
        obj->state = wait_for_index;
    }
}

/* Switches the map object to its move state (map_obj_begin_move) and returns 1 (done). */
u32 set_obj_callback_0805e648(struct MapObj *obj)
{
    obj->state = map_obj_begin_move;
    return 1;
}

/* Starts a map object's move: its target is the owner part's target, shifted by its param9C column
   offset (8.8); sets flags79 bit 5, starts the motion at speed 0x200 and switches to action 2 and
   map_obj_wait_index. */
void map_obj_begin_move(struct MapObj *obj)
{
    struct MapObj *owner = obj->owner;
    u8 *flags79;

    obj->targetX = owner->part->targetX + (obj->param9C << 8);
    obj->targetY = owner->part->targetY;
    obj->targetH = owner->part->targetH;
    flags79 = &obj->flags79;
    *flags79 |= 0x20;
    obj->motionSpeed = 0x200;
    obj->motionStart = 0;
    start_motion(obj);
    sprite_set_action(obj, 2, 0, 0);
    obj->state = map_obj_wait_index;
    set_slot_value(0x11B, -1);
}

/* Waits for the object's index to reach 0. Then it moves on to map_obj_wait_ready and stops the
 * 0x11B sound that map_obj_begin_move started. */
void map_obj_wait_index(struct MapObj *obj)
{
    if (obj->index == 0)
    {
        obj->state = map_obj_wait_ready;
        sound_stop_song(0x11B);
    }
}

/* Waits until no state is busy (is_state_busy), then plays action 3 on the object and moves on to
 * map_obj_place_and_count. */
void map_obj_wait_ready(struct MapObj *obj)
{
    if (is_state_busy() == 0)
    {
        sprite_set_action(obj, 3, 0, 0);
        obj->state = map_obj_place_and_count;
    }
}

/* Once the object's pose reports its animation done (flags bit 3), plays action 4, starts the
 * wait count-down (map_obj_count_down) with the object's wait time, spawns effect 0x10E6 at its
 * base position and clears slot 0x120 to -1. */
void map_obj_place_and_count(struct MapObj *obj)
{
    if (obj->pose->flags & 8)
    {
        sprite_set_action(obj, 4, 0, 0);
        obj->timer = obj->wait;
        obj->state = map_obj_count_down;
        effect_spawn_at(0x10E6, obj->baseX / 0x100, obj->baseY / 0x100, obj->baseH / 0x100, obj);
        set_slot_value(0x120, -1);
    }
}

void map_obj_count_down(struct MapObj *obj)
{
    /* While the pose's timed flag (0x8) is set, tick the object's timer down.
       When it reaches zero, switch the sprite to action 5 and hand the object
       to map_view_map_obj_setup_sprites. */
    if (obj->pose->flags & 8)
    {
        obj->timer--;
        if ((s16)obj->timer <= 0)
        {
            sprite_set_action(obj, 5, 0, 0);
            obj->state = map_view_map_obj_setup_sprites;
        }
    }
}
