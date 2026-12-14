#include "global.h"

struct AttrBits
{
    u8 b0 : 1;
    u8 b1 : 1;
    u8 b2 : 1;
    u8 b3 : 1;
    u8 b4 : 1;
    u8 b5 : 1;
    u8 b6 : 1;
    u8 b7 : 1;
};

struct PackObj
{
    u8 filler0[0x20];
    u8 *attrPtr;
    u8 filler24[0x208 - 0x24];
    struct AttrBits attrs;
};

extern u8 *gUnk_03000FC0;
void cpu_set(const void *src, void *dst, u32 ctl);

typedef union __attribute__((packed)) { u8 value; } ByteArg __attribute__((transparent_union));

/* ScenePartSprite.levels (byte 0x1F) */
struct SpriteLevelBits
{
    u8 lo2 : 2;
    u8 mid2 : 2;
    u8 hi4 : 4;
} __attribute__((packed));

/* ScenePart byte 0x24 */
struct PartBits24
{
    u8 low3 : 3;
    u8 rest : 5;
} __attribute__((packed));

/* a sprite of a scene part (ScenePart.sprite294 / sprite368 / sprite36C) */
struct ScenePartSprite
{
    u8 filler0[0x4];
    u16 half4;
    u16 half6;
    u8 filler8[0xE - 0x8];
    u16 depthE;
    u8 frame10;
    u8 filler11[0x14 - 0x11];
    s8 frame14;
    u8 filler15[0x1F - 0x15];
    u8 lo2 : 2;
    u8 mid2 : 2;
    u8 hi4 : 4;
};

/* a this-adjustment and a method of a part's class table */
struct VtSlot
{
    s16 offset;
    void (*fn)();
};

struct PartClass
{
    u8 filler0[0x30];
    s16 refreshThisAdj;
    u8 filler32[0x34 - 0x32];
    void (*refresh)(void *self, u32 arg);
};

/* a child entity of the scene object (entities[], sub200 / sub204 are the two leads) */
struct ScenePart
{
    u8 filler0;
    s8 link01;
    u8 byte02;
    u8 filler03;
    s16 half04;
    u8 filler06[0xC - 0x6];
    s32 posX;
    s32 posY;
    s32 posZ;
    s32 posZB;
    u8 filler1C[0x24 - 0x1C];
    u8 low3_24 : 3;
    u8 rest24 : 5;
    u8 filler25[0x54 - 0x25];
    u8 byte54;
    u8 filler55[0x216 - 0x55];
    u8 flags216;
    u8 filler217[0x23E - 0x217];
    u16 half23E;
    u8 filler240[0x242 - 0x240];
    u16 half242;
    u16 half244;
    u8 filler246[0x25C - 0x246];
    s32 unk25C;
    u16 half260;
    u8 filler262[0x294 - 0x262];
    struct ScenePartSprite *sprite294;
    u8 filler298[0x2B5 - 0x298];
    u8 flags2B5;
    u8 flags2B6;
    u8 filler2B7[0x338 - 0x2B7];
    struct PartClass *cls;
    u8 filler33C[0x350 - 0x33C];
    u8 flags350;
    u8 flags351;
    u8 flags352;
    u8 filler353[0x358 - 0x353];
    u8 flags358;
    u8 filler359[0x368 - 0x359];
    struct ScenePartSprite *sprite368;
    struct ScenePartSprite *sprite36C;
};

struct SceneObj
{
    u8 state;
    u8 filler1[0x4 - 0x1];
    u32 frame4;
    u8 filler8[0x1C - 0x8];
    u8 *table;
    u8 filler20[0x28 - 0x20];
    struct ScenePart *entities[32];
    struct ScenePart *sub0A8[8];
    u8 filler0C8[0xD0 - 0xC8];
    u16 *stageD0;
    u8 filler0D4[0xE8 - 0xD4];
    u32 unkE8;
    u32 unkEC;
    u8 filler0F0[0xF8 - 0xF0];
    u8 flagsF8;
    u8 flagsF9;
    u16 halfFA;
    u8 flagsFC;
    u8 flagsFD;
    u16 half0FE;
    u8 filler100[0x10A - 0x100];
    s8 byte10A;
    u8 childCount;
    u8 filler10C[0x112 - 0x10C];
    u8 modeStart;
    u8 modeCount;
    u8 filler114[0x11A - 0x114];
    u8 animStart;
    u8 animCount;
    u8 motionStart;
    u8 motionCount;
    u16 half11E;
    u8 filler120[0x124 - 0x120];
    u16 half124;
    u8 filler126[0x12A - 0x126];
    u8 flags12A;
    s8 slot;
    u8 state12C;
    u8 flags12D;
    u16 half12E;
    u16 half130;
    u8 filler132[0x200 - 0x132];
    struct ScenePart *sub200;
    struct ScenePart *sub204;
    u8 flags208;
    u8 flags209;
    u8 flags20A;
    u8 flags20B;
    u8 filler20C[0x246 - 0x20C];
    u8 flags246;
    u8 filler247[0x26E - 0x247];
    s16 timer26E;
    u8 filler270[0x27A - 0x270];
    u16 half27A;
    u16 half27C;
    s16 camX;
    s16 camY;
    u8 filler282[0x286 - 0x282];
    u16 mapW;
    u16 mapH;
    u8 filler28A[0x290 - 0x28A];
    s8 byte290;
    u8 flags291;
    u8 filler292[0x2A8 - 0x292];
    u8 flags2A8;
    u8 flags2A9;
    u16 half2AA;
    u8 filler2AC[0x2B8 - 0x2AC];
    u8 flags2B8;
    u8 filler2B9;
    u8 byte2BA;
    u8 byte2BB;
    u8 filler2BC[0x2D8 - 0x2BC];
    u8 flags2D8;
    u8 filler2D9;
    u16 half2DA;
    s32 unk2DC;
    s32 unk2E0;
    s32 unk2E4;
    s32 unk2E8;
    u8 filler2EC[0x304 - 0x2EC];
    void *map304;
    u8 filler308[0x31C - 0x308];
    void *sub31C;
};

