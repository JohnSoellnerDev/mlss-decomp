#ifndef GUARD_STRUCT_ROOM_H
#define GUARD_STRUCT_ROOM_H

#include "global.h"
#include "struct/vec2.h"
#include "struct/hit_entry.h"
#include "struct/bro_slot.h"
#include "struct/task.h"

struct WaterShot;
struct FieldMap;

/* What the bros do together (Room.pairMove, pair_set_mode) */
enum PairMove
{
    PAIR_MOVE_NONE,
    PAIR_MOVE_WATER, /* the bro in front is full of water and can spit it */
    PAIR_MOVE_MINI, /* the bro in front has been hammered small */
    PAIR_MOVE_UNDERGROUND, /* Luigi has been hammered into the ground */
    PAIR_MOVE_BARREL, /* one of them is in a barrel */
    PAIR_MOVE_5, /* pair actions 0x6C-0x76 */
    PAIR_MOVE_6, /* pair actions 0x77-0x7F */
    PAIR_MOVE_7 /* pair actions 0xA1-0xB2 */
};

/* What goes on in the room (Room.phase). From ROOM_LEAVE_6 on the room is left: scene_obj_update waits for
 * the fade and then starts what comes next. */
enum RoomPhase
{
    ROOM_IDLE,
    ROOM_ENTER, /* the picture fades in and the bros walk in */
    ROOM_PLAY,
    ROOM_BROS_JOIN, /* the second bro walks up to the first one */
    ROOM_SWITCH_LEADER, /* the camera moves to the other bro, who is on his own */
    ROOM_FILL_WATER, /* wait until the bro is full of water */
    ROOM_LEAVE_6,
    ROOM_CHANGE_ROOM,
    ROOM_CHANGE_ROOM_8, /* the same after pair actions 0xA1-0xB2 */
    ROOM_UNLOAD,
    ROOM_BATTLE,
    ROOM_MENU,
    ROOM_FLAG,
    ROOM_SIGN,
    ROOM_SCENE_MODE2,
    ROOM_GAME_OVER,
    ROOM_ENDING,
    ROOM_SWITCH_ROOM /* the other bro takes the lead in the room he was left in */
};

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
    struct WaterShot *shots[8]; /* the water the bros spit out */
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
    /* 0xF8 */
    u8 callbacksPending : 1; /* see run_pending_obj_callbacks */
    u8 unkF8_1 : 1;
    u8 unkF8_2 : 1;
    u8 unkF8_3 : 1;
    u8 unkF8_4 : 1;
    u8 unkF8_5 : 1;
    u8 cameraFollows : 1; /* the camera follows entries[cameraTarget] */
    u8 savedCameraFollows : 1;
    /* 0xF9 */
    u8 cameraAxes : 2; /* the axes the camera still moves on (camera_update) */
    u8 cameraCentered : 1; /* no dead zone around the bro the camera follows */
    u8 unkF9_3 : 1;
    u8 unkF9_4 : 1;
    u8 unkF9_5 : 1;
    u8 fadedOut : 1; /* the fade before the room is left is over */
    u8 unkF9_7 : 1;
    /* 0xFA */
    u16 linksReported : 4; /* entries that have been told a bro stands on them (mark_link_entry) */
    u16 unkFA_4 : 1;
    u32 cameraTarget : 5; /* entries[] index */
    u16 underwater : 1; /* everything runs at half speed and with half the gravity */
    u16 animSpeed : 5; /* speed of the sprites here: 0x10, underwater 8 */
    /* 0xFC */
    u16 unkFC_0 : 1;
    u16 unkFC_1 : 1;
    u16 unkFC_2 : 1;
    u16 fadeMode : 4; /* object_mode_check */
    u16 unkFC_7 : 4;
    u16 unkFD_3 : 1;
    u16 unkFD_4 : 4;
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
    /* entries[] is sorted by enum FieldObjType: index of the first one of each kind (0: none) and how many */
    u8 charStart;
    u8 charCount;
    u8 boardStart;
    u8 boardCount;
    u8 enemyStart;
    u8 enemyCount;
    u8 barrelStart;
    u8 barrelCount;
    u8 rockStart;
    u8 rockCount;
    u8 screenStart;
    u8 screenCount;
    u8 blockStart;
    u8 blockCount;
    u8 walkerStart; /* characters, boards and enemies together */
    u8 walkerCount;
    u16 half11E;
    /* 0x120: gSys.keyMask and the rest of its word, kept while the room is torn down */
    u16 savedKeyMask : 10;
    u16 savedDpadTurns : 2;
    u16 savedSwapUpDown : 1;
    u16 savedSwapRightLeft : 1;
    u16 unk122;
    u16 room; /* room id (enemy_motion picks per-room edge rules by it: 0x81, 0x83, 0x157, ...) */
    u16 unk126;
    u16 half128;
    u8 phase; /* enum RoomPhase */
    s8 slot;
    /* 0x12C */
    s8 unk12C_0 : 1;
    s8 unk12C_1 : 1;
    s8 menuId : 6; /* the menu to open next, -2: none */
    /* 0x12D */
    u8 unk12D_0 : 1;
    u8 unk12D_1 : 1;
    u8 unk12D_2 : 2;
    u8 unk12D_4 : 1;
    u8 unk12D_5 : 1;
    u8 unk12D_6 : 2;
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
    /* 0x208 */
    u8 maySwitch : 1; /* Start switches the leading bro */
    u32 playerSteers : 1; /* 0: a script has the bros; enemies take it for the index of a bro to go for */
    u32 leader : 1; /* index of the bro that walks in front (subA) */
    u8 unk208_3 : 1;
    u16 together : 1; /* the two walk together; 0: only the leader moves */
    u8 catchUp : 1; /* the second bro is still above the first one and walks on */
    u8 switching : 1; /* apart only while the leader is switched */
    u8 unk208_7 : 1;
    /* 0x209 */
    u8 changingPlaces : 1; /* the bros run to each other's place (swap_sub_pair) */
    u8 iconSwap : 4; /* frame of the A and B icons changing places */
    u8 unk209_5 : 1;
    u8 noCombos : 1; /* actions of both bros are off here */
    u32 unk209_7 : 2;
    /* 0x20A */
    u8 fastMoves : 1; /* the actions run at double speed */
    u8 unk20A_2 : 1;
    u16 unk20A_3 : 1;
    u16 prevUnk20A_3 : 1;
    u8 pendingZone : 2; /* 1, 2: the script of the zone the bro stands in runs once the action is over */
    u16 iconsForce : 2; /* the action icons: 1 stay on the screen, 2 stay away */
    u8 unk20B_1 : 1;
    u8 subBAhead : 1; /* the queue is walked from subB to subA */
    u8 forceQueue : 1; /* queue a point although the bro has not moved */
    u8 unk20B_4 : 1;
    u8 unk20B_5 : 1;
    u8 unk20B_6 : 1;
    u8 inAction : 1; /* the bros are in the middle of an action */
    struct BroSlot slots[2];
    struct Vec2 *queue; /* motion queue, filled by queue_sub_motion */
    s16 speed240;
    s16 iconsX; /* place of the action icons */
    s16 iconsY; /* 0, or up to 0x38 above the screen */
    /* 0x246 */
    u8 unk246_0 : 1;
    u8 orderSwitched : 1; /* in this action the second bro has come in front of the first one */
    u8 pairMove : 3; /* enum PairMove */
    u8 savedDir : 3;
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
    /* 0x26A */
    u16 unk26A_0 : 1;
    u16 unk26A_1 : 1;
    u16 unk26A_2 : 1;
    u16 unk26A_3 : 1;
    u16 unk26A_4 : 2;
    u16 unk26A_6 : 1;
    u16 barrelIndex : 6; /* entry of the barrel a bro is in */
    u16 waterShots : 3; /* how often the bro who drank can still spit */
    u8 pushFrames; /* frames the bros have been held up while the player steers */
    u8 filler26D;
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
    /* 0x291 */
    u8 unk291_0 : 1;
    u8 unk291_1 : 1;
    u8 unk291_2 : 1;
    u8 unk291_3 : 3;
    u8 unk291_6 : 2;
    u16 half292;
    u16 half294;
    u8 filler296[0x2A8 - 0x296];
    /* 0x2A8 */
    u8 unk2A8_0 : 5;
    u8 unk2A8_5 : 1;
    u8 startsBattle : 1;
    u8 unk2A8_7 : 1;
    /* 0x2A9 */
    u8 unk2A9_0 : 1;
    u8 unk2A9_1 : 1;
    u8 unk2A9_2 : 3;
    u8 unk2A9_5 : 1;
    u8 unk2A9_6 : 1;
    u8 unk2A9_7 : 1;
    u16 half2AA;
    u16 saved2AC;
    u8 byte2AE;
    u8 byte2AF;
    u8 byte2B0;
    /* 0x2B1 */
    u8 unk2B1_0 : 2;
    u8 unk2B1_2 : 2;
    u8 unk2B1_4 : 1;
    u8 unk2B1_5 : 3;
    s16 pendingMenu; /* menu to open once the room runs, -2: none */
    u16 half2B4;
    u16 half2B6;
    /* 0x2B8 */
    u8 unk2B8_0 : 1;
    u8 enterDir : 3; /* the direction the bros come in */
    u8 entering : 1; /* they walk in from the edge of the map */
    u8 unk2B8_5 : 1;
    u8 unk2B8_6 : 1;
    u8 unk2B8_7 : 1;
    s8 byte2B9;
    u8 byte2BA;
    u8 byte2BB;
    s32 enterX; /* 0x2BC: where they come in */
    s32 enterY;
    s32 enterZ;
    s32 unk2C8;
    s32 unk2CC;
    s32 zoneOffX; /* the sub's offset inside zone e4 */
    s32 zoneOffY;
    /* 0x2D8: the bro who was left behind in another room */
    u8 leftBro : 5; /* 0x1F: none */
    u16 leftBroDir : 3;
    u8 filler2D9;
    u16 leftBroRoom;
    s32 leftBroX;
    s32 leftBroY;
    s32 leftBroZ;
    s32 leftBroZOffset;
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

/* A byte of the room, for code that handles several of its bit fields at once */
#define ROOM_BYTE(room, offset) (((u8 *)(room))[offset])

/* The leader field as a condition (entries[0] is Mario, entries[1] Luigi) */
#define ROOM_LUIGI_LEADS(room) (ROOM_BYTE(room, 0x208) & 4)

#endif // GUARD_STRUCT_ROOM_H
