#ifndef GUARD_STRUCT_FIELD_OBJ_H
#define GUARD_STRUCT_FIELD_OBJ_H

#include "global.h"
#include "struct/bro_slot.h"
#include "struct/enemy_fn.h"
#include "struct/script_thread.h"

struct FieldObj;
struct Record;
struct Sprite;

/* FieldObjFlagBits.type */
enum FieldObjType
{
    FIELD_OBJ_BRO,
    FIELD_OBJ_TYPE_1,
    FIELD_OBJ_TYPE_2,
    FIELD_OBJ_ENEMY,
    FIELD_OBJ_TYPE_4,
    FIELD_OBJ_TYPE_5,
    FIELD_OBJ_TYPE_6,
    FIELD_OBJ_BLOCK
};

/* Facing, and what the object touched this frame. Sides are bit masks: 1 front, 2, 4, 8. */
struct FieldObjTouchBits
{
    u8 dir : 3; /* facing direction 0-7, 45 degrees each */
    u8 objSides : 4; /* the sides another object is touched on */
    u16 objContact : 2; /* 0 beside it, 1 below it, 2 on top of it */
    u8 touched : 1;
    u8 touchedObj : 1;
    u8 tileSides : 4; /* the sides a blocking map cell was hit on */
    u8 unk25_7 : 1;
    u8 unk26_0 : 1;
    u8 onUpperFloor : 1; /* stands on the cell's upper floor */
    u8 slopeDir : 2;
    u32 layers : 2; /* the cell's collision layers */
    u8 unk26_6 : 2;
};

union FieldObjTouch
{
    struct
    {
        u8 b24;
        u8 b25;
        u8 b26;
        u8 b27;
    } bytes;
    struct FieldObjTouchBits bits;
};

/* The part of the object that is also kept from the frame before (obj_refresh_dirty copies it). */
struct FieldObjPose
{
    s8 touchedIndex;
    s8 standingOn;
    u8 heading;
    u8 pitch;
    s16 action;
    s16 screenX;
    s16 screenY;
    s16 screenZ;
    s32 posX;
    s32 posY;
    s32 posZ;
    s32 zOffset;
    s32 depth;
    u32 *tile;
    union FieldObjTouch touch;
};

/* What an enemy is told about its area and its moves (loaded from its record); the four entries
 * of an array belong to the four moods in FieldObjAi.index. */
struct FieldObjWander
{
    u16 speed[4]; /* move speeds to pick from (FieldObjAi.index is the pick) */
    u16 animSpeed[4]; /* sprite speeds going with each speed */
    u16 jumpSpeed[4];
    u16 jumpGravity[4];
    u16 hopHeight[4]; /* pixels */
    u16 wait[4]; /* frames to wait after a move, picked at random; 0: no wait */
    s16 length[2]; /* move lengths to pick from, pixels */
    u16 linkIndex;
    u8 edgeMargin; /* bit 0: keep a whole move length clear of the area's edges */
    u8 unk37;
    s16 areaTop; /* the area it stays in, pixels */
    s16 areaBottom;
    s16 areaLeft;
    s16 areaRight;
    s8 unk40;
    s8 unk41;
};

/* A list of points to visit. */
struct FieldObjPath
{
    u8 filler0[0x30];
    u8 flags;
    u8 count;
    u16 x[16];
    u16 y[16];
    u8 filler72[0x92 - 0x72];
    u8 unk92;
    u8 unk93;
};

union FieldObjAiParams
{
    struct FieldObjWander wander;
    struct FieldObjPath path;
    s16 values[0x98 / 2];
};

/* What drives the object: its script thread and, for enemies, their behaviour. */
struct FieldObjAi
{
    struct ScriptThread thread;
    union FieldObjAiParams params;
    EnemyFn state; /* runs each frame */
    EnemyFn nextState; /* the state to go on to when this one is done */
    EnemyFn handler[2]; /* the state's step functions */
    EnemyFn prep; /* a wander set-up step */
    EnemyFn nextHandler; /* the step to go on to once waitTimer is over */
    void *rec; /* the parameters of its behaviour in the ROM (their layout depends on it) */
    void *sensor; /* more of them: often the box a bro has to be in to be noticed */
    s16 vecX; /* point of a move back, pixels */
    s16 vecY;
    s16 floorHeight; /* pixels */
    s16 hopHeight; /* pixels */
    s32 zSpan; /* length of the current move (24.8); jumps: z distance */
    u16 moveFromX; /* position when the last move started, pixels */
    u16 moveFromY;
    u16 moveFromZ;
    u8 filler172[2];
    s32 moveFrames; /* the frames a move takes; step moves: its length */
    u16 index; /* which of the four speeds, waits, ... it uses now */
    u16 waitTimer; /* counts down, then nextHandler takes over */
    u16 timer;