struct SceneBits8
{
    u8 b0 : 1;
    u8 b1 : 1;
    u8 b2 : 1;
    u8 b3 : 1;
    u8 b4 : 1;
    u8 b5 : 1;
    u8 b6 : 1;
    u8 b7 : 1;
} __attribute__((packed));

/* the same eight flags as unsigned int bit fields (a value read comes out word-sized) */
struct SceneBitsW
{
    u32 b0 : 1;
    u32 b1 : 1;
    u32 b2 : 1;
    u32 b3 : 1;
    u32 b4 : 1;
    u32 b5 : 1;
    u32 b6 : 1;
    u32 b7 : 1;
} __attribute__((packed));

/* SceneObj.flags246: the pair formation */
struct SceneField246
{
    u8 lo2 : 2;
    u8 field : 3;
    u8 hi3 : 3;
} __attribute__((packed));

struct SceneBits2A8
{
    u8 lo5 : 5;
    u8 b5 : 1;
    u8 b6 : 1;
    u8 b7 : 1;
} __attribute__((packed));

struct SceneBits2A9
{
    u8 lo2 : 2;
    u8 field : 3;
    u8 b5 : 1;
    u8 b6 : 1;
    u8 b7 : 1;
} __attribute__((packed));

struct SceneBits2D8
{
    u8 lo5 : 5;
    u8 hi3 : 3;
} __attribute__((packed));

struct SceneBitsFA
{
    u32 lo5 : 5;
    u32 field : 5;
    u32 hi6 : 6;
} __attribute__((packed));

struct SceneBitsF8
{
    u16 lo6 : 6;
    u16 b6 : 1;
    u16 b7 : 1;
    u16 b8 : 1;
    u16 b9 : 1;
    u16 hi6 : 6;
} __attribute__((packed));

/* SceneObj.flags208 read as a word and masked to the field that says which lead is in front
   (bits 15-16): 0x8000 means lead 1, 0x10000 means lead 2 */
#define SCENE_LEAD_BITS(obj) (*(u32 *)&(obj)->flags208 & 0x18000)

struct SysDisplay
{
    u16 unk0;
    u16 dispcnt;
};

/* the bytes at offset off of o seen as a struct type, accessed as a member of a padded struct
   (so the address is formed at the access, after the value is computed) */
#define MEMBER(o, off, type) (((struct { u8 pad[off]; struct type t; } *)(o))->t)

extern u8 gSys[];
extern u16 gUnk_02000272;
extern u8 *gEffectState;

static inline void dma_cnt_stop(u8 *base)
{
    *(vu16 *)(base + 0xA) &= 0xC5FF;
    *(vu16 *)(base + 0xA) &= 0x7FFF;
    *(vu16 *)(base + 0xA);
}

void unload_scene(struct SceneObj *obj);
void obj_start_battle(struct SceneObj *obj);
void object_start_kind(struct SceneObj *obj);
void object_start_flag(struct SceneObj *obj);
void object_start_sign(struct SceneObj *obj);
void obj_start_scene_mode2(struct SceneObj *obj);
void scene_transition_step(struct SceneObj *obj);
void scene_end_begin(struct SceneObj *obj);
void sprites_obj_step_move(struct SceneObj *obj);
/* returns 1 when bits 0-1 of flagsF9 are set, else 0; the result is wider than a byte, so a
   caller that only tests it narrows it to u8 first */
