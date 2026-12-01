#include "global.h"
#include "ram_routines.h"

struct LayoutNode
{
    struct LayoutNode *next;
    s32 x;
    s32 y;
    s32 z;
};

struct LayoutOffsets
{
    s32 unk0;
    s32 unk4;
    s32 unk8;
    s32 unkC;
};

struct ActionPart
{
    u8 filler0[0x14];
    struct LayoutOffsets offs;
    u8 filler24[0x38 - 0x24];
    struct LayoutNode *unk38;
    u8 filler3C[0x7D - 0x3C];
    u8 unk7D;
    u8 filler7E[0xD8 - 0x7E];
    s32 targetX;
    s32 targetY;
    s32 targetZ;
    u8 filler0E4[0xEC - 0xE4];
    s16 kind;
    u8 filler0EE[0x113 - 0xEE];
    u8 animFlag113;
    u8 filler114[0x11E - 0x114];
    u16 flags;
};

struct ActionRecord
{
    u8 filler0[0x12];
    u8 flags;
    u8 filler13[0x16 - 0x13];
    u16 unk16;
    u8 filler18[0x1E - 0x18];
    u8 unk1E;
    u8 filler1F;
    u8 display;
    u8 unk21;
    u8 filler22;
    u8 unk23;
};

struct ActionFlagBits
{
    u8 bit0 : 1;
    u8 mode : 2;
    u8 bit3 : 1;
    u8 high : 4;
};

struct ActionObj
{
    u8 filler0[0x08];
    struct ActionRecord *record;
    u8 filler0C[0x10 - 0x0C];
    s32 posX;
    s32 posY;
    s32 posZ;
    s16 unk1C;
    s16 unk1E;
    u8 filler20[0x28 - 0x20];
    struct ActionPart *part;
    struct ActionObj *owner;
    struct ActionObj *child;
    u8 filler34[0x38 - 0x34];
    s32 baseX;
    s32 baseY;
    s32 baseZ;
    u8 filler44[0x4C - 0x44];
    void (*state)(struct ActionObj *);
    u8 filler50[0x58 - 0x50];
    void *callback58;
    void *callback5C;
    void (*handler)(struct ActionObj *);
    u8 filler64[0x75 - 0x64];
    u8 timer;
    u8 ownerFlags;
    u8 markerFlags;
    u8 filler78;
    u8 childFlags;
    u8 filler7A[0x7C - 0x7A];
    s16 motionSpeed;
    u8 filler7E[0x80 - 0x7E];
    s32 link;
    s32 targetX;
    s32 targetY;
    s32 targetZ;
    u8 filler90[0x92 - 0x90];
    u16 effectCount;
    s32 accum;
    s32 effectTimer;
    s32 variant;
    s32 scale;
    s32 display;
    s32 level;
    s16 counter;
    s16 dirX;
    s16 dirY;
    s16 steps;
};

struct AngleStep
{
    u16 step[4]; /* per orbit slot (obj->dirY) */
};

extern const struct AngleStep gAngleStepTable[];
extern const u16 gWaveSlotTable[];

void sound_stop_song(u32 song);
void set_slot_value(u32 id, s32 value);
void obj_list_remove(struct ActionObj *obj);
void effect_spawn_at(u32 type, s32 x, s32 y, s32 h, struct ActionObj *owner);
void obj_update_orbit_pos(struct ActionObj *obj);
void obj_wave_step_b(struct ActionObj *obj);
extern const u16 gLevelLimitTable[][4];
extern u8 *gWorld;

/* Once the orbit progress passes the current slot's limit, stops that slot's song, moves on to the
   next slot (starting its song) and takes the next slot's angle step, signed by the direction. */
static inline void wave_next_slot(struct ActionObj *obj, s32 progress)
{
    if (progress > (gLevelLimitTable[obj->variant][obj->dirY] << 8))
    {
        if (gWaveSlotTable[obj->dirY] != 0)
        {
            sound_stop_song(gWaveSlotTable[obj->dirY]);
        }
        obj->dirY++;
        if (gWaveSlotTable[obj->dirY] != 0)
        {
            set_slot_value(gWaveSlotTable[obj->dirY], -1);
        }
        obj->accum = gAngleStepTable[obj->variant].step[obj->dirY] * (obj->scale * 2 - 1);
    }
}

/* One frame of the wave's first phase: moves the wave along its orbit, places the next wave slot (the direction depends on the scale sign), and when the 16.16 timer wraps counts a wave cycle; after six cycles the wave is removed and hands over to obj_wave_step_b. Spawns the wave's ring effect every few frames. */
void obj_wave_step_a(struct ActionObj *obj)
{
    u32 effect;
    s32 angle;

    obj_update_orbit_pos(obj);
    if (obj->scale != 0)
    {
        if (obj->dirY <= 2)
        {
            wave_next_slot(obj, (obj->counter << 16) + obj->effectTimer);
        }
    }
    else
    {
        if (obj->dirY <= 2)
        {
            wave_next_slot(obj, (obj->counter << 16) - obj->effectTimer);
        }
    }
    if ((u32)(obj->effectTimer + 0xFFFF) > 0x1FFFE)
    {
        obj->effectTimer -= obj->effectTimer / 0x10000 * 0x10000;
        obj->counter++;
        if (obj->counter > 5)
        {
            effect_spawn_at(0x2697, obj->dirX / 2 + 0x19, 0x6C, 0, NULL);
            obj_list_remove(obj);
            obj->level = 0;
            obj->counter = 0;
            obj->accum = (obj->scale * 2 - 1) * 0x300;
            ((struct ActionFlagBits *)&gWorld[0x2BF])->bit0 = 0;
            obj->state = obj_wave_step_b;
            set_slot_value(0x116, -1);
        }
    }
    if (obj->motionSpeed == 0)
    {
        angle = (obj->effectTimer / 0x100) & 0xFF;
        effect = 0x2680;
        if (angle <= 0x7F)
        {
            effect -= 9;
        }
        effect_spawn_at(effect, obj->baseX / 0x100, obj->baseY / 0x100, obj->baseZ / 0x100, obj);
        obj->motionSpeed = 4;
    }
    obj->motionSpeed--;
}