    union
    {
        u8 byte;

        struct
        {
            u8 b0 : 1;
            u8 b1 : 1;
            u8 b2 : 1;
            u8 b3 : 1;
            u8 b4 : 1;
            u8 b5 : 1;
            u8 b6 : 1;
            u8 b7 : 1;
        } __attribute__((packed)) bits;
    } __attribute__((packed)) flags;
};

/* FieldObj.flags */
struct FieldObjFlagBits
{
    /* 0x20C */
    u8 active : 1; /* takes part in contacts, moves and tile checks */
    u8 contactKind : 3; /* the action it offers a bro who touches it */
    u8 unk20C_4 : 1;
    u8 solidToBros : 1; /* stops a bro who walks into it */
    u8 stoppedByBros : 1;
    u8 touchable : 1; /* a bro notices touching it (obj_push_out) */
    /* 0x20D */
    u8 stoppedByObjs : 1;
    u8 solidToObjs : 1;
    u8 unk20D_2 : 1;
    u8 stoppedByTiles : 1; /* map cells block it (obj_step_toward_goal) */
    u8 autoPriority : 1; /* the sprite priority follows the map cell (obj_update_cell_levels) */
    u8 airborne : 1; /* keeps its height when the floor below it changes */
    u8 unk20D_6 : 1;
    u32 priority : 3; /* sprite priority when fixedPriority is set */
    /* 0x20E */
    u8 unk20E_2 : 1;
    u8 type : 3; /* enum FieldObjType */
    u8 ownEntry : 1; /* has a sprite entry of its own (obj_request_entry) */
    u8 unk20E_7 : 1;
    /* 0x20F */
    u8 unk20F_0 : 1;
    u8 visible : 1; /* its sprite is in the draw list */
    u8 fixedPriority : 1;
    u8 unk20F_3 : 5;
    /* 0x210 */
    u8 climbsInAir : 1; /* treated as if on the ground while airborne */
    u8 unk210_1 : 1;
    u8 passesLedges : 1;
    u8 unk210_3 : 1;
    u8 savedSolidToBros : 1; /* solidToBros as defined */
    u8 unk210_5 : 1;
    u8 usesUpperFloor : 1; /* sees the upper floor of cells that have one */
    u8 unk210_7 : 1;
    /* 0x211 */
    u8 unk211_0 : 1;
    u8 unk211_1 : 7;
    /* 0x212 */
    u8 unk212_0 : 5;
    u8 shapeLoaded : 1; /* obj_load_part_shape has run */
    u8 unk212_6 : 1;
    u16 blinkMode : 2; /* sequence of visible/hidden times: 0 none, 1 backward, 2 forward */
    /* 0x213 */
    u8 changed : 4; /* what differs from the frame before: 1, 2, 4, 8 */
    u8 rising : 1;
    u8 blinkEnd : 2;
    /* 0x214 */
    u8 state : 3; /* what the sprite shows (obj_set_state) */
    u8 prevState : 3;
    u8 stateChanged : 1;
    u8 idOverridden : 1; /* nextSpriteKind holds the id to restore */
    /* 0x215 */
    u8 prevIdOverridden : 1; /* prevSpriteKind holds the id to restore */
    u8 hasAnim0 : 1;
    u8 hasAnim1 : 1;
    u8 flipAnim0 : 1;
    u8 flipAnim1 : 1;
    u32 depthLayer : 4; /* above the y position in the draw order, 0-15 */
    /* 0x216 */
    u32 unk216_1 : 1;
    u8 dirMode : 2; /* how many directions the sprite is drawn in */
    u8 allDirsDrawn : 1; /* no mirrored directions */
    u8 disabled : 1; /* no moves, no contacts */
    u8 entryAllocated : 1;
    u8 unk216_7 : 1;
    /* 0x217 */
    u8 updateLevels : 1; /* look at the map cell even when not moving */
    u8 unk217_1 : 7;
};