u16 obj_has_pending_bits(struct SceneObj *obj);
u8 object_mode_check(struct SceneObj *obj);
void update_link_slot(void);
void obj_sequence_step(struct SceneObj *obj);
u8 obj_test_mode(struct SceneObj *obj, u32 mode);
void advance_pair_frames(struct SceneObj *obj, u32 mask);
void entity_update_obj_update_stage(struct SceneObj *obj, u16 *stage);
void obj_step_if_ready(struct SceneObj *obj, u16 *stage);
void advance_obj_motion(struct ScenePart *part, struct ScenePart **entities);
u8 obj_flags_2b5_07_set(struct ScenePart *part);
void pair_turn_and_sample(struct SceneObj *obj, u32 mode);
void sub_08035988(struct SceneObj *obj);
void sub_08033BAC(struct SceneObj *obj, struct ScenePart *part);
void sub_08034884(struct SceneObj *obj, struct ScenePart *part);
void advance_anim_frame(struct SceneObj *obj, struct ScenePart *part, u32 a, u32 b);
void pair_set_mode(struct SceneObj *obj, u32 mode, u32 flag);
void set_0d80_slot(void (*fn)(void), u32 slot);
void draw_entity_sprite(struct SceneObj *obj);
void set_scene_slot(struct SceneObj *obj, s32 slot);
void set_obj_12c_field(struct SceneObj *obj, u32 menuId);
void set_obj_flags_12c_bit0(struct SceneObj *obj);
void set_obj_flags_12c_bit1(struct SceneObj *obj);
void set_scene_state(struct SceneObj *obj, u32 flag, u32 mode);
void set_scene_loaded(struct SceneObj *obj);
void set_scene_flag_20(struct SceneObj *obj);
void obj_reinit(struct SceneObj *obj, u16 id, s32 flag, u8 dir, s32 x, s32 y, s32 z, s32 zero, s32 w, s32 v, ByteArg f);
void update_obj_pair_anim(struct SceneObj *obj);
u8 obj_flag_291_bit0(struct SceneObj *obj);
void obj_set_draw_attrs(struct SceneObj *obj, u16 id, u8 index, u8 bit5, u32 field2, u32 byte2AE, u32 byte2AF, u32 bit7, u32 bit1, u32 bit0, u32 bit5Of2A9);
void update_sub_objects(struct SceneObj *obj);
void step_offset_244(struct SceneObj *obj);
s32 obj_compare_depth(struct ScenePart *a, struct ScenePart *b);
void set_slot_value(u32 id, s32 value);
void swap_sub_pair(struct SceneObj *obj, s32 mode);
void start_sub_pair_step(struct SceneObj *obj, s32 mode);
void reset_slot_50(struct SceneObj *obj);
u8 test_flag(u8 *table, u8 *tableB, u16 id);
void set_object_mode(struct SceneObj *obj, u32 mode, u32 drawArgA, u16 drawArgB, u16 blockMaskLo, u16 blockMaskHi);
void obj_step_anim(struct ScenePart *part, u32 frame);
void motion_obj_step_motion(struct ScenePart *part);
void refresh_sub_pair_lists(struct SceneObj *obj);
void step_sub_pair(struct SceneObj *obj);
void obj_pair_tick(struct SceneObj *obj);
void pair_frame_update(struct SceneObj *obj);
void update_sub_pair_layers(struct SceneObj *obj);
void obj_select_state_code(struct ScenePart *part, u32 mode);
void obj_update_mode(struct ScenePart *part);
void obj_advance_step(struct ScenePart *part, struct ScenePart **list, u32 count);
void camera_update(struct SceneObj *obj, s32 mode);
void write_oam_entry(struct ScenePart *part, s32 x, s32 y);
void update_footprint_level(struct ScenePart *part);
void sync_levels_with_list(struct ScenePart *part, struct ScenePart **list, s32 count);
void update_entry_sprites(struct SceneObj *obj);
void update_obj_list(void);
void clamp_camera_to_map(void *map, s32 x, s32 y);
void show_text_window(void *window, u16 y, u8 *text, u16 width);

/* Per-frame update of the scene object. Remaining differences to the original:
   - the original walks the first two obj_advance_step calls with a post-incremented copy of the
     sub0A8 pointer (ldmia), this code reloads the base each time; that makes it 2 bytes longer,
     which moves the padding of the next two literal pools;
   - in the camera loop of the flags291 case, the first call gets the entities pointer through r7
     instead of straight from its stack slot. */
