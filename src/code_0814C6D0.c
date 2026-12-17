#include "global.h"
#include "structs.h"
#include "struct/cell.h"
#include "struct/bits33_e.h"
#include "actor/companion_ai.h"
#include "enemy/enemy_fall_landing.h"
#include "enemy/enemy_motion.h"
#include "scene/zone_hits.h"

struct Enemy
{
    u8 filler0[0x2 - 0x0];
    u8 unk2;
    u8 filler3[0xC - 0x3];
    s32 posX;
    s32 posY;
    s32 posZ;
    s32 dz;
    u8 filler1C[0x24 - 0x1C];
    u32 unk24;
    struct Enemy *unk28[16];
    u8 filler68[0x100 - 0x68];
    s16 unk100[4];
    u16 unk108[4];
    struct Cell *unk110;
    u8 filler114[0x130 - 0x114];
    u16 unk130[2];
    u8 filler134[0x198 - 0x134];
    u32 unk198;
    u8 filler19C[0x1A0 - 0x19C];
    u32 unk1A0;
    u32 unk1A4;
    u8 filler1A8[0x1B0 - 0x1A8];
    u8 *unk1B0;
    u8 filler1B4[0x1D4 - 0x1B4];
    u16 unk1D4;
    u8 unk1D6;
    u8 filler1D7;
    u8 unk1D8;
    u8 filler1D9[0x1DC - 0x1D9];
    s32 homeX;
    s32 homeY;
    s32 homeZ;
    s32 homeDZ;
    u8 filler1EC[0x200 - 0x1EC];
    struct Enemy *unk200;
    struct Enemy *unk204;
    u8 unk208;
    u8 filler209[0x20C - 0x209];
    u8 unk20C_0;
    u8 unk20D;
    u8 unk20E;
    u8 unk20F;
    u8 filler210[0x212 - 0x210];
    u16 unk212;
    u8 unk214;
    u8 filler215;
    u8 unk216;
    u8 filler217[0x242 - 0x217];
    s16 vx; /* added to posX each frame */
    s16 vy;
    u8 filler246[0x248 - 0x246];
    s32 unk248; /* ai_hop_fall: fall speed, taken from dz each frame */
    u8 filler24C[0x272 - 0x24C];
    u16 unk272[6];
    u8 filler27E[0x282 - 0x27E];
    u8 unk282;
    u8 filler283[0x294 - 0x283];
    struct Cell *cell;
    u8 filler298[0x2C4 - 0x298];
    s32 unk2C4;
    u8 filler2C8[0x2D4 - 0x2C8];
    s32 unk2D4;
    u8 filler2D8[0x2DC - 0x2D8];
    s16 unk2DC;
    u8 filler2DE[0x338 - 0x2DE];
    void *unk338;
    u8 filler33C[0x33E - 0x33C];
    u8 unk33E;
    u8 filler33F[0x344 - 0x33F];
    struct Enemy *unk344;
};

struct Bits1D8
{
    u8 lo : 2;
    u8 b2 : 1;
    u8 rest : 5;
};


/* Enemy mode 36: the enemy takes its current position as its home (homeX/Y/Z, and homeDZ from dz), clears bit 4 of
 * unk33E, and then runs with run_state_handler, its handler at 0x1A0 being reset_to_home (back to that home). */
void entity_mode_36(struct Enemy *parent, struct Enemy *obj)
{
    ((struct Bits33E *)&obj->unk33E)->b4 = 0;
    obj->homeX = obj->posX;
    obj->homeY = obj->posY;
    obj->homeZ = obj->posZ;
    obj->homeDZ = obj->dz;
    obj->unk198 = (u32)run_state_handler;
    obj->unk1A0 = (u32)reset_to_home;
    obj->unk1A4 = 0;
}

/* One move step, then one z step. On a cell of type 2 the enemy's mode is set to 5 first. When the
   z step is finished, clears the 1D8 flag and hands the enemy to start_fall_to_target. */