/* The first word of FieldObj.flags again, for code that treats it as one word (object_defs) */
struct FieldObjFlagWord
{
    u32 active : 1;
    u32 contactKind : 3;
    u32 unk20C_4 : 1;
    u32 solidToBros : 1;
    u32 stoppedByBros : 1;
    u32 touchable : 1;
    u32 stoppedByObjs : 1;
    u32 solidToObjs : 1;
    u32 unk20D_2 : 1;
    u32 stoppedByTiles : 1;
    u32 autoPriority : 1;
    u32 airborne : 1;
    u32 unk20D_6 : 1;
    u32 priority : 3;
    u32 unk20E_2 : 1;
    u32 type : 3;
    u32 ownEntry : 1;
    u32 unk20E_7 : 1;
    u32 unk20F_0 : 1;
    u32 visible : 1;
    u32 fixedPriority : 1;
    u32 unk20F_3 : 5;
};

union FieldObjFlags
{
    struct
    {
        u8 b20C;
        u8 b20D;
        u8 b20E;
        u8 b20F;
        u8 b210;
        u8 b211;
        u8 b212;
        u8 b213;
        u8 b214;
        u8 b215;
        u8 b216;
        u8 b217;
    } bytes;
    struct FieldObjFlagBits bits;
    struct FieldObjFlagWord word;
};

struct SpriteSaveBits
{
    u8 valid : 1;
    u8 flip : 1; /* Sprite 0x11 bit 6 */
    u8 prio0 : 2; /* 0x1F bits 0-1 */
    u8 prio1 : 2; /* 0x1F bits 2-3 */
    u8 bits12 : 2; /* 0x12 bits 1-2 */
    u8 bit12_3 : 1;
    u8 bit12_4 : 1;
    u8 rest1 : 6;
} __attribute__((packed));

/* State of a sprite, kept while the sprite is gone. */
struct SpriteSave
{
    union
    {
        u8 bytes[2];
        struct SpriteSaveBits bits;
    } __attribute__((packed)) flags;

    u8 filler2;
    u8 anim;
    u8 frame;
    u8 filler5;
    u16 unk2A; /* the Sprite field at that offset */
    u16 unk2C;
    u16 unk04;
    u16 unk06;
};

/* FieldObj.move: how each axis moves */
struct FieldObjMoveBits
{
    /* 0x2B5 */
    u8 mode : 3; /* 0: not moving to moveDest */
    u8 hold : 1;
    u8 axisA : 2; /* how the tweens A-E run (field/obj_move.c) */
    u8 axisB : 2;
    /* 0x2B6 */
    u8 axisC : 2;
    u8 axisD : 2;
    u8 axisE : 2;
    u8 unk2B6_6 : 1;
    u8 unk2B6_7 : 1;
    /* 0x2B7 */
    u8 lock : 3;
    u8 unk2B7_3 : 5;
} __attribute__((packed));

union FieldObjMove
{
    struct
    {
        u8 b2B5;
        u8 b2B6;
        u8 b2B7;
    } __attribute__((packed)) bytes;
    struct FieldObjMoveBits bits;
} __attribute__((packed));

/* FieldObjBro.contact */
union FieldObjBroContact
{
    u8 byte;

    struct
    {
        s8 index : 7; /* entry of the object touched, -1: none */
        u8 child : 1; /* its child (FieldObjEnemy.body) is meant */
    } __attribute__((packed)) bits;
} __attribute__((packed));

/* FieldObjBro.touch */
struct FieldObjBroTouchBits
{
    /* 0x350 */
    u8 sides : 4; /* sides the contact is on */
    u8 kind : 2; /* 0 beside, 1 below, 2 on top of it */
    u8 unk350_6 : 1;
    u8 unk350_7 : 1;
    /* 0x351 */
    u8 prevSides : 4;
    u8 prevKind : 2;
    u8 unk351_6 : 1;
    u8 unk351_7 : 1;
    /* 0x352 */
    u8 unk352_0 : 1;
    u8 unk352_1 : 1;
    u8 unk352_2 : 4;
    u8 unk352_6 : 1;
    u8 unk352_7 : 1;
    /* 0x353 */
    u8 unk353_0 : 1;
    u8 unk353_1 : 1;
    u8 unk353_2 : 1;
    u8 unk353_3 : 1;
    u8 slowdown : 2; /* walks at moveSpeed >> slowdown */
    u8 unk353_6 : 1;
    u8 unk353_7 : 1;
};