NONMATCH("asm/code_08023DE8/scene_obj_update.s", void scene_obj_update(struct SceneObj *obj))
{
    s32 lvl;
    struct ScenePart **parts; /* walks obj->entities or a slice of it */
    s32 a;
    s32 b;
    struct ScenePart *linked;

    if (obj->slot != -1)
    {
        unload_scene(obj);
        return;
    }
    if (obj->flags2A8 & 0x40)
    {
        obj_start_battle(obj);
        return;
    }
    if ((obj->state12C & 0xFC) != 0xF8)
    {
        object_start_kind(obj);
        return;
    }
    if (obj->state12C & 1)
    {
        object_start_flag(obj);
        return;
    }
    if (obj->state12C & 2)
    {
        object_start_sign(obj);
        return;
    }
    if (obj->flags12D & 1)
    {
        obj_start_scene_mode2(obj);
        return;
    }
    if (obj->flags12D & 0x10)
    {
        scene_transition_step(obj);
        return;
    }
    if (obj->flags12D & 0x20)
    {
        scene_end_begin(obj);
        return;
    }

    if (obj->byte10A > 0)
    {
        obj->byte10A--;
        if (obj->flags12A >= 1 && obj->flags12A <= 5 && obj->byte10A == 0)
            MEMBER(obj, 0xFC, SceneBits8).b2 = 1;
    }
    /* copy bit 3 of flags20A into bit 4, through the word-typed view */
    MEMBER(obj, 0x20A, SceneBitsW).b4 = MEMBER(obj, 0x20A, SceneBitsW).b3;
    if (!MEMBER(obj, 0x291, SceneBits8).b0 && (obj->flags2A9 & 0x40))
    {
        sprites_obj_step_move(obj);
        MEMBER(obj, 0x2A9, SceneBits8).b6 = obj_has_pending_bits(obj);
    }

    switch (obj->flags12A)
    {
    case 0:
        break;
    case 1:
        if (object_mode_check(obj))
            break;
        if (obj->flags2B8 & 0x10)
            break;
        obj->flags12A = 2;
        MEMBER(obj, 0xF9, SceneBits8).b4 = 0;
        MEMBER(obj, 0xF9, SceneBits8).b5 = 0;
        break;
    case 2:
        if ((obj->flagsFD & 8) && !object_mode_check(obj))
        {
            gUnk_02000272 = obj->half0FE;
            MEMBER(obj, 0xFD, SceneBits8).b3 = 0;
            ((struct SysDisplay *)gSys)->dispcnt |= 0x8000;
        }
        update_link_slot();
        obj_sequence_step(obj);
        if (!(obj->sub200->flags358 & 8) && obj_test_mode(obj, 6))
            advance_pair_frames(obj, 3);
        if (*(u32 *)&obj->flags208 & 0x10000100)
            break;
        entity_update_obj_update_stage(obj, obj->stageD0);
        obj_step_if_ready(obj, obj->stageD0);
        break;
    case 3:
        advance_obj_motion(obj->sub204, obj->entities);
        if (obj_flags_2b5_07_set(obj->sub204))
            break;
        obj->sub200->half242 = obj->sub200->half244 = obj->sub204->half242 = obj->sub204->half244 = 0;
        MEMBER(obj->sub200, 0x2B6, SceneBits8).b6 = MEMBER(obj->sub200, 0x2B6, SceneBits8).b7
            = MEMBER(obj->sub204, 0x2B6, SceneBits8).b6 = MEMBER(obj->sub204, 0x2B6, SceneBits8).b7 = 0;
        MEMBER(obj->sub200, 0x351, SceneBits8).b6 = MEMBER(obj->sub204, 0x351, SceneBits8).b6 = 0;
        obj->sub204->half23E = obj->sub200->half23E = obj->sub200->half260;
        MEMBER(obj, 0x208, SceneBitsW).b4 = 1;
        pair_turn_and_sample(obj, 0);
        switch (MEMBER(obj, 0x246, SceneField246).field)
        {
        case 2:
            if (obj->sub204->byte54 == 0)
            {
                MEMBER(obj, 0x20B, SceneBits8).b4 = 1;
                sub_08035988(obj);
            }
            break;
        case 3:
            if (obj->sub204->byte54 == 1)
            {
                MEMBER(obj, 0x20B, SceneBits8).b4 = 1;
                sub_08033BAC(obj, obj->sub204);
            }
            break;
        case 4:
            if (obj->sub204->byte54 == 1)
            {
                MEMBER(obj, 0x20B, SceneBits8).b4 = 1;
                sub_08034884(obj, obj->sub204);
                MEMBER(obj->sub200, 0x351, SceneBits8).b6 = 1;
            }
            break;
        }
        obj->flags12A = 2;
        MEMBER(obj, 0xF9, SceneBits8).b4 = 0;
        break;
    case 4:
        sprites_obj_step_move(obj);
        if ((u8)obj_has_pending_bits(obj))
            break;
        if (obj->sub204->sprite368->frame14 != -1)
        {
            obj->sub204->sprite368->frame10 = obj->sub204->sprite368->frame14;
            obj->sub204->sprite368->frame14 = -1;
        }
        obj->sub200->sprite368->frame14 = obj->sub200->sprite368->frame10;
        obj->sub200->sprite368->frame10 = 0;
        if (MEMBER(obj, 0xFA, SceneBitsFA).field == MEMBER(obj, 0x208, SceneBitsW).b2)
            MEMBER(obj, 0xFA, SceneBitsFA).field ^= 1;
        MEMBER(obj, 0x208, SceneBitsW).b2 ^= 1;
        {
            u8 *es = gEffectState;

            *(u32 *)(es + 0x528) = MEMBER(obj, 0x208, SceneBitsW).b2;
            *(u32 *)(es + 0x530) = MEMBER(obj, 0xFA, SceneBitsFA).field;
        }
        obj->sub200 = obj->entities[MEMBER(obj, 0x208, SceneBitsW).b2];
        obj->sub204 = obj->entities[MEMBER(obj, 0x208, SceneBitsW).b2 ^ 1];
        MEMBER(obj->sub200, 0x352, SceneBits8).b7 = 1;
        MEMBER(obj->sub204, 0x352, SceneBits8).b7 = 0;
        obj->sub200->sprite368->half4 = 1;
        obj->sub200->sprite368->half6 = 0x100;
        obj->sub204->sprite368->half4 = 2;
        obj->sub204->sprite368->half6 = 0x200;
        MEMBER(obj->sub200, 0x351, SceneBits8).b6 = 0;
        MEMBER(obj->sub204, 0x351, SceneBits8).b6 = 0;
        advance_anim_frame(obj, obj->sub200, 0, 0);
        advance_anim_frame(obj, obj->sub204, 0, 0);
        {
            u32 t = obj->unkE8;
            obj->unkE8 = obj->unkEC;
            obj->unkEC = t;
        }
        obj->flags12A = 2;
        MEMBER(obj, 0xF9, SceneBits8).b4 = 0;
        break;
    case 5:
        if (--obj->timer26E > 0)
            break;
        pair_set_mode(obj, 1, 0);
        MEMBER(obj->sub200, 0x351, SceneBits8).b6 = 0;
        MEMBER(obj->sub204, 0x351, SceneBits8).b6 = 0;
        obj->flags12A = 2;
        break;
    case 6:
    case 7:
    case 8:
    case 9:
    case 11:
    case 12:
    case 13:
    case 14:
    case 15:
    case 16:
    case 17:
        if (!(obj->flagsF9 & 0x40))
        {
            if (object_mode_check(obj))
                break;
            set_0d80_slot(NULL, 0);
            dma_cnt_stop((u8 *)0x040000B0);
            MEMBER(obj, 0xF9, SceneBits8).b6 = 1;
            break;
        }
        switch (obj->flags12A)
        {
        case 7:
        case 8:
            if (MEMBER(obj, 0x246, SceneField246).field == 7 && obj->flags12A != 8)
            {
                obj->byte2BB = obj->sub200->low3_24;
                obj->byte2BA = obj->sub200->byte02;
            }
            MEMBER(obj->sub200, 0x351, SceneBits8).b6 = 0;
            draw_entity_sprite(obj);
            MEMBER(obj, 0x2B8, SceneBits8).b6 = (obj->flags12A == 8);
            break;
        case 9:
            set_scene_slot(obj, 0);
            unload_scene(obj);
            MEMBER(obj, 0xF9, SceneBits8).b4 = 1;
            break;
        case 11:
            set_obj_12c_field(obj, -1);
            object_start_kind(obj);
            MEMBER(obj, 0xF9, SceneBits8).b4 = 1;
            break;
        case 12:
            set_obj_flags_12c_bit0(obj);
            object_start_flag(obj);
            MEMBER(obj, 0xF9, SceneBits8).b4 = 1;
            break;
        case 13:
            set_obj_flags_12c_bit1(obj);
            object_start_sign(obj);
            MEMBER(obj, 0xF9, SceneBits8).b4 = 1;
            break;
        case 14:
            set_scene_state(obj, 0, 0);
            obj_start_scene_mode2(obj);
            MEMBER(obj, 0xF9, SceneBits8).b4 = 1;
            break;
        case 15:
            set_scene_loaded(obj);
            scene_transition_step(obj);
            return;
        case 16:
            set_scene_flag_20(obj);
            scene_end_begin(obj);
            return;
        case 17:
        {
            u8 one[1];

            advance_anim_frame(obj, obj->sub200, 0, 0);
            advance_anim_frame(obj, obj->sub204, 0, 0);
            one[0] = 1;
            MEMBER(obj, 0x208, SceneBitsW).b2 ^= 1;
            *(u32 *)(gEffectState + 0x528) = MEMBER(obj, 0x208, SceneBitsW).b2;
            obj->sub204 = obj->entities[MEMBER(obj, 0x208, SceneBitsW).b2 ^ 1];
            {
                u16 id = obj->half2DA;
                u8 dir = MEMBER(obj, 0x2D8, SceneBits2D8).hi3;
                s32 x = obj->unk2DC;
                s32 y = obj->unk2E0;
                s32 z = obj->unk2E4;
                s32 zb = obj->unk2E8;

                MEMBER(obj, 0x2D8, SceneBits2D8).lo5 = one[0] ^ MEMBER(obj, 0x208, SceneBitsW).b2;
                obj->half2DA = obj->half124;
                MEMBER(obj, 0x2D8, SceneBits2D8).hi3 = obj->sub204->low3_24;
                obj->unk2DC = obj->sub204->posX;
                obj->unk2E0 = obj->sub204->posY;
                obj->unk2E4 = obj->sub204->posZ;
                obj->unk2E8 = obj->sub204->posZB;
                MEMBER(obj->sub200, 0x351, SceneBits8).b6 = 0;
                MEMBER(obj->sub204, 0x351, SceneBits8).b6 = 0;
                obj_reinit(obj, id, 0, dir, x, y, z + zb, 0, 0, -1, (u8)1);
                MEMBER(obj->sub200, 0x352, SceneBits8).b7 = 1;
                MEMBER(obj->sub204, 0x352, SceneBits8).b7 = 0;
            }
            break;
        }
        }
        obj->flags12A = 0;
        return;
    case 10:
        if (obj->flagsF9 & 0x40)
            break;
        update_obj_pair_anim(obj);
        if (obj_flag_291_bit0(obj))
            break;
        MEMBER(obj, 0xF9, SceneBits8).b6 = 1;
        if (!(obj->flags291 & 4))
            break;
        obj_set_draw_attrs(obj, obj->half2AA, MEMBER(obj, 0x2A8, SceneBits2A8).lo5,
                           (obj->flags2A8 >> 5) & 1, MEMBER(obj, 0x2A9, SceneBits2A9).field,
                           -1, -1, 0, 0, 0, MEMBER(obj, 0x2A9, SceneBits2A9).b5);
        obj_start_battle(obj);
        obj->flags12A = 0;
        return;
    }

    update_sub_objects(obj);
    step_offset_244(obj);
    if (obj->flags12A == 2)
    {
        if (obj_test_mode(obj, 4) && !(obj->flags209 & 1)
            && obj->sub200->unk25C == -1 && obj->sub204->unk25C == -1
            && obj->sub200->half04 <= 1 && obj->sub204->half04 <= 1)
        {
            if (obj->flags208 & 1)
            {
                if (obj->flags208 & 0x10)
                {
                    if (obj_compare_depth(obj->sub200, obj->sub204) == 0)
                    {
                        set_slot_value(!(obj->flags208 & 4) ? 0x1B : 9, -1);
                        swap_sub_pair(obj, 0);
                    }
                }
                else
                {
                    if (MEMBER(obj, 0x2D8, SceneBits2D8).lo5 == 0x1F)
                        set_slot_value(!(obj->flags208 & 4) ? 0x1B : 9, -1);
                    else if (obj->sub204->sprite368->frame14 != -1)
                    {
                        obj->sub204->sprite368->frame10 = obj->sub204->sprite368->frame14;
                        obj->sub204->sprite368->frame14 = -1;
                    }
                    start_sub_pair_step(obj, 0);
                    if (MEMBER(obj, 0x2D8, SceneBits2D8).lo5 != 0x1F)
                    {
                        obj->sub200->sprite368->frame14 = obj->sub200->sprite368->frame10;
                        obj->sub200->sprite368->frame10 = 0;
                    }
                }
            }
            else
                reset_slot_50(obj);
        }
        if (obj_test_mode(obj, 5) && test_flag(gUnk_03000FC0 + 0x38C, NULL, 0x224))
        {
            if (!(obj->flags20B & 0x80))
            {
                set_object_mode(obj, 2, 8, 0, 0xFFFF, 0xFFFF);
                set_slot_value(0x54, -1);
                obj->flags12A = 11;
            }
            else
                reset_slot_50(obj);
        }
    }

    if (!(obj->flags291 & 1) || obj->byte290 < 0)
    {
        parts = obj->entities;
        {
            s32 j = obj->childCount;

            for (; j != 0; j--, parts++)
            {
                if (*parts != NULL)
                {
                    {
                        struct VtSlot *entry = (struct VtSlot *)((u8 *)(*parts)->cls + 0x58);

                        entry->fn((u8 *)(*parts) + entry->offset);
                    }
                    {
                        struct VtSlot *entry = (struct VtSlot *)((u8 *)(*parts)->cls + 0x88);

                        entry->fn((u8 *)(*parts) + entry->offset);
                    }
                }
            }
        }
        if (obj->animStart != 0)
        {
            struct ScenePart **list = &obj->entities[obj->animStart];
            s32 j = obj->animCount;

            for (; j != 0; j--, list++)
            {
                if (!((*list)->flags216 & 0x20))
                    obj_step_anim(*list, obj->frame4);
            }
        }
        if (obj->motionStart != 0)
        {
            s32 j;

            parts = &obj->entities[obj->motionStart];
            j = obj->motionCount;
            for (; j != 0; j--, parts++)
            {
                if (!((*parts)->flags2B5 & 8))
                    motion_obj_step_motion(*parts);
            }
        }
        if (obj->flags209 & 1)
            refresh_sub_pair_lists(obj);
        if (!(obj->flags2A9 & 0x40))
        {
            if (obj->flags291 & 1)
                step_sub_pair(obj);
            else if (obj->sub200->flags358 & 8)
                obj_pair_tick(obj);
            else
                pair_frame_update(obj);
        }
        update_sub_pair_layers(obj);
        obj_select_state_code(obj->sub200, MEMBER(obj, 0x246, SceneField246).field);
        obj_select_state_code(obj->sub204, MEMBER(obj, 0x246, SceneField246).field);
        if (obj->modeCount != 0)
        {
            struct ScenePart **list = &obj->entities[obj->modeStart];
            s32 j = obj->modeCount;

            for (; j != 0; j--, list++)
                obj_update_mode(*list);
        }
        {
            s32 i;

            for (i = 0; i < 8; i++)
                obj_advance_step(obj->sub0A8[i], obj->entities, obj->childCount);
        }
    }

    if (!(obj->flags291 & 1) || obj->byte290 <= 0)
    {
        if (obj->flags12A != 7 && obj->flags12A != 8
            && MEMBER(obj, 0xF8, SceneBitsF8).b6 && !MEMBER(obj, 0xF8, SceneBitsF8).b8
            && !MEMBER(obj, 0xF8, SceneBitsF8).b9)
            camera_update(obj, MEMBER(obj, 0xFA, SceneBitsFA).field);
        obj->camX = obj->half27A + obj->half12E;
        obj->camY = obj->half27C + obj->half130;
        if (obj->camX < 0)
            obj->camX = 0;
        else if (obj->camX > obj->mapW - 0xF0)
            obj->camX = obj->mapW - 0xF0;
        if (obj->camY < 0)
            obj->camY = 0;
        else if (obj->camY > obj->mapH - 0xA0)
            obj->camY = obj->mapH - 0xA0;
        parts = obj->entities;
        if (!(obj->flags291 & 1))
        {
            s32 j = obj->childCount;

            for (; j != 0; j--, parts++)
            {
                {
                    struct VtSlot *entry = (struct VtSlot *)((u8 *)(*parts)->cls + 0x40);

                    entry->fn((u8 *)(*parts) + entry->offset, obj->camX, obj->camY, obj->entities);
                }
                (*parts)->cls->refresh((u8 *)(*parts) + (*parts)->cls->refreshThisAdj, 0);
                {
                    struct VtSlot *entry = (struct VtSlot *)((u8 *)(*parts)->cls + 0x48);

                    entry->fn((u8 *)(*parts) + entry->offset);
                }
            }
        }
        else
        {
            s32 i;
            s32 j = obj->childCount;

            for (i = 0; j != 0; j--, i++)
            {
                {
                    struct VtSlot *entry = (struct VtSlot *)((u8 *)parts[i]->cls + 0x40);

                    entry->fn((u8 *)parts[i] + entry->offset, obj->camX, obj->camY, obj->entities);
                }
                {
                    struct VtSlot *entry = (struct VtSlot *)((u8 *)parts[i]->cls + 0x48);

                    entry->fn((u8 *)parts[i] + entry->offset);
                }
            }
        }
        {
            struct ScenePart **p = obj->sub0A8;
            s32 j = 8;

            for (; j != 0; j--, p++)
            {
                write_oam_entry(*p, obj->camX, obj->camY);
                update_footprint_level(*p);
            }
        }
    }

    if (!(obj->flags291 & 1) || obj->byte290 < 0)
    {
        if ((obj->flags208 & 0x10) && obj->sub200->posY == obj->sub204->posY)
        {
            if (SCENE_LEAD_BITS(obj) == 0x8000)
                obj->sub200->sprite294->depthE--;
            else if (SCENE_LEAD_BITS(obj) == 0x10000)
                obj->sub204->sprite294->depthE--;
        }
        if (obj->sub200->link01 != -1)
        {
            linked = obj->entities[obj->sub200->link01];
            lvl = (u8)(linked->sprite294->mid2 > linked->sprite294->lo2
                ? linked->sprite294->lo2
                : linked->sprite294->mid2);
            if (lvl < obj->sub200->sprite294->lo2)
                obj->sub200->sprite294->lo2 = lvl;
            if (lvl < obj->sub200->sprite294->mid2)
                obj->sub200->sprite294->mid2 = lvl;
            if (lvl < obj->sub200->sprite36C->lo2)
                obj->sub200->sprite36C->lo2 = lvl;
            if (lvl < obj->sub200->sprite36C->mid2)
                obj->sub200->sprite36C->mid2 = lvl;
            if (obj->sub200->sprite294->depthE >= linked->sprite294->depthE)
                obj->sub200->sprite294->depthE = linked->sprite294->depthE - 1;
            if (obj->sub200->sprite36C->depthE >= linked->sprite294->depthE)
                obj->sub200->sprite36C->depthE = linked->sprite294->depthE - 1;
        }
        if (obj->sub204->link01 != -1)
        {
            linked = obj->entities[obj->sub204->link01];
            lvl = (u8)(linked->sprite294->mid2 > linked->sprite294->lo2
                ? linked->sprite294->lo2
                : linked->sprite294->mid2);
            if (lvl < obj->sub204->sprite294->lo2)
                obj->sub204->sprite294->lo2 = lvl;
            if (lvl < obj->sub204->sprite294->mid2)
                obj->sub204->sprite294->mid2 = lvl;
            if (lvl < obj->sub204->sprite36C->lo2)
                obj->sub204->sprite36C->lo2 = lvl;
            if (lvl < obj->sub204->sprite36C->mid2)
                obj->sub204->sprite36C->mid2 = lvl;
            if (obj->sub204->sprite294->depthE >= linked->sprite294->depthE)
                obj->sub204->sprite294->depthE = linked->sprite294->depthE - 1;
            if (obj->sub204->sprite36C->depthE >= linked->sprite294->depthE)
                obj->sub204->sprite36C->depthE = linked->sprite294->depthE - 1;
        }
        if ((a = obj->sub200->posY) / 256 < (b = obj->sub204->posY) / 256
            || (a / 256 == b / 256 && SCENE_LEAD_BITS(obj) == 0x10000))
        {
            sync_levels_with_list(obj->sub200, obj->entities, obj->childCount);
            sync_levels_with_list(obj->sub204, obj->entities, obj->childCount);
        }
        else
        {
            sync_levels_with_list(obj->sub204, obj->entities, obj->childCount);
            {
                struct ScenePart **list = obj->entities;

                sync_levels_with_list(obj->sub200,
                                  MEMBER(obj, 0x246, SceneField246).field == 3 ? list + 1 : list,
                                  MEMBER(obj, 0x246, SceneField246).field == 3 ? obj->childCount - 1 : obj->childCount);
            }
        }
        update_entry_sprites(obj);
        update_obj_list();
        if (obj->sub200->flags350 & 0x3F)
            obj->half11E = *obj->stageD0;
    }

    clamp_camera_to_map(obj->map304, obj->camX, obj->camY);
    if (obj->flagsFC & 4)
    {
        u8 *text = obj->table + 0x27C;

        show_text_window(obj->sub31C, !(obj->flagsFC & 2) ? 4 : 0x74, text, 0);
        MEMBER(obj, 0xFC, SceneBits8).b2 = 0;
    }
}
END_NONMATCH

