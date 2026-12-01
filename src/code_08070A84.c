#include "global.h"

struct WavePose
{
    u8 filler0[0x11];
    u8 unk11;
    u8 flags;
};

struct WavePart
{
    u8 filler0[0xD8];
    s32 targetX;
    s32 targetY;
    s32 targetH;
    u8 filler0E4[0xEC - 0xE4];
    s16 slot;
    u8 filler0EE[0xF6 - 0xEE];
    s16 cursorX;
    s16 cursorY;
};

struct WaveObj
{
    u8 filler0[0x8];
    struct WavePose *pose;
    u8 filler0C[0x10 - 0x0C];
    s32 x;
    s32 y;
    s32 h;
    u8 filler1C[0x28 - 0x1C];
    struct WavePart *part;
    struct WaveObj *owner;
    struct WavePart *link;
    u8 filler34[0x38 - 0x34];
    s32 baseX;
    s32 baseY;
    s32 baseH;
    u8 filler44[0x4C - 0x44];
    void (*state)(struct WaveObj *);
    u8 filler50[0x58 - 0x50];
    void (*cb58)(struct WaveObj *);
    void (*cb5C)(struct WaveObj *);
    void (*cb60)(struct WaveObj *);
    u8 filler64[0x68 - 0x64];
    void (*cb68)(struct WaveObj *);
    s32 unk6C;
    u8 filler70[0x74 - 0x70];
    u8 unk74;
    u8 unk75;
    u8 filler76[0x79 - 0x76];
    u8 flags;
    s16 motionStart;
    s16 motionSpeed;
    u8 filler7E[0x7F - 0x7E];
    u8 unk7F;
    u32 index;
    s32 targetX;
    s32 targetY;
    s32 phase;
    u8 filler90[0x9C - 0x90];
    s32 counter;
    s32 param0;
    s32 param4;
    s32 select;
    s16 timer;
    s16 dx;
    s16 dy;
    s16 dh;
    u16 unkB4;
    s16 unkB6;
    u16 unkB8;
    s16 unkBA;
};

struct WaveWorld
{
    u8 filler0[0x18];
    u16 unk18;
    u8 filler1A[0x58 - 0x1A];
    struct WaveObj *slots[8];
};

void sprite_set_action(void *obj, u32 action, u32 arg, u32 extra);
void set_slot_value(u32 id, s32 value);
void sound_stop_song(u32 song);
u32 partner_link_update(struct WaveObj *obj, struct WaveObj *owner, u32 flag);
void obj_list_remove(struct WaveObj *obj);
void obj_release(void *obj);

extern u32 gUnk_03000E3C;
extern struct WaveWorld *gWorld;

void obj_pose_idle_b(struct WaveObj *obj);
void obj_setup_motion_slot(struct WaveObj *obj);
void obj_counter_next_target(struct WaveObj *obj);
void obj_pose_action_2b(struct WaveObj *obj);
void obj_index_action_18(struct WaveObj *obj);
void obj_idle_when_index_zero(struct WaveObj *obj);
void start_motion(struct WaveObj *obj);
void obj_timer_end_idle(struct WaveObj *obj);
u32 obj_lookup_part_move(struct WaveObj *obj);
void obj_count_down_exit(struct WaveObj *obj);
void obj_list_push_default(struct WaveObj *obj);
void effect_spawn_at(u32 effect, s32 x, s32 y, s32 h, struct WaveObj *owner);
u32 lookup_link_slot(struct WaveObj *obj);
u32 mt19937_next(void);
void obj_index_action_1c(struct WaveObj *obj);
void obj_index_wait_end(struct WaveObj *obj);
s32 menu_cursor_pos(s32 x, s32 y, u32 n);
s32 signed_byte_e4(void *part);
void popup_digit_spawn(s32 a, s32 b, s32 c, s32 d, u32 e);
void anim_bit1_chance(void *part, u32 chance);

/*
 * Contact handler: what `item` does to the unit it touches depends on its phase field.
 * 0 heals the unit 8 HP (part->cursorX, at most part->cursorY) and pops up the amount healed,
 * 1 sets gWorld->unk18, 2 rolls anim_bit1_chance(200) on it, anything else is a plain hit.
 * The item is released either way.
 */
