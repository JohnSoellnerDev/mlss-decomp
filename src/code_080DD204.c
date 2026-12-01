#include "global.h"
#include "ram_routines.h"

struct ActorPose
{
    u8 filler0[0x11];
    u8 byte11;
    u8 flags;
    u8 filler13[0x21 - 0x13];
    u8 busy;
    u8 filler22[0x23 - 0x22];
    u8 record23;
};

struct ActorPart
{
    u8 filler0[0xD8];
    s32 targetX;
    s32 targetY;
    s32 targetH;
    u8 filler0E4[0xEC - 0xE4];
    s16 partner;
    u8 filler0EE[0x113 - 0xEE];
    u8 unk113;
};

struct ActorPoseFlagBits
{
    u8 bit0 : 1;
    u8 mode : 2;
    u8 high : 5;
};

struct ActorModeBits
{
    u8 low5 : 5;
    u8 bit5 : 1;
    u8 bit6 : 1;
    u8 high : 1;
};

// ActorPose.byte11
struct PoseMirrorBits
{
    u8 low6 : 6;
    u8 mirror : 1;  // the sprite faces the other way
    u8 high : 1;
};

struct Flags78Bits
{
    u8 low5 : 5;
    u8 kind : 3;
};

struct SpriteNode
{
    struct SpriteNode *next;
    u32 unk4;
    u32 unk8;
    u32 unkC;
};

// A 0x1C-byte trail node; ActorObj embeds the head of its chain at 0x0C (next, posX, posY, posH, ...).
struct TrailNode
{
    struct TrailNode *next;
    s32 x;
    s32 y;
    s32 h;
    u8 filler10[0x16 - 0x10];
    s16 life;
    u8 filler18[0x1B - 0x18];
    u8 flags1B;
};

// TrailNode.flags1B
struct TrailFlagBits
{
    u8 low4 : 4;
    u8 mode : 2;
    u8 high : 2;
};

struct ActorObj
{
    u8 filler0[0x04];
    struct SpriteNode *node4;
    struct ActorPose *pose;
    struct SpriteNode *node0C;
    s32 posX;
    s32 posY;
    s32 posH;
    u8 filler1C[0x22 - 0x1C];
    s16 fxLife;
    u8 filler24[0x28 - 0x24];
    struct ActorPart *data;
    struct ActorObj *owner;
    struct ActorObj *child;
    u8 filler34[0x38 - 0x34];
    s32 baseX;
    s32 baseY;
    s32 baseH;
    u8 filler44[0x47 - 0x44];
    s8 unk47;
    u8 filler48[0x4C - 0x48];
    void (*state)(struct ActorObj *);
    u8 filler50[0x54 - 0x50];
    void (*savedState)(struct ActorObj *);
    void (*handler58)(struct ActorObj *);
    void (*handler5C)(struct ActorObj *);
    void (*handler60)(struct ActorObj *);
    u8 filler64[0x68 - 0x64];
    void (*handler68)(struct ActorObj *);
    s32 childValue;
    u8 filler70[0x74 - 0x70];
    u8 byte74;
    u8 filler75[0x77 - 0x75];
    u8 mode;
    u8 dir;
    u8 flags;
    s16 motionStart;
    s16 motionSpeed;
    u16 progress;
    s32 index;
    s32 targetX;
    s32 targetY;
    s32 targetH;
    u8 filler90[0x92 - 0x90];
    s16 unk92;
    s32 dhStep;
    s32 ground;
    s32 param9C;
    s32 paramA0;
    s32 paramA4;
    s32 spawnLeft;
    u16 timer;
    s16 dx;
    s16 dy;
    s16 dh;
    u8 filler0B4[0xC3 - 0xB4];
    s8 unkC3;
    s8 unkC4;
    s8 unkC5;
};

struct ObjFlags79Bit0
{
    u8 filler0[0x79];
    u8 bit0 : 1;
    u8 rest : 7;
};

struct ObjFlags79
{
    u8 filler0[0x79];
    u8 lo5 : 5;
    u8 bit5 : 1;
    u8 bit6 : 1;
    u8 bit7 : 1;
};

struct FxTask
{
    u8 filler0[4];
    void *unk4;
    void *unk8;
    u8 filler0C[0x10 - 0x0C];
    u16 counter;
    u8 filler12[0x18 - 0x12];
    u16 unk18;
};