/* Saves the scene object's state into its save block (attrPtr): copies the 0x574-byte work buffer
   at gUnk_03000FC0 (cpu_set, 0x15D words) to attrPtr + 4, puts attrs bits 0-4 into the block's
   flag byte as bits 1-5 (bits 6 and 7 stay where they are) and sets bit 0 to mark the block as
   holding a copy. obj_pack_attrs does the reverse. */
void scene_obj_return_copy(struct PackObj *obj)
{
    cpu_set(gUnk_03000FC0, obj->attrPtr + 4, 0x0400015D);
    ((struct AttrBits *)obj->attrPtr)->b1 = ((u32)*(u8 *)&obj->attrs << 31) >> 31;
    ((struct AttrBits *)obj->attrPtr)->b2 = ((u32)*(u8 *)&obj->attrs << 30) >> 31;
    ((struct AttrBits *)obj->attrPtr)->b3 = ((u32)*(u8 *)&obj->attrs << 29) >> 31;
    ((struct AttrBits *)obj->attrPtr)->b4 = ((u32)*(u8 *)&obj->attrs << 28) >> 31;
    ((struct AttrBits *)obj->attrPtr)->b5 = ((u32)*(u8 *)&obj->attrs << 27) >> 31;
    ((struct AttrBits *)obj->attrPtr)->b6 = (u8)(*(u8 *)&obj->attrs << 1) >> 7;
    ((struct AttrBits *)obj->attrPtr)->b7 = ((u32)*(u8 *)&obj->attrs << 24) >> 31;
    ((struct AttrBits *)obj->attrPtr)->b0 = 1;
}