s32 wave_obj_dispatch_by_mode(struct WaveObj *item, struct WaveObj *unit)
{
    s32 kind = item->phase;
    s32 hp;
    s32 popupKind;

    switch (kind)
    {
    case 0:
        hp = menu_cursor_pos(unit->part->cursorX, unit->part->cursorY, 8);
        popupKind = signed_byte_e4(unit->part);
        popup_digit_spawn(hp - unit->part->cursorX, unit->baseX / 0x100, unit->baseY / 0x100, popupKind, 1);
        unit->part->cursorX = hp;
        effect_spawn_at(0xF93, unit->baseX / 0x100, unit->baseY / 0x100, unit->baseH / 0x100, unit);
        break;
    case 1:
        gWorld->unk18 = kind;
        effect_spawn_at(0x2375, unit->baseX / 0x100, unit->baseY / 0x100, unit->baseH / 0x100, unit);
        set_slot_value(0x2C, -1);
        break;
    case 2:
        anim_bit1_chance(unit->part, 200);
        effect_spawn_at(0x2396, unit->baseX / 0x100, unit->baseY / 0x100, unit->baseH / 0x100, unit);
        set_slot_value(0xA0, -1);
        break;
    default:
        partner_link_update(item, unit, 0xFF);
        effect_spawn_at(0x2381, unit->baseX / 0x100, unit->baseY / 0x100, unit->baseH / 0x100, unit);
        obj_list_remove(item);
        break;
    }
    obj_release(item);
    return -1;
}

/* Waiting to finish: once the object's index reaches 0, it plays action 0x29 (or 0x2A when select
 * is 0) and moves on to the pose state obj_pose_action_2b. */
void obj_index_wait_end(struct WaveObj *obj)
{
    if (obj->index == 0)
    {
        if (obj->select != 0)
        {
            sprite_set_action(obj, 0x29, 0, 0);
        }
        else
        {
            sprite_set_action(obj, 0x2A, 0, 0);
        }
        obj->state = obj_pose_action_2b;
    }
}

/* Once the pose's flag bit 8 is set, switches the wave object to action 0x27, sets its timer to 1 and
   hands over to obj_counter_next_target. */
void obj_pose_action_27(struct WaveObj *obj)
{
    if (obj->pose->flags & 8)
    {
        sprite_set_action(obj, 0x27, 0, 0);
        obj->timer = 1;
        obj->state = obj_counter_next_target;
    }
}

/*
 * Starts the object moving to its part's target at speed 0x180. Does nothing and returns the
 * link lookup's result when the object already has a link slot; otherwise returns 0 with the
 * object in its move action, switching to obj_idle_when_index_zero when the motion ends.
 */
u32 obj_lookup_part_move(struct WaveObj *obj)
{
    u8 *flags;
    u32 linkResult = lookup_link_slot(obj);

    if (linkResult != 0)
    {
        return linkResult;
    }
    sprite_set_action(obj, 0x20, 0, 0);
    obj->targetX = obj->part->targetX;
    obj->targetY = obj->part->targetY;
    obj->phase = obj->part->targetH;
    obj->motionSpeed = 0x180;
    flags = &obj->flags;
    *flags |= 0x20;
    obj->motionStart = linkResult;
    start_motion(obj);
    obj->state = obj_idle_when_index_zero;
    return 0;
}

/* Clears slot 0x12B, links obj with the other wave object, spawns effect 0x2012 at obj's base
 * position (in tiles), then switches obj to obj_count_down_exit. */
u32 obj_notify_and_show(struct WaveObj *obj, struct WaveObj *other)
{
    set_slot_value(0x12B, -1);
    partner_link_update(obj, other, 0xFF);
    effect_spawn_at(0x2012, obj->baseX / 0x100, obj->baseY / 0x100, obj->baseH / 0x100, obj);
    obj->state = obj_count_down_exit;
    return 0;
}

/*
 * When the wave object's index is 0, put its sprite into action 0 and clear its state
 * handler, so the object stops running the state it was in.
 */