struct ObjFlags77
{
    u8 filler0[0x77];
    u8 lo5 : 5;
    u8 bit5 : 1;
    u8 bit6 : 1;
    u8 bit7 : 1;
};

struct FxRec
{
    u16 unk0;
    u16 unk2;
    u8 filler4[0xE - 0x4];
    u16 unkE;
};

struct FxBit12
{
    u8 filler0[0x12];
    u8 lo4 : 4;
    u8 bit4 : 1;
    u8 hi3 : 3;
};

struct FxBits1F
{
    u8 filler0[0x1F];
    u8 a : 2;
    u8 b : 2;
    u8 c : 2;
    u8 d : 2;
};

void obj_release(struct ActorObj *obj);

u32 is_state_busy(void);
void release_obj_131c(void *p);
void sprite_set_action(struct ActorObj *obj, u32 action, u32 a2, u32 a3);
void on_arrive(struct ActorObj *obj);
void obj_active_part_action_e_then_d43c(struct ActorObj *obj);
void obj_active_action_e_then_d090(struct ActorObj *obj);
void obj_active_pair_action_c_then_e2f8(struct ActorObj *obj);
void obj_pose_active_idle_arrive_b(struct ActorObj *obj);
void obj_float_offscreen_finish(struct ActorObj *obj);
void move_states_obj_pose_active_spawn_child(struct ActorObj *obj);
void set_slot_value(u32 id, s32 value);
u32 jump_velocity(s16 *dx, s16 *dy, s16 *dh, s32 dX, s32 dY, s32 dH, s32 a, s32 b, s32 c, s32 d);
void offset_three_words_camera(s32 *a, s32 *b, s32 *c, u32 d);
void effect_spawn_at(u32 type, s32 x, s32 y, s32 h, struct ActorObj *owner);
void obj_active_drop_to_ground_then_cf58(struct ActorObj *obj);
void obj_active_action_b_then_e2b4(struct ActorObj *obj);
void obj_drop_land_stop(struct ActorObj *obj);
void obj_drop_land_spawn_child(struct ActorObj *obj);
void obj_arrive_toggle_pose(struct ActorObj *obj);
void obj_timer_release_child_start_motion(struct ActorObj *obj);
void obj_partner_action_timer(struct ActorObj *obj);
void obj_timed_bounce_or_finish(struct ActorObj *obj);
void obj_begin_fall_to_owner(struct ActorObj *obj);
u32 obj_slot_found_recoil(struct ActorObj *obj, u32 slot);
void obj_settle_step_land_slot69(struct ActorObj *obj);
extern u8 *gWorld;
struct ActorObj *obj_spawn_linked(struct ActorObj *parent, u32 kind, u32 value);
void place_targets(struct ActorObj *obj, s32 x, s32 y, s32 z, s32 w);
void set_motion_offsets(struct ActorObj *obj, u32 offsets);
s32 find_frame_entry(struct ActorObj *obj, s32 index);
void obj_list_push_default(struct ActorObj *obj);
u32 link_slot_lookup_clear_11c(struct ActorObj *obj, u32 a, u32 b);
void obj_action8_slot126_timer(struct ActorObj *obj);
u32 obj_random_slot_link_then_next(struct ActorObj *obj, struct ActorObj *arg);
void change_item_count(u32 item, u32 count);
void obj_lower_height_512(struct ActorObj *obj);
extern u8 *gParty;
u32 mt19937_next(void);
void start_motion(struct ActorObj *obj);
u32 rand_below(u32 n, u32 r);
void sound_stop_song(u32 song);
struct ActorObj *obj_spawn(struct ActorPart *part, u32 type, s32 x, s32 y, s32 h, u32 a, u32 b);
void obj_release(struct ActorObj *obj);
void *create_obj_de4(u32 a, u32 b, u32 c, s32 d, s32 e, s32 f, s32 g);
void obj_load_record(void *obj, u32 a, s32 b, u32 c, u32 d);
void sprite_update_cd0(void *sprite);
void *task_create_list_4c(void (*fn)(struct FxTask *), void *obj);
void fx_task_tick_release(struct FxTask *task);
void obj_spawn_aimed_child_pair(struct ActorObj *obj);
void obj_child_trail_update(struct ActorObj *obj);
void obj_begin_fall_to_owner_alt(struct ActorObj *obj);
struct SpriteNode *sprite_node_take(void);
void obj_list_push_arg(struct ActorObj *obj, u32 arg);
void obj_fall_spawn_fx_offscreen(struct ActorObj *obj);
u32 lookup_slot(struct ActorObj *obj, u32 slot, ...);
void obj_active_spawn_then_e1fc(struct ActorObj *obj);
void obj_active_spawn_then_e278(struct ActorObj *obj);