/* Restores the scene object's state from its save block (attrPtr), the reverse of
   scene_obj_return_copy: copies the 0x15D words at attrPtr + 4 back into the work buffer at
   gUnk_03000FC0, takes the block's flag bits 1-5 back into attrs bits 0-4 and its bits 6-7 into
   attrs bits 6-7, and clears bit 0: the block no longer holds a copy. */
void obj_pack_attrs(struct PackObj *obj)
{
    cpu_set(obj->attrPtr + 4, gUnk_03000FC0, 0x0400015D); /* 32-bit words, 0x15D of them */
    obj->attrs.b0 = ((u32)*obj->attrPtr << 30) >> 31;
    obj->attrs.b1 = ((u32)*obj->attrPtr << 29) >> 31;
    obj->attrs.b2 = ((u32)*obj->attrPtr << 28) >> 31;
    obj->attrs.b3 = ((u32)*obj->attrPtr << 27) >> 31;
    obj->attrs.b4 = ((u32)*obj->attrPtr << 26) >> 31;
    obj->attrs.b6 = (u8)(*obj->attrPtr << 1) >> 7;
    obj->attrs.b7 = ((u32)*obj->attrPtr << 24) >> 31;
    ((struct AttrBits *)obj->attrPtr)->b0 = 0;
}