union FieldObjBroTouch
{
    struct
    {
        u8 b350;
        u8 b351;
        u8 b352;
        u8 b353;
    } bytes;
    struct FieldObjBroTouchBits bits;
};

/* FieldObjBro.flags */
struct FieldObjBroFlagBits
{
    /* 0x358 */
    u8 unk358_0 : 3;
    u8 unk358_3 : 1;
    u16 unk358_4 : 8;
    /* 0x359 */
    u8 unk359_4 : 1;
    u8 statusIndex : 3;
    /* 0x35A */
    u8 unk35A_0 : 1;
    u32 onTileCorners : 1; /* obj_tile_corners_check */
    u8 unk35A_2 : 1;
    u8 unk35A_3 : 5;
    /* 0x35B */
    u8 unk35B_0 : 3;
    u8 unk35B_3 : 1;
    u8 unk35B_4 : 1;
    u8 unk35B_5 : 1;
    u8 unk35B_6 : 1;
    u8 unk35B_7 : 1;
};

union FieldObjBroFlags
{
    struct
    {
        u8 b358;
        u8 b359;
        u8 b35A;
        u8 b35B;
    } bytes;
    struct FieldObjBroFlagBits bits;
};

/* What only the two bros have (FIELD_OBJ_BRO). The prev fields are the frame before's
 * (obj_store_attrs). */
struct FieldObjBro
{
    union FieldObjBroContact contact; /* 0x33C */
    union FieldObjBroContact prevContact;
    s8 blockIndex; /* 0x33E: entry of the block hit, -1: none */
    s8 prevBlockIndex;
    u8 contactKind; /* 0x340: contactKind of the object touched */
    u8 prevContactKind;
    s8 unk342;
    s8 prevUnk342;
    s8 pose; /* 0x344: which special animation he shows, 0: none */
    s8 prevPose;
    u8 zoneWidth; /* 0x346: pixels around him checked for blocking cells (find_zone_offset) */
    u8 zoneHeight;
    s32 slideX; /* 0x348: where the bro slid from a slanted cell */
    s32 slideY;
    union FieldObjBroTouch touch; /* 0x350 */
    s8 prevLinkIndex;
    s8 counter; /* 0x355 */
    u16 savedSpriteKind; /* 0x356 */
    union FieldObjBroFlags flags; /* 0x358 */
    s32 maxZ; /* 0x35C: he does not rise above it */
    u8 filler24[0x362 - 0x360];
    s16 prevSpeedX; /* 0x362 */
    s16 prevSpeedY;
    u8 filler2A[2];
    struct BroSlot *slot; /* 0x368 */
    struct Sprite *attached; /* 0x36C: a second sprite drawn with him */
    u16 attachedKind;
    s8 attachedX; /* its position relative to his */
    s8 attachedY;
    s8 attachedDepth;
    u8 filler39[0x378 - 0x375];
    struct SpriteSave attachedSave; /* 0x378 */
    struct FieldObj *partner; /* 0x388 */
};

/* FieldObjEnemy.flags */
struct FieldObjEnemyFlagBits
{
    /* 0x33C */
    u8 unk33C_0 : 1;
    u8 linkMode : 2; /* 1, 2: its body is active in its place */
    u8 stateSaved : 1; /* savedState holds the state from before the spin */
    u8 savedState : 3;
    u8 statePending : 1;
    /* 0x33D */
    u8 pendingState : 3; /* the state to take when linkMode ends */
    u8 unk33D_3 : 1;
    u8 unk33D_4 : 4;
    /* 0x33E */
    u8 spinStep : 2; /* step of the spin-and-recover sequence (obj_update_mode), 0: none */
    u8 savedAirborne : 1; /* airborne from before the spin */
    u8 unk33E_3 : 1;
    u8 unk33E_4 : 1;
    u8 unk33E_5 : 3;
} __attribute__((packed));

union FieldObjEnemyFlags
{
    struct
    {
        u8 b33C;
        u8 b33D;
        u8 b33E;
    } __attribute__((packed)) bytes;
    struct FieldObjEnemyFlagBits bits;
} __attribute__((packed));