static inline void pose_set_mode_one(struct ActorObj *obj)
{
    ((struct ActorPoseFlagBits *)&obj->pose->flags)->mode = 1;
}

static inline void obj_base_effect(struct ActorObj *obj)
{
    effect_spawn_at(0xCAC, obj->baseX / 0x100 - 0x14, obj->baseY / 0x100 + 1, obj->baseH / 0x100 + 0x10, obj->owner);
}

void obj_wait_free_then_df7c(struct ActorObj *obj);
void obj_wait_free_then_dfa8(struct ActorObj *obj);
void obj_wait_free_then_dfd4(struct ActorObj *obj);
void obj_wait_free_then_e000(struct ActorObj *obj);
void obj_action_d_pose_mode1_then_e02c(struct ActorObj *obj);
void obj_action_d_pose_mode1_then_e0b4(struct ActorObj *obj);
void obj_action_9_pose_mode1_then_e104(struct ActorObj *obj);
void obj_action_9_pose_mode1_then_e180(struct ActorObj *obj);

/* Each frame: moves the object by its dx/dy offsets and height step. While its timer runs it counts
   the timer down. When the timer runs out and spawnLeft is above 0, it spawns one child (0x417E) at
   the target, gives it state obj_begin_fall_to_owner_alt and timer 2, then sets the state to
   obj_timed_bounce_or_finish. */
void obj_timed_spawn_child(struct ActorObj *obj)
{
    struct ActorObj *child;
    u16 timer;

    register s16 *dxp asm("r3") = &obj->dx;
    s16 *dyp = &obj->dy;
    u16 *dhp = (u16 *)&obj->dh;

    *dhp = *dhp + obj->dhStep;
    obj->posX = obj->baseX + *dxp;
    obj->posY = obj->baseY + *dyp;
    obj->posH = obj->baseH + (s16)*dhp;
    timer = obj->timer;
    if ((s16)obj->timer > 0)
    {
        obj->timer = timer - 1;
        return;
    }
    if (obj->spawnLeft > 0)
    {
        obj->spawnLeft = obj->spawnLeft - 1;
        child = obj_spawn(obj->data, 0x417E, obj->targetX, obj->targetY, obj->targetH,
                          ((u32)obj->pose->byte11 << 25) >> 31, 1);
        child->child = obj->child;
        obj->child = child;
        ((struct ObjFlags79Bit0 *)child)->bit0 = 1;
        ((struct ObjFlags77 *)child)->bit6 = ((struct ObjFlags77 *)obj)->bit6;
        ((struct ObjFlags77 *)child)->bit5 = ((struct ObjFlags77 *)obj)->bit5;
        child->state = obj_begin_fall_to_owner_alt;
        child->handler68 = on_arrive;
        child->childValue = obj->childValue;
        child->owner = obj->owner;
        child->param9C = obj->param9C;
        child->paramA0 = obj->paramA0;
        child->paramA4 = obj->paramA4;
        child->spawnLeft = obj->spawnLeft;
        child->byte74 = 0xFF;
        sprite_set_action(child, 0, 0, 0);
        child->timer = 2;
        child->targetX = obj->targetX;
        child->targetY = obj->targetY;
        child->targetH = obj->targetH;
    }
    obj->state = obj_timed_bounce_or_finish;
}

/* One frame of the fall: adds dhStep to the height offset and places obj at its base point plus the
 * offsets. While the timer runs it counts down; when it runs out and lookup_slot finds nothing, obj
 * bounces back (X offset halved and reversed, Y and height offsets cleared), gives its child a timer of
 * 8 and floats off in obj_float_offscreen_finish with action 0. Otherwise, once it falls to the ground
 * it stops sound 0x117 and is released. */