void advance_and_step_z(struct Enemy *parent, struct Enemy *obj, u32 *handlerSlot)
{
    if (obj->cell->unk23 == 2)
    {
        ((struct BitsMode *)&obj->unk214)->low = 5;
    }
    advance_move((struct Obj *)obj);
    if ((step_z((struct Obj *)obj) << 24) == 0)
    {
        ((struct Bits1D8 *)&obj->unk1D8)->b2 = 0;
        *handlerSlot = (u32)start_fall_to_target;
    }
}

/* Falling enemy: applies one frame of gravity (dz loses unk2DC), clears the cell's flag bit when the cell has it, and on the way down picks the next state: when a partner or entry box is set, seek it, otherwise wander; once it reaches the ground (unk2D4), go to fall_landing_state. */
void fall_landing(struct Enemy *parent, struct Enemy *obj, u32 *handlerSlot)
{
    s32 unused[4];

    if (obj->cell->unk12 & 8)
        ((struct BitsMode *)&obj->unk214)->low = 0;
    obj->dz -= obj->unk2DC;
    if (obj->unk24 & 0x18000)
    {
        if (entry_box_check((struct Owner *)parent, obj))
            *handlerSlot = (u32)enemy_seek_partner_axis_alt;
        else
            *handlerSlot = (u32)start_axis_wander;
    }
    else if (obj->posZ + obj->dz <= obj->unk2D4)
        *handlerSlot = (u32)fall_landing_state;
}

/* One walking step in x, y and z. On a type-2 cell whose counter (unk2A) has reached its limit (unk20), the
 * enemy's mode goes to 5. When the z step is finished, the handler switches to enemy_start_fall_alt. */
void walk_step_z(struct Enemy *parent, struct Enemy *obj, u32 *handlerSlot)
{
    if (obj->cell->unk23 == 2)
    {
        if (obj->cell->unk2A <= obj->cell->unk20)
        {
            ((struct BitsMode *)&obj->unk214)->low = 5;
        }
    }
    step_pos_xy_c((struct Obj *)obj);
    if ((step_z((struct Obj *)obj) << 24) == 0)
    {
        *handlerSlot = (u32)enemy_start_fall_alt;
    }
}

/* Starts a wander along one axis: the enemy wanders to the edge (0x40 steps, distance 0x200), starts an
 * axis move to height 0x6C00, sets its mode to 4, clears bit 0 and sets bit 1 of unk1D6, and then
 * hands over to walk_step_z. */
void start_axis_wander(struct Enemy *parent, struct Enemy *obj, u32 *handlerSlot)
{
    struct BitsFlag1D6 *bits;

    wander_to_edge((struct Obj *)obj, 0x40, 0x200);
    start_axis_move((struct Actor *)obj, 0x6C00, 0, 1);
    ((struct BitsMode *)&obj->unk214)->low = 4;
    bits = (struct BitsFlag1D6 *)&obj->unk1D6;
    bits->b0 = 0;
    bits->b1 = 1;
    *handlerSlot = (u32)walk_step_z;
}

/* Idle setup for a child enemy under parent: sets bit 4 of unk33E, loads record fields 0 and the
 * hit-box words, clears byte 0x23 and sets byte 0x20 (to 0x20) of the struct at unk294, then installs
 * enemy_check_owner_box and start_axis_wander as its handlers (0x198 and 0x1A0). */
void setup_idle_handlers(struct Enemy *parent, struct Enemy *obj)
{
    u8 *p = (u8 *)obj;
    s32 flags;

    flags = *(p + 0x33E);
    flags |= 0x10;
    *(p + 0x33E) = flags;
    load_record_fields(obj, 0);
    load_hit_box_words(obj, 0);
    *(*(u8 **)(p + 0x294) + 0x23) = 0;
    *(*(u8 **)(p + 0x294) + 0x20) = 0x20;
    *(u32 *)(p + 0x198) = (u32)enemy_check_owner_box;
    *(u32 *)(p + 0x1A0) = (u32)start_axis_wander;
}

/* The advance_and_step_z walk state with the alt fall: on a type-2 cell its mode goes to 5, then it
 * advances and steps z. When the z step is done it clears bit 2 of unk1D8 and switches the handler
 * to start_fall_to_target_alt. */
