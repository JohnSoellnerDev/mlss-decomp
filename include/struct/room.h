#ifndef GUARD_STRUCT_ROOM_H
#define GUARD_STRUCT_ROOM_H

#include "global.h"
#include "struct/vec2.h"
#include "struct/hit_entry.h"
#include "struct/bro_slot.h"
#include "struct/task.h"

struct TileObj;

struct MapPicture;

struct FieldMap;

struct BattleMap;

struct MenuMap;

/* Room.state246 as bits */
struct RoomState246Bits
{
    u8 unused0 : 1;
    u8 bit1 : 1;
    u8 mode : 3;
    u8 hi3 : 3;
} __attribute__((packed));

union RoomState246Byte
{
    u8 byte;
    struct RoomState246Bits bits;
} __attribute__((packed));

/* Room.linkFA as bits */
struct RoomLinkFABits
{
    u32 lo4 : 4; /* the links already reported */
    u32 hi4 : 4;
} __attribute__((packed));

union RoomLinkFA
{
    u8 byte;
    struct RoomLinkFABits bits;
} __attribute__((packed));

/* Room.slotUse as bits */
struct RoomSlotUseBits
{
    u16 flags : 7;
    u16 entryIdx : 6; /* an entry index */
    u16 count : 3; /* how many of the heapBufs slots are in use */
} __attribute__((packed, aligned(2)));

union RoomSlotUse
{
    u8 bytes[2];
    struct RoomSlotUseBits bits;
} __attribute__((packed, aligned(2)));

/* The room object: the field's manager for the current room. It holds the room's field objects
 * (entries[0] and entries[1] are the two bros, also kept in subA and subB), the room's data
 * tables, the hit list, the pair's shared state, the scroll and camera, and the room's tasks. */