void obj_timed_bounce_or_finish(struct ActorObj *obj)
{
    register s16 *dx asm("r5") = &obj->dx;
    s16 *dy = &obj->dy;
    register s16 *dh asm("r6") = &obj->dh;

    *dh += obj->dhStep;
    obj->posX = obj->baseX + *dx;
    obj->posY = obj->baseY + *dy;
    obj->posH = obj->baseH + *dh;
    if ((s16)obj->timer > 0)
    {
        obj->timer = obj->timer - 1;
        if (obj->timer == 0)
        {
            if (lookup_slot(obj, 0, 0) != 0)
            {
                return;
            }
            *dx = -*dx / 2;
            *dy = 0;
            *dh = 0;
            if (obj->child != NULL)
            {
                obj->child->timer = 8;
            }
            obj->state = obj_float_offscreen_finish;
            sprite_set_action(obj, 0, 0, 0);
            return;
        }
    }
    if ((s16)obj->dh > 0)
    {
        return;
    }
    if (obj->posH > obj->ground)
    {
        return;
    }
    obj->posH = obj->ground;
    sound_stop_song(0x117);
    obj_release(obj);
}

/* One frame of the drop: slows the X/Y offsets to 253/256, adds dhStep to the height offset and
 * places obj at its base point plus the offsets. Once the height offset is no longer positive it
 * spawns a child (0x4138) beside the base point, facing like obj, that falls to obj's owner (with
 * obj's childValue, owner, params and spawn count), and obj plays action 0xF and settles in
 * obj_settle_step_land_slot69. */
void obj_drop_land_spawn_child(struct ActorObj *obj)
{
    struct ActorObj *child;
    s32 scaled;

    scaled = obj->dx * 253;
    if (scaled < 0)
    {
        scaled += 0xFF;
    }
    obj->dx = scaled >> 8;
    scaled = obj->dy * 253;
    if (scaled < 0)
    {
        scaled += 0xFF;
    }
    obj->dy = scaled >> 8;
    obj->dh = obj->dh + obj->dhStep;
    obj->posX = obj->baseX + obj->dx;
    obj->posY = obj->baseY + obj->dy;
    obj->posH = obj->baseH + obj->dh;
    if ((s16)obj->dh > 0)
    {
        return;
    }
    // the last argument but one is the pose's mirror bit (PoseMirrorBits.mirror)
    child = obj_spawn(obj->data, 0x4138, obj->baseX / 0x100 - 0x25, obj->baseY / 0x100 - 1,
                      obj->baseH / 0x100 + 0x26, ((u32)obj->pose->byte11 << 25) >> 31, 1);
    child->child = obj->child;
    obj->child = child;
    ((struct Flags78Bits *)&child->dir)->kind = 1;
    ((struct ObjFlags77 *)child)->bit6 = ((struct ObjFlags77 *)obj)->bit6;
    ((struct ObjFlags77 *)child)->bit5 = ((struct ObjFlags77 *)obj)->bit5;
    child->state = obj_begin_fall_to_owner;
    child->handler68 = on_arrive;
    child->childValue = obj->childValue;
    child->owner = obj->owner;
    obj_list_push_default(child);
    child->handler60 = (void (*)(struct ActorObj *))obj_slot_found_recoil;
    child->param9C = obj->param9C;
    child->paramA0 = obj->paramA0;
    child->paramA4 = obj->paramA4;
    child->spawnLeft = obj->spawnLeft;
    child->byte74 = 0xFF;
    sprite_set_action(child, 0, 0, 0);
    child->timer = 2;
    obj->childValue = 0;
    sprite_set_action(obj, 0xF, 0, 0);
    pose_set_mode_one(obj);
    obj->state = obj_settle_step_land_slot69;
}

/* One frame of the settle after obj_drop_land_spawn_child: slows the X/Y offsets to 253/256, adds
 * dhStep to the height offset and places obj at its base point plus the offsets. Once it is no longer
 * rising and has come down to its part's target height, it lands there, sets slot 0x69 to -1, plays
 * action 0 and arrives (on_arrive). */