void advance_and_step_z_alt(struct Enemy *parent, struct Enemy *obj, u32 *handlerSlot)
{
    if (obj->cell->unk23 == 2)
    {
        ((struct BitsMode *)&obj->unk214)->low = 5;
    }
    advance_move((struct Obj *)obj);
    if ((step_z((struct Obj *)obj) << 24) == 0)
    {
        ((struct Bits1D8 *)&obj->unk1D8)->b2 = 0;
        *handlerSlot = (u32)start_fall_to_target_alt;
    }
}

/* Fall sub-state: lowers the enemy's height by its fall speed (unk2DC) each frame. If it hits
 * something (unk24 bits 15-16), it seeks the active partner along an axis when unk1D8 bits 0 and 1
 * are both set and there is one, or else wanders again (start_axis_wander_alt). Otherwise, once it
 * reaches the landing height unk2D4, it lands (fall_landing_active_state). */
void fall_landing_active(struct Enemy *parent, struct Enemy *obj, u32 *handlerSlot)
{
    struct
    {
        s16 box[8];
        u8 idx;
    } local;
    s32 height;

    if (obj->cell->unk12 & 8)
    {
        ((struct BitsMode *)&obj->unk214)->low = 0;
    }
    height = obj->dz - obj->unk2DC;
    obj->dz = height;
    if (obj->unk24 & 0x18000)
    {
        if ((obj->unk1D8 << 31) != 0 && (s32)(obj->unk1D8 << 30) < 0
            && (find_active_entry((u8 *)parent, &local.idx) << 24))
        {
            *handlerSlot = (u32)enemy_seek_partner_axis;
        }
        else
        {
            *handlerSlot = (u32)start_axis_wander_alt;
        }
    }
    else if (obj->posZ + height <= obj->unk2D4)
    {
        *handlerSlot = (u32)fall_landing_active_state;
    }
}

/* One walking step in x, y and z. On a type-2 cell the enemy's mode goes to 5 first. When the z step
 * is finished, the handler switches to enemy_start_fall. Like walk_step_z, without the counter check. */
void walk_step_z_plain(struct Enemy *parent, struct Enemy *obj, u32 *handlerSlot)
{
    if (obj->cell->unk23 == 2)
    {
        ((struct BitsMode *)&obj->unk214)->low = 5;
    }
    step_pos_xy_c((struct Obj *)obj);
    if ((step_z((struct Obj *)obj) << 24) == 0)
    {
        *handlerSlot = (u32)enemy_start_fall;
    }
}

/* Alternate of start_axis_wander: wanders to a box edge, starts an axis move at
   speed 0x6C00, sets the enemy's mode to 4, sets flag bit 1 (clearing bit 0) and
   hands over to walk_step_z_plain. */
void start_axis_wander_alt(struct Enemy *parent, struct Enemy *obj, u32 *handlerSlot)
{
    struct BitsFlag1D6 *bits;

    wander_to_edge((struct Obj *)obj, 0x40, 0x200);
    start_axis_move((struct Actor *)obj, 0x6C00, 0, 1);
    ((struct BitsMode *)&obj->unk214)->low = 4;
    bits = (struct BitsFlag1D6 *)&obj->unk1D6;
    bits->b0 = 0;
    bits->b1 = 1;
    *handlerSlot = (u32)walk_step_z_plain;
}

/* Resets an enemy into the run state: sets bit 4 of unk33E, resets its record fields, clears unk1D4,
 * and installs run_state_handler with enemy_move_axis as the next-state slot. */
void reset_phase_handlers(struct Enemy *parent, struct Enemy *obj)
{
    u8 *bytes = (u8 *)obj;
    s32 flags;

    flags = *(bytes + 0x33E);
    flags |= 0x10;
    *(bytes + 0x33E) = flags;
    reset_record_fields(obj);
    *(u16 *)(bytes + 0x1D4) = 0;
    *(u32 *)(bytes + 0x198) = (u32)run_state_handler;
    *(u32 *)(bytes + 0x1A0) = (u32)enemy_move_axis;
}