void obj_idle_when_index_zero(struct WaveObj *obj)
{
    if (obj->index == 0)
    {
        sprite_set_action(obj, 0, 0, 0);
        obj->state = 0;
    }
}

/* When the object's index is 0, counts one more in its select field and moves it on to obj_setup_motion_slot. */
void obj_index_zero_count(struct WaveObj *obj)
{
    if (obj->index == 0)
    {
        obj->select++;
        obj->state = obj_setup_motion_slot;
    }
}

/* Starts the motion toward the object in world slot 6 or 7 (picked by the select bit): the target is
 * that object's link target, 0x2000 px to the right, at speed 0x180. Then plays sound 0x11C (the
 * current one) and waits in obj_index_action_1c. */
void obj_setup_motion_slot(struct WaveObj *obj)
{
    struct WaveObj *slotObj = gWorld->slots[6 + (obj->select & 1)];
    u8 *flags;

    obj->targetX = slotObj->link->targetX + 0x2000;
    obj->targetY = slotObj->link->targetY;
    obj->phase = obj->baseH;
    obj->motionSpeed = 0x180;
    flags = &obj->flags;
    *flags |= 0x20;
    obj->motionStart = 0;
    start_motion(obj);
    set_slot_value(0x11C, -1);
    obj->state = obj_index_action_1c;
}

/* Once the pose has flag 8 set, picks at random which of world slots 6 and 7 (obj->select) this wave
 * object will go to: plays action 0x1B, clears gUnk_03000E3C, sets the callbacks and hands over to
 * obj_setup_motion_slot. */
void obj_random_pick_start(struct WaveObj *obj)
{
    if (obj->pose->flags & 8)
    {
        sprite_set_action(obj, 0x1B, 0, 0);
        obj->select = mt19937_next() & 1;
        gUnk_03000E3C = 0;
        obj_list_push_default(obj);
        obj->cb60 = (void (*)(struct WaveObj *))obj_lookup_part_move;
        obj->state = obj_setup_motion_slot;
    }
}

/* Starts the wave object's move to its part's target, unless lookup_link_slot finds a link first
   (its result is returned then). Stops song 0x11C, sets the move speed to 0x280 and flags bit 0x20. */
u32 obj_lookup_part_setup(struct WaveObj *obj)
{
    u8 *flags;
    u32 result = lookup_link_slot(obj);

    if (result != 0)
    {
        return result;
    }
    sound_stop_song(0x11C);
    obj->targetX = obj->part->targetX;
    obj->targetY = obj->part->targetY;
    obj->phase = obj->part->targetH;
    obj->motionSpeed = 0x280;
    flags = &obj->flags;
    *flags |= 0x20;
    obj->motionStart = result;
    start_motion(obj);
    obj->state = obj_index_action_18;
    return 0;
}

/* Handler setup for waiting at the target: clears the link to partner (mode 0xFF), takes obj off the
 * object list, puts it at its owner part's target x, plays action 8 and waits 2 frames in
 * obj_timer_end_idle. Returns 0. */
u32 obj_setup_wait_target(struct WaveObj *obj, struct WaveObj *partner)
{
    partner_link_update(obj, partner, 0xFF);
    obj_list_remove(obj);
    obj->x = obj->owner->part->targetX;
    sprite_set_action(obj, 8, 0, 0);
    obj->timer = 2;
    obj->state = obj_timer_end_idle;
    return 0;
}

void obj_timer_end_idle(struct WaveObj *obj)
{
    /* Counts the timer down while the pose is active; at zero it plays sprite action
       0x15 and clears the state, so the object stops running its handler. */
    if (obj->pose->flags & 8)
    {
        obj->timer--;
        if (obj->timer <= 0)
        {
            sprite_set_action(obj, 0x15, 0, 0);
            obj->state = 0;
        }
    }
}

/* Only the wave object with index 0 starts action 0x18 (its wave animation), then moves its state on
 * to obj_pose_idle_b. Other indices do nothing. */
void obj_index_action_18(struct WaveObj *obj)
{
    if (obj->index == 0)
    {
        sprite_set_action(obj, 0x18, 0, 0);
        obj->state = obj_pose_idle_b;
    }
}