void obj_settle_step_land_slot69(struct ActorObj *obj)
{
    s32 scaledX = obj->dx * 253;
    s32 scaledY;
    s32 height;

    if (scaledX < 0)
    {
        scaledX += 0xFF;
    }
    obj->dx = scaledX >> 8;
    scaledY = obj->dy * 253;
    if (scaledY < 0)
    {
        scaledY += 0xFF;
    }
    obj->dy = scaledY >> 8;
    obj->dh = obj->dh + obj->dhStep;
    obj->posX = obj->baseX + obj->dx;
    obj->posY = obj->baseY + obj->dy;
    height = obj->baseH + obj->dh;
    obj->posH = height;
    if (obj->dh > 0)
    {
        return;
    }
    if (height > obj->data->targetH)
    {
        return;
    }
    obj->posH = obj->data->targetH;
    set_slot_value(0x69, -1);
    sprite_set_action(obj, 0, 0, 0);
    on_arrive(obj);
}

/* Falling state set by obj_begin_fall_to_owner: adds dhStep to the height offset and places obj at
   its base point plus the offsets, leaving an afterimage every third frame (a copy of its sprite,
   effect 0x417E, that fx_task_tick_release frees after 10 frames). Once it is no longer rising and
   has come down to the ground height, it lands there, stops sound 0x117 and releases itself. */
void obj_fall_spawn_fx_then_finish(struct ActorObj *obj)
{
    register s16 *dx asm("r3") = &obj->dx;
    s32 zero = 0;
    register s16 *dy asm("r2") = &obj->dy;
    register s16 *dh asm("r4") = &obj->dh;
    void *ghost;
    struct FxTask *task;

    *dh += obj->dhStep;
    obj->posX = obj->baseX + *dx;
    obj->posY = obj->baseY + *dy;
    obj->posH = obj->baseH + *dh;
    if ((s16)obj->timer > 0)
    {
        obj->timer = obj->timer - 1;
    }
    else
    {
        obj->timer = 2;
        // Afterimage: a sprite showing the object's current frame where the object is.
        ghost = create_obj_de4(0, 0x417E, 1, -1, -1, -1, -1);
        obj_load_record(ghost, 0, -1, 0, zero);
        sprite_update_cd0(ghost);
        obj_load_record(ghost, 0, obj->pose->record23, 0, zero);
        ((struct FxRec *)ghost)->unk0 = ((struct FxRec *)obj->pose)->unk0;
        ((struct FxRec *)ghost)->unk2 = ((struct FxRec *)obj->pose)->unk2;
        ((struct FxRec *)ghost)->unkE = ((struct FxRec *)obj->pose)->unkE;
        ((struct FxBit12 *)ghost)->bit4 = 1;
        ((struct FxBits1F *)ghost)->a = ((struct FxBits1F *)obj->pose)->a;
        ((struct FxBits1F *)ghost)->b = ((struct FxBits1F *)obj->pose)->b;
        ((struct FxBits1F *)ghost)->c = ((struct FxBits1F *)obj->pose)->c;
        ((struct FxBits1F *)ghost)->d = ((struct FxBits1F *)obj->pose)->d;
        task = task_create_list_4c(fx_task_tick_release, ghost);
        task->counter = zero;
        task->unk18 = zero;
    }
    if ((s16)obj->dh > 0)
    {
        return;
    }
    if (obj->posH > obj->ground)
    {
        return;
    }
    obj->posH = obj->ground;
    sound_stop_song(0x117);
    obj_release(obj);
}

/* Knocked-away state (set by obj_slot_found_recoil): the object flies on in x and falls (gravity
   0x5E a frame), leaving an afterimage every third frame: a copy of its sprite (same screen
   position, attributes and frame, effect 0x417E) that a task frees after 10 frames. Once it has
   left the screen on the left or at the bottom, it stops sound 0x117 and releases itself. */