/* What only enemies have (FIELD_OBJ_ENEMY). */
struct FieldObjEnemy
{
    union FieldObjEnemyFlags flags; /* 0x33C */
    u8 savedHeading; /* 0x33F: from before the spin */
    u8 spinTimer; /* 0x340 */
    u8 filler5[3];
    struct FieldObj *body; /* 0x344: the second object it is made of */
};

/* What only blocks have (FIELD_OBJ_BLOCK). */
struct FieldObjBlock
{
    u8 flags;
    u8 unk33D;
    u16 mask; /* 0x33E */
    s16 timer; /* 0x340 */
    u16 timerB;
    s16 unk344;
    u8 fillerA[2];
    u32 unk348;
    u32 unk34C;
};

union FieldObjDefWord1
{
    u32 word;

    struct
    {
        u32 lo10 : 10;
        u32 flagId : 12; /* event flag that keeps it away, counted from 0x960 or 0x1160 (blocks) */
        u32 hi10 : 10;
    } bits;
};

/* An object on the map: a bro, enemy, person, item or block. Positions are 24.8 fixed point pixels,
 * 0x1000 is one map cell. The game allocates 0x33C bytes, plus the part of u its type has. */
struct FieldObj
{
    s8 touchedIndex; /* entry of the first object touched this frame, -1: none */
    s8 standingOn; /* entry of the object it rides on, -1: none */
    u8 heading; /* 0-0xFF, facing direction * 32 */
    u8 pitch;
    u16 action; /* 0 standing, 1 walking, 2 rising, 3 falling; the bros have about 0x90 more */
    s16 screenX; /* screen position in pixels, without zOffset */
    s16 screenY;
    s16 screenZ; /* zOffset in pixels */
    s32 posX;
    s32 posY;
    s32 posZ; /* height of the ground below it */
    s32 zOffset; /* height above posZ: jumps, hovering */
    s32 depth; /* 0x1C: order among linked objects */
    u32 *tile; /* the map cell it stands on */
    union FieldObjTouch touch; /* 0x24 */
    struct FieldObjPose prev; /* 0x28: the frame before; its last word holds the sprite position */
    u16 prevSpriteX; /* 0x50 */
    u16 prevSpriteY;
    u8 index; /* its place in Room.entries */
    u8 defaultRecord; /* 0x55 */
    u8 filler56[2];
    struct FieldObjAi ai; /* 0x58 */
    u8 unk1D8; /* bit 0: a party member is in reach, bit 1: seek along an axis, bit 2: z step running */
    u8 unk1D9;
    u8 filler1DA[2];
    s32 homeX; /* 0x1DC */
    s32 homeY;
    s32 homeZ;
    s32 homeZOffset;
    s32 pivotVec[3]; /* 0x1EC: from the pivot to the start of a swinging move */
    u8 filler1F8[0x20C - 0x1F8];
    union FieldObjFlags flags; /* 0x20C */
    u16 spriteKind; /* 0x218: what sprite table entry it shows */
    u16 nextSpriteKind;
    u16 prevSpriteKind;
    u16 spriteExtra;
    u8 slotAnim[2]; /* 0x220: sprite animation saved per slot (obj_sync_sub_slot) */
    u8 spriteKindIndex; /* index into spriteKinds, 0xFF: sprite 0x8006 */
    u8 spriteExtraIndex; /* index into spriteExtras */
    u8 *hitTile; /* the map cell obj_step_toward_goal was last stopped by */
    u32 defWord0; /* two words of its definition (object_defs) */
    union FieldObjDefWord1 defWord1;
    s32 cellX; /* 0x230: the position its map cell is read at, -1: posX */
    s32 cellY;
    s8 linkIndex; /* 0x238: entry of the object it is linked to, -1: none */
    u8 animSpeed;
    s8 spriteOfsX; /* pixels added to the sprite's position */
    s8 spriteOfsY;
    u8 iconPriority; /* 0x23C: OAM priority of the overhead icon */
    u8 icon; /* overhead icon: 0 none, else gOamEntryTemplateTable index + 1 */
    s16 moveSpeed; /* 0x23E: walking speed; the air speed while jumping */
    u16 savedMoveSpeed; /* moveSpeed before the jump, restored on landing */
    s16 speedX;
    s16 speedY;
    u8 filler246[2];
    s32 gravity; /* 0x248: taken off speedZ each frame of a jump */
    s32 jumpStartZ; /* posZ + zOffset when the jump started */
    s32 jumpStartOffset; /* zOffset when the jump started */
    s32 jumpSpeed; /* speedZ the jump started with */
    s32 speedZ; /* 0x258: added to zOffset each frame */
    s32 jumpFrame; /* frames since the jump started, -1 = not jumping */
    s16 walkSpeed; /* 0x260: defaults of moveSpeed for walking and jumping */
    u16 airSpeed;
    s16 defaultJumpSpeed;
    s16 defaultGravity;
    u16 savedGravity; /* defaultGravity to restore (obj_set_limit) */
    u8 filler26A[2];
    u16 entrySprite; /* 0x26C: sprite key of entry, 0xFFFF while the entry is free */
    u8 entry; /* sprite entry from sprite_alloc (see obj_alloc_entry), 0xFF = none */
    u8 filler26F;
    s16 boxOfsY; /* 0x270: collision box with other objects: y offset from posY, sizes */
    u16 boxWidth;
    u16 boxHeight;
    u16 boxDepth;
    u16 tileBoxWidth; /* 0x278: collision box with the map */
    u16 tileBoxHeight;
    u16 tileBoxDepth;
    u16 floorBoxWidth; /* the same, a little smaller for bros; used for the floor probes */
    u16 floorBoxDepth;
    u8 spriteWidth; /* 0x282: pixels */
    u8 spriteHeight;
    s32 boxX; /* 0x284: left, front and lower edge of the collision box */
    s32 boxY;
    s32 boxZ;
    void *map; /* 0x290: the map its cells are read from (tile_ptr_at) */
    struct Sprite *sprite;
    struct SpriteSave spriteSave; /* 0x298 */
    const u16 *spriteKinds; /* 0x2A8 */
    const u16 *spriteExtras;
    u8 *blinkPtr; /* 0x2B0: next {hidden, visible} frames of the blink sequence */
    u8 blinkTimer;
    union FieldObjMove move; /* 0x2B5 */
    u8 flags2B8;
    u8 filler2B9[3];
    s32 moveStartX; /* 0x2BC */
    s32 moveStartY;
    s32 moveStartZ;
    s32 moveStartOffset;
    s32 moveDestX; /* 0x2CC */
    s32 moveDestY;
    s32 moveDestZ;
    s16 moveStepX; /* 0x2D8 */
    s16 moveStepY;
    s16 moveStepZ;
    u16 moveTime; /* frames run and to run */
    u16 moveDuration;
    u8 filler2E2[2];
    s32 pivotX; /* 0x2E4: a swinging move turns around it */
    s32 pivotY;
    s32 pivotZ;
    s32 arcAngle; /* 0x2F0: how far to swing, 8.8 angle units */
    s32 arcPos; /* how far it has swung */
    s16 arcStep;
    u16 axisACur; /* 0x2FA */
    u16 axisBCur;
    u16 axisCCur;
    u16 axisDCur;
    u16 axisATarget;
    u16 axisBTarget;
    u16 axisCTarget;
    u16 axisDTarget;
    u16 axisAStep; /* 0x30A */
    u16 axisBStep;
    u16 axisCStep;
    u16 axisDStep;
    u16 axisACount;
    u16 axisBCount;
    u16 axisCCount;
    u16 axisDCount;
    u16 axisASpeed;
    u16 axisBSpeed;
    u16 axisCSpeed;
    u16 axisDSpeed;
    s16 axisEBase; /* 0x322: the sprite's rotation when the tween started */
    s16 axisEStep; /* step per frame */
    u8 filler326[2];
    s32 axisETarget; /* 0x328: target offset from the base, 8.8 */
    s32 axisEOffset;
    u16 axisECount; /* frames run */
    u16 axisESpeed; /* frames to take */
    void *spriteTable; /* 0x334: holds the sprite entry states */
    struct FieldObjClass *klass;

    union
    {
        struct FieldObjBro bro;
        struct FieldObjEnemy enemy;
        struct FieldObjBlock block;
    } u; /* 0x33C */
};

#endif // GUARD_STRUCT_FIELD_OBJ_H