struct Room
{
    struct Task task;
    struct SceneTable *table;
    void *attr20;
    u8 *blocks;
    struct FieldObj *entries[32]; /* the room's field objects (bros, items, enemies, entities) */
    struct TileObj *heapBufs[8];
    u16 *idTable;
    u16 *resList;
    u16 *keys; /* points at the held keys in gSys; bits 4-7: the d-pad */
    const struct AreaEntry *area;
    u8 *dataD8;
    u8 *blockTable; /* count, first block id (u16), offset back to its 8-byte entries (u16) */
    struct ZoneEntry *e0; /* zone table find_zone_offset searches */
    struct ZoneEntry *e4; /* zone the sub was found in */
    s32 unkE8;
    s32 unkEC;
    u32 dirtyMask;
    u16 unkF4;
    u16 unkF6;
    u8 flagsF8; /* bit 0: object callbacks pending */
    u8 flagsF9;
    union RoomLinkFA linkFA;
    u8 flagsFB; /* bit 2: half gravity, slower jumps; bits 3-7: sprite priority for A */
    u8 flagsFC;
    u8 flagsFD;
    u16 half0FE;
    s16 move100;
    u16 half102;
    u16 half104;
    u16 half106;
    u16 half108;
    u8 byte10A;
    u8 entryCount;
    u8 idCount;
    u8 resCount;
    u8 first1;
    u8 count1;
    u8 listAStart; /* entries[] index of list A (0: none) */
    u8 listACount;
    u8 modeStart;
    u8 modeCount;
    u8 listB1Start; /* lists B1 and B2 lie back to back in entries[] */
    u8 listB1Count;
    u8 listB2Start; /* the kind 5 entries (scene_entries): index of the first one */
    u8 listB2Count; /* and how many there are */
    u8 first6;
    u8 count6;
    u8 animStart;
    u8 animCount;
    u8 motionStart;
    u8 motionCount;
    u16 half11E;
    u16 half120;
    u8 filler122[0x124 - 0x122];
    u16 room; /* room id (enemy_motion picks per-room edge rules by it: 0x81, 0x83, 0x157, ...) */
    u16 unk126;
    u16 half128;
    u8 phase12A;
    s8 slot;
    u8 state12C;
    u8 flags12D;
    s16 shakeX; /* added to the camera's position */
    s16 shakeY;
    u8 filler132[0x134 - 0x132];
    struct HitEntry hits[16];
    u8 hitCount;
    u8 filler1F5;
    u16 seqTimer;
    s8 seqIndex;
    u8 filler1F9;
    u16 timer1FA;
    void *block1FC;
    struct FieldObj *subA;
    struct FieldObj *subB;
    /* flags208-flags20B are also cleared as one word (pair_units) or halfword (pair_sub_actions) */
    u8 flags208;
    u8 flags209;
    u8 flags20A;
    u8 flags20B;
    struct BroSlot slots[2];
    struct Vec2 *queue; /* motion queue, filled by queue_sub_motion */
    s16 speed240;
    u8 filler242[0x244 - 0x242];
    u16 half244;
    union RoomState246Byte state246; /* bits 2-4: the pair's current action (0-6, see pair_kind8_step) */
    u8 filler247;
    s16 pixX;
    s16 pixY;
    s16 relX;
    s16 relY;
    s8 step250;
    u8 count251;
    u8 field252;
    u8 filler253;
    s32 field254;
    u16 field258;
    s16 speed25A;
    u8 field25C;
    u8 filler25D[0x260 - 0x25D];
    u8 field260;
    u8 field261;
    u8 filler262[0x264 - 0x262];
    u32 field264;
    u16 field268;
    union RoomSlotUse slotUse;
    u8 filler26C[0x26E - 0x26C];
    s16 timer26E;
    s16 count270;
    u16 timer272;
    s16 unk274;
    s16 unk276;
    s16 unk278;
    u16 scrollX;
    u16 scrollY;
    s16 camX;
    s16 camY;
    u8 filler282[0x286 - 0x282];
    u16 mapWidth; /* pixels */
    u16 mapHeight;
    u8 byte28A;
    u8 byte28B;
    u8 byte28C;
    u8 byte28D;
    u8 byte28E;
    u8 byte28F;
    u8 gfxState; /* step of update_obj_gfx_state */
    u8 flags291;
    u16 half292;
    u16 half294;
    u8 filler296[0x2A8 - 0x296];
    u8 flags2A8;
    u8 flags2A9;
    u16 half2AA;
    u16 saved2AC;
    u8 byte2AE;
    u8 byte2AF;
    u8 byte2B0;
    u8 flags2B1;
    u8 filler2B2[0x2B4 - 0x2B2];
    u16 half2B4;
    u16 half2B6;
    u8 flags2B8;
    u8 byte2B9;
    u8 byte2BA;
    u8 byte2BB;
    s32 unk2BC;
    s32 unk2C0;
    s32 unk2C4;
    s32 unk2C8;
    s32 unk2CC;
    s32 zoneOffX; /* the sub's offset inside zone e4 */
    s32 zoneOffY;
    u8 flags2D8;
    u8 filler2D9;
    u16 unk2DA;
    s32 unk2DC;
    s32 unk2E0;
    s32 unk2E4;
    s32 unk2E8;
    u16 scrollFromX;
    u16 scrollFromY;
    u8 filler2F0[0x2F2 - 0x2F0];
    u16 scrollToX;
    u16 scrollToY;
    u8 filler2F6[0x2F8 - 0x2F6];
    u16 unk2F8;
    u16 scrollTime;
    u16 scrollDuration;
    u8 scrollAngle;
    u8 filler2FF[0x304 - 0x2FF];
    struct FieldMap *map; /* the map tile_query reads */
    void *mapView;
    void *task30C;
    struct Task *task310;
    void *menu314;
    void *sub318;
    struct FieldScript *effect31C;
    void *taskSlot;
};

/* Room.linkFA and flagsFB hold more: bits 5-9 are the entry index of the object the camera follows. */
struct RoomCameraBits
{
    u16 unk0 : 5;
    u16 target : 5;
    u16 unkA : 6;
} __attribute__((packed, aligned(2)));

#define ROOM_CAMERA_TARGET(room) (((struct RoomCameraBits *)&(room)->linkFA)->target)

/* Which of the two bros (entries 0 and 1) leads */
#define ROOM_LEAD_HERO(room) (((u32)(room)->flags208 << 29) >> 31)

#endif // GUARD_STRUCT_ROOM_H