void obj_fall_spawn_fx_offscreen(struct ActorObj *obj)
{
    s32 screenX;
    s32 screenY;
    s32 screenH;
    void *ghost;
    struct FxTask *task;

    obj->posX = obj->baseX + obj->dx;
    obj->posH = obj->baseH + obj->dh;
    obj->dh = obj->dh - 0x5E;
    screenX = obj->posX / 0x100;
    screenY = obj->posY / 0x100;
    screenH = obj->posH / 0x100;
    offset_three_words_camera(&screenX, &screenY, &screenH, 0);
    if ((s16)obj->timer > 0)
    {
        obj->timer = obj->timer - 1;
    }
    else
    {
        obj->timer = 2;
        // Afterimage: a sprite showing the object's current frame where the object is.
        ghost = create_obj_de4(0, 0x417E, 1, -1, -1, -1, -1);
        obj_load_record(ghost, 0, -1, 0, 0);
        sprite_update_cd0(ghost);
        obj_load_record(ghost, 0, obj->pose->record23, 0, 0);
        ((struct FxRec *)ghost)->unk0 = ((struct FxRec *)obj->pose)->unk0;
        ((struct FxRec *)ghost)->unk2 = ((struct FxRec *)obj->pose)->unk2;
        ((struct FxRec *)ghost)->unkE = ((struct FxRec *)obj->pose)->unkE;
        ((struct FxBit12 *)ghost)->bit4 = 1;
        ((struct FxBits1F *)ghost)->a = ((struct FxBits1F *)obj->pose)->a;
        ((struct FxBits1F *)ghost)->b = ((struct FxBits1F *)obj->pose)->b;
        ((struct FxBits1F *)ghost)->c = ((struct FxBits1F *)obj->pose)->c;
        ((struct FxBits1F *)ghost)->d = ((struct FxBits1F *)obj->pose)->d;
        // fx_task_tick_release frees it after 10 frames.
        task = task_create_list_4c(fx_task_tick_release, ghost);
        task->counter = 0;
        task->unk18 = 0;
    }
    if (screenX < -0x10 || screenY > 0x110)
    {
        sound_stop_song(0x117);
        obj_release(obj);
    }
}

// Spawns an aimed child at the actor's position, with a trail object behind it: the trail gets a
// sprite node and lives for 20 frames. The child is aimed at its owner's part target, its direction
// scaled to 0x4000 (x, y are reused for the offset to the target), then runs obj_child_trail_update.
void obj_spawn_aimed_child_pair(struct ActorObj *obj)
{
    s32 x = obj->posX / 0x100 - 0x14;
    s32 y = obj->posY / 0x100 + 1;
    s32 h = obj->posH / 0x100 + 0x10;
    struct ActorObj *owner = obj->owner;
    struct ActorObj *child;
    struct ActorObj *trail;
    struct SpriteNode *node;
    struct ActorPart *ownerPart;
    s32 dist;

    child = obj_spawn(obj->data, 0x4152, x, y, h, 1, 1);
    child->child = obj->child;
    obj->child = child;
    effect_spawn_at(0xCC1, x, y, h, obj);
    trail = obj_spawn(obj->data, 0x417F, x, y, h, 1, 1);
    trail->child = child->child;
    child->child = trail;
    ((struct ObjFlags79Bit0 *)trail)->bit0 = 1;
    node = sprite_node_take();
    trail->node4 = node;
    node->unk4 = (u32)trail->pose;
    node->unk8 = (u32)&trail->node0C;
    trail->fxLife = 20;
    trail->timer = 1;
    trail->spawnLeft = 5;
    ownerPart = owner->data;
    x = (ownerPart->targetX - obj->posX) / 4;
    y = (ownerPart->targetY - obj->posY) / 4;
    dist = MATH_ROUTINE(s32 (*)(s32), iwram_sqrt)(x * x + y * y);
    child->targetX = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(x << 14, dist);
    child->targetY = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(y << 14, dist);
    child->dx = 0x200;
    child->byte74 = 0xFF;
    child->owner = owner;
    ((struct Flags78Bits *)&child->dir)->kind = 2;
    ((struct ObjFlags77 *)child)->bit6 = ((struct ObjFlags77 *)obj)->bit6;
    ((struct ObjFlags77 *)child)->bit5 = ((struct ObjFlags77 *)obj)->bit5;
    child->childValue = obj->childValue;
    obj_list_push_arg(child, 0);
    child->state = obj_child_trail_update;
}

struct TrailNode *sprite_node_alloc(s32 x, s32 y, s32 h);
struct TrailNode *sprite_node_release(struct TrailNode *node);
/*
 * Per-frame update of a trailing object: speeds it up along its target direction and lowers its height,
 * ages the trail nodes of its child (the node list's life counts down, and the last node is linked to a new
 * one, spawned every few frames while the object is on screen to the right of the camera and the trail is
 * short), frees trail nodes once the child's effect has ended, and releases both objects when it is over.
 */
