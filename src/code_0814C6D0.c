#include "global.h"

struct Cell
{
    u8 filler0[0x12];
    u8 unk12;
    u8 filler13[0x20 - 0x13];
    s8 unk20;
    u8 filler21[0x23 - 0x21];
    u8 unk23;
    u8 filler24[0x2A - 0x24];
    s16 unk2A;
};

struct Enemy
{
    u8 filler0[2];
    u8 unk2;
    u8 filler3[0xC - 3];
    s32 posX;
    s32 posY;
    s32 posZ;
    s32 dz;
    u8 filler1C[0x24 - 0x1C];
    u32 unk24;
    struct Enemy *unk28[0x10];
    u8 filler68[0x100 - 0x68];
    s16 unk100[4];
    u16 unk108[4];
    u8 filler110[0x130 - 0x110];
    u16 unk130[2];
    u8 filler134[0x198 - 0x134];
    u32 unk198;
    u8 filler19C[0x1A0 - 0x19C];
    u32 unk1A0;
    u32 unk1A4;
    u8 filler1A8[0x1D4 - 0x1A8];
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
    u8 filler204[0x20C - 0x204];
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
    s16 unk242;
    s16 unk244;
    u8 filler246[0x248 - 0x246];
    s32 unk248;
    u8 filler24C[0x294 - 0x24C];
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

struct BitsMode
{
    u8 low : 3;
    u8 high : 5;
};

struct BitsFlag1D6
{
    u8 b0 : 1;
    u8 b1 : 1;
    u8 rest : 6;
};

struct Bits1D8
{
    u8 lo : 2;
    u8 b2 : 1;
    u8 rest : 5;
};

struct Bits33E
{
    u8 lo : 4;
    u8 b4 : 1;
    u8 rest : 3;
};

void wander_to_edge(struct Enemy *ent, s32 steps, s32 dist);
void start_axis_move(struct Enemy *ent, s32 a, s32 b, s32 c);
s32 advance_move(struct Enemy *ent);
s32 step_z(struct Enemy *ent);
u8 step_pos_xy_c(struct Enemy *ent);
void load_record_fields(struct Enemy *ent, u32 mode);
void load_hit_box_words(struct Enemy *ent, u32 mode);
void reset_record_fields(struct Enemy *ent);
void run_state_handler(void);
void enemy_move_axis(void);
void enemy_check_owner_box(void);
void enemy_start_fall(void);
void enemy_start_fall_alt(void);
void reset_to_home(void);
void fall_landing_pick_1d8(void);
s32 find_active_entry(struct Enemy *owner, u8 *idx);
void enemy_seek_partner_axis(void);
void enemy_seek_partner_axis_alt(void);
u8 entry_box_check(struct Enemy *parent, struct Enemy *obj);
void start_axis_wander(struct Enemy *parent, struct Enemy *obj, u32 *slot);
void start_axis_wander_alt(struct Enemy *parent, struct Enemy *obj, u32 *slot);
void fall_landing_state(struct Enemy *parent, struct Enemy *obj, u32 *slot);
void fall_landing_active_state(struct Enemy *parent, struct Enemy *obj, u32 *slot);
void start_fall_to_target(struct Enemy *parent, struct Enemy *obj, u32 *slot);
void start_fall_to_target_alt(struct Enemy *parent, struct Enemy *obj, u32 *slot);
void fall_landing_entry(void);
void fall_landing_check_1d8(struct Enemy *parent, struct Enemy *obj, u32 *slot);
void fall_landing_check_1d8_alt(struct Enemy *parent, struct Enemy *obj, u32 *slot);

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
    advance_move(obj);
    if ((step_z(obj) << 24) == 0)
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
        if (entry_box_check(parent, obj))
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
    step_pos_xy_c(obj);
    if ((step_z(obj) << 24) == 0)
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

    wander_to_edge(obj, 0x40, 0x200);
    start_axis_move(obj, 0x6C00, 0, 1);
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
    advance_move(obj);
    if ((step_z(obj) << 24) == 0)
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
            && (find_active_entry(parent, &local.idx) << 24))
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
    step_pos_xy_c(obj);
    if ((step_z(obj) << 24) == 0)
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

    wander_to_edge(obj, 0x40, 0x200);
    start_axis_move(obj, 0x6C00, 0, 1);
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