void obj_child_trail_update(struct ActorObj *obj)
{
    s16 *dx = &obj->dx;
    struct ActorObj *child;
    struct TrailNode *node;
    struct TrailNode *tail;
    struct TrailNode *head;
    s32 *left;
    s32 screenX;
    s32 screenY;
    s32 screenH;

    *dx += 4;
    obj->posX += (*dx * obj->targetX) / 0x4000;
    obj->posY += (*dx * obj->targetY) / 0x4000;
    obj->posH = obj->posH * 240 / 256;
    child = obj->child;
    for (node = (struct TrailNode *)child->node4->unk8; node != NULL; node = node->next)
    {
        if (node->life > 0)
        {
            node->life--;
        }
        if (node->life == 4)
        {
            ((struct TrailFlagBits *)&node->flags1B)->mode = 1;
        }
        tail = node;
    }
    screenX = obj->posX / 0x100;
    screenY = obj->posY / 0x100;
    screenH = obj->posH / 0x100;
    offset_three_words_camera(&screenX, &screenY, &screenH, 0);
    if ((s16)child->timer <= 15 && screenX > 0)
    {
        left = &child->spawnLeft;
        if (*left != 0)
        {
            (*left)--;
        }
        else
        {
            child->timer++;
            *left = 5;
            node = sprite_node_alloc(obj->posX, obj->posY, obj->posH);
            node->life = 20;
            tail->next = node;
        }
    }
    while (child->fxLife == 0 && child->node0C != NULL)
    {
        child->timer--;
        head = (struct TrailNode *)child->node0C;
        *(struct TrailNode *)&child->node0C = *head;
        sprite_node_release(head);
    }
    if (child->fxLife == 0)
    {
        obj_release(child);
        obj_release(obj);
    }
}

/* Counts the effect task's frame counter up; after 10 frames it releases the task's object (unk8) and clears unk4. */
void fx_task_tick_release(struct FxTask *task)
{
    s32 count = task->counter + 1;

    task->counter = count;
    if ((s16)count > 9)
    {
        release_obj_131c(task->unk8);
        task->unk4 = 0;
    }
}

/* Checks the object against a slot. When the lookup finds nothing, the object bounces back: its
 * horizontal speed is reversed and halved, its vertical speed and height offset are cleared, it
 * falls with the offscreen-FX state and plays action 0. Returns what lookup_slot returned. */
u32 obj_slot_found_recoil(struct ActorObj *obj, u32 slot)
{
    u32 found = lookup_slot(obj, slot);

    if (found == 0)
    {
        obj->dx = -obj->dx / 2;
        obj->dy = found;
        obj->dh = found;
        obj->state = obj_fall_spawn_fx_offscreen;
        sprite_set_action(obj, 0, 0, 0);
    }
    return found;
}

void obj_fall_spawn_fx_then_finish(struct ActorObj *obj);
/* Start the fall that brings this object down onto its owner's target: a jump
   from its base to the owner's target height, then the spawn-effects-then-finish
   state. */
void obj_begin_fall_to_owner(struct ActorObj *obj)
{
    s32 *ground = &obj->ground;
    struct ActorPart *ownerPart = obj->owner->data;
    s32 targetH = ownerPart->targetH;
    s32 offY = -1;
    s32 offH = -8;

    *ground = targetH;
    obj->dhStep = jump_velocity(&obj->dx, &obj->dy, &obj->dh,
                                ownerPart->targetX - obj->baseX,
                                ownerPart->targetY - (obj->baseY + offY),
                                targetH - (obj->baseH + offH), 0x4800, obj->param9C, 0x100, 0);
    obj->state = obj_fall_spawn_fx_then_finish;
}

/* Starts the fall onto the owner's part: the part's target height becomes the object's ground
 * level, jump_velocity works out the arc from its base to the target (dx, dy, dh, damping 0x100)
 * and the object moves on to obj_timed_spawn_child. */
void obj_begin_fall_to_owner_alt(struct ActorObj *obj)
{
    s32 *ground = &obj->ground;
    struct ActorPart *data = obj->owner->data;
    s32 targetH = data->targetH;
    s32 offY = 3;
    s32 offH = -8;

    *ground = targetH;
    /* ground + 0x18 is obj->dy: the arc's Y velocity is reached through the ground pointer */
    obj->dhStep = jump_velocity(&obj->dx, (s16 *)((u8 *)ground + 0x18), &obj->dh,
                                data->targetX - obj->baseX,
                                data->targetY - (obj->baseY + offY),
                                targetH - (obj->baseH + offH), 0x4800, obj->param9C, 0x100, 0);
    obj->state = obj_timed_spawn_child;
}
