#ifndef GUARD_STRUCT_FIELD_OBJ_H
#define GUARD_STRUCT_FIELD_OBJ_H

#include "global.h"
#include "struct/bro_action.h"
#include "struct/bro_button.h"
#include "struct/dir.h"
#include "struct/map_units.h"
#include "struct/script.h"

struct BlockDef;
class EnemyBody;
struct MapTile;
struct RoomExit;
struct RoomZone;
struct RoomZoneTable;

class FieldMap;

class FieldObj;
class Enemy;
struct OamNode;
class PaletteFader;
class Room;
struct EnemySteps;
struct Sprite;

enum BlinkMode /* FieldObj.blinkMode */
{
    BLINK_OFF,
    BLINK_SLOWER, /* backwards through the times; the object is there at the end */
    BLINK_FASTER, /* and is gone at the end */
};

/* The moves (FieldObj.moveMode while one runs), and with it what speedOrFrames of the functions that start
 * them means: the speed, in 8.8 pixels a frame, or the time in frames */
enum MoveKind
{
    MOVE_NONE,
    MOVE_BY_SPEED,
    MOVE_BY_FRAMES,
    SWING_BY_SPEED,
    SWING_BY_FRAMES,
    SWING_BY_ANGLE /* the angle for each frame, 0x10000 for a full turn */
};

/* FieldObj.state: how the sprite follows the movement (FieldObj::set_state, FieldObj::refresh_motion). From
 * OBJ_STATE_TURN_WALK on the object also turns to where it is heading. */
enum ObjState
{
    OBJ_STATE_STILL, /* the first picture of the animation */
    OBJ_STATE_PLAY,  /* the animation runs */
    OBJ_STATE_WALK,  /* it runs only while the object moves */
    OBJ_STATE_TURN_WALK,
    OBJ_STATE_TURN_PLAY,
    OBJ_STATE_TURN_STILL
};

/* FieldObj.moved: the coordinates that differ from the frame before */
enum ObjMoved
{
    OBJ_MOVED_X = 1,
    OBJ_MOVED_Y = 2,
    OBJ_MOVED_Z = 4,
    OBJ_MOVED_OFFSET = 8, /* zOffset */
    OBJ_MOVED_XY = OBJ_MOVED_X | OBJ_MOVED_Y,
    OBJ_MOVED_UP_DOWN = OBJ_MOVED_Z | OBJ_MOVED_OFFSET
};

/* FieldObj.depthLayer: a lower one is in front */
#define DEPTH_LAYER_USUAL 14
#define DEPTH_LAYER_BACK  15

/* FieldObj.slopeDir: the slope it stands on */
enum SlopeDir
{
    SLOPE_NONE,
    SLOPE_RISES_RIGHT,
    SLOPE_RISES_LEFT,
    SLOPE_RISES_BACK
};

enum ObjContact /* FieldObj.objContact, Bro.contact */
{
    OBJ_ABOVE = 1,
    OBJ_BELOW = 2, /* it stands on it */
};

/* FieldObj.shadowKind */
#define SHADOW_NONE        0u
#define SHADOW_SMALL       1u
#define SHADOW_LARGE       2u
#define SHADOW_SMALL_FIXED 3u /* the same at every height */
#define SHADOW_LARGE_FIXED 4u

enum TileContact /* FieldObj.tileContact */
{
    TILE_ABOVE = 1, /* blocked by a cell above it */
    TILE_BELOW = 2, /* stands on the ground */
};

enum MoveLock /* FieldObj.moveLock */
{
    MOVE_LOCK_X = 1,
    MOVE_LOCK_Y = 2,
    MOVE_LOCK_Z = 4
};

enum FieldObjType
{
    FIELD_OBJ_BRO,
    FIELD_OBJ_CHAR,  /* the people of the map */
    FIELD_OBJ_BOARD, /* signs and other things with a text */
    FIELD_OBJ_ENEMY,
    FIELD_OBJ_BARREL,
    FIELD_OBJ_ROCK,   /* the hammer breaks it */
    FIELD_OBJ_SCREEN, /* its position is one on the screen, not on the map */
    FIELD_OBJ_BLOCK
};

/* What a rock or a barrel plays when it is hit (0: it stands there) */
#define ANIM_BREAKS 1

/* When a character or sign starts its script while a bro touches it (FieldObj.trigger) */
enum ObjTrigger
{
    TRIGGER_TOUCH,    /* when he begins to touch it, or a tool of his hits it */
    TRIGGER_TOUCHING, /* in every frame */
    TRIGGER_TALK,     /* when he presses the button, which now talks */
    TRIGGER_LOOK,     /* the same for looking */
    TRIGGER_DOING     /* when he begins to touch it, or begins to do something else there */
};

/* The sides of an object (FieldObj.objSides, tileSides) */
enum ObjSides
{
    OBJ_SIDE_NONE,
    OBJ_SIDE_UP = 1,
    OBJ_SIDE_RIGHT = 2,
    OBJ_SIDE_DOWN = 4,
    OBJ_SIDE_LEFT = 8,
    OBJ_SIDES_X = OBJ_SIDE_RIGHT | OBJ_SIDE_LEFT,
    OBJ_SIDES_Y = OBJ_SIDE_UP | OBJ_SIDE_DOWN
};

/* The part of the object that is also kept from the frame before (FieldObj::store_previous copies it). */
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

    u32 dir          : 3; /* facing direction 0-7, 45 degrees each */
    u32 objSides     : 4; /* the sides another object is touched on */
    u32 objContact   : 2; /* 1: that object is above it, 2: it stands on it */
    u32 touchedBro   : 1;
    u32 touchedObj   : 1; /* touched an object that is no bro */
    u32 tileSides    : 4; /* the sides a blocking map cell was hit on */
    u32 tileContact  : 2;
    u32 onUpperFloor : 1; /* stands on the cell's upper floor */
    u32 slopeDir     : 2;
    u32 layers       : 2; /* the cell's collision layers */
    u32              : 2;
};

/* What an enemy is told about its area and its moves (loaded from its record); the four entries
 * of an array belong to the four moods in FieldObjAi.index. */
struct FieldObjWander
{
    s16 speed[4];     /* move speeds to pick from (FieldObjAi.index is the pick) */
    u16 animSpeed[4]; /* sprite speeds going with each speed */
    u16 jumpSpeed[4];
    s16 jumpGravity[4];
    u16 hopHeight[4]; /* pixels */
    u16 wait[4];      /* frames to wait after a move, picked at random; 0: no wait */

    s16 length[2]; /* move lengths to pick from, pixels */
    u16 linkIndex;
    u8 edgeMargin;    /* bit 0: keep a whole move length clear of the area's edges */
    u8 waitState : 3; /* the state it takes while it waits (FieldObj::set_state) */
    u8           : 5;

    s16 areaTop; /* the area it stays in, pixels */
    s16 areaBottom;
    s16 areaLeft;
    s16 areaRight;
    s8 stepChance[2]; /* percent: how often it steps toward its goal along x, else y */
};

/* An enemy that circles around a point, or holds a pose for a while. */
struct FieldObjOrbit
{
    u8 filler0[0x36];     /* FieldObjWander's speeds, waits and lengths, which these enemies use too */
    u16 holdTimes[4];     /* frames, picked at random */
    s16 radii[4];         /* pixels, picked at random */
    s16 sectorWeights[8]; /* how often each eighth of the circle is picked */
};

/* An enemy that comes up next to a bro and strikes; picks one of each group at random. */
struct FieldObjSeek
{
    s16 speed[4];
    s16 homeSpeed[4]; /* of its way back */
    s16 waitAnimSpeed[4];
    s16 moveAnimSpeed[4];
    s16 unused20[2];
    s16 homeAnimSpeed[2];
    s16 strikeAnimSpeed[4];
};

/* What an enemy throws at a bro; picks one of each group at random. */
struct FieldObjShot
{
    u16 speed[4]; /* of a shot that flies straight on */
    u16 unused8[8];
    u16 fallSpeed[4];    /* how fast the other shots start to fall */
    u16 fallingSpeed[4]; /* and how fast they fly while they do */
};

enum PathMode /* what an enemy does at the last point of its path */
{
    PATH_WRAPS, /* goes on with the first */
    PATH_TURNS,
    PATH_ENDS,
};

/* A list of points to visit. */
struct FieldObjPath
{
    u8 filler0[0x30]; /* FieldObjWander's speeds and waits, which these enemies use too */
    u8 mode     : 2;
    u8 random   : 1; /* goes to the next or the previous point at random */
    u8 backward : 1;
    u8          : 4;

    s8 count;
    s16 x[16];
    s16 y[16];
    s16 z[16];
    s8 cur; /* point it is at */
    s8 next;
    u8 filler94[4]; /* unknown; part of the size of FieldObjAiParams */
};

union FieldObjAiParams
{
    FieldObjWander wander;
    FieldObjPath path;
    FieldObjOrbit orbit;
    FieldObjSeek seek;
    FieldObjShot shot;
};

/* A move on a circle around a pivot */
struct Swing
{
    s32 arm[3];   /* from the pivot to the start */
    s32 axis[3];  /* 24.8 */
    u16 scale[3]; /* 1.0 = 0x10000; flattens the circle */
};

/* What an enemy does is a state machine in two layers: the state runs every frame and calls the current step
 * (a move, a wait, ...); the steps choose which one follows. */
typedef void (*EnemyState)(Room *room, Enemy *enemy);
typedef void (*EnemyStep)(Room *room, Enemy *enemy, EnemySteps *steps);

struct EnemySteps
{
    EnemyStep now;       /* the one that runs */
    EnemyStep next;      /* the one after a move */
    EnemyStep extra;     /* after a rush; for some enemies one that runs beside `now` */
    EnemyStep afterWait; /* the one once waitTimer is over (enemy_wait) */
};

/* FieldObjAi.tables */
enum AiTable
{
    AI_PARAMS, /* the parameters of the behavior (their layout depends on it) */
    AI_SENSOR  /* more of them: often the box a bro has to be in to be noticed */
};

/* What drives the object: its script thread and, for enemies, their behavior. */
struct FieldObjAi
{
    ScriptThread thread;
    FieldObjAiParams params;
    EnemyState state;
    EnemyState nextState; /* the state to go on to when this one is done */
    EnemySteps steps;
    void *tables[2]; /* the tables of its behavior in the ROM (enum AiTable) */

    s16 vecX; /* point of a move back, pixels */
    s16 vecY;
    s16 floorHeight; /* pixels */
    s16 hopHeight;   /* pixels */
    s32 moveLength;  /* of the current move (24.8); leaps: how high; hops: how far */

    u16 moveFromX; /* position when the last move started, pixels */
    u16 moveFromY;
    u16 moveFromZ;

    s32 moveFrames; /* the frames a move takes; step moves: its length */
    u16 index;      /* which of the four speeds, waits, ... it uses now */
    u16 waitTimer;  /* counts down to the next step of a move */
    u16 timer;

    /* 0x1D6: bits 2 to 5 mean something else for each enemy, see the macros in their files */
    u8 ready : 1; /* between two moves: the state may go on */
    u8 busy  : 1; /* in the middle of a move */
    u8 bit2  : 1;
    u8 bit3  : 1;
    u8 bit4  : 1;
    u8 bit5  : 1;
    u8 filler1D7[1]; /* unknown */

    /* 0x1D8 */
    bool broInReach : 1;
    bool chasesBro  : 1;
    bool movesInZ   : 1;
    s32 homeX; /* 0x1DC */
    s32 homeY;
    s32 homeZ;
    s32 homeZOffset;
    Swing swing; /* 0x1EC */
};

/* The flags of a dash (FieldObjAi). enemy_start_dash clears them; with both set, cond_obj_not_stuck and a
 * Spiny count the dash as stuck, though no code sets them while it runs. */
#define DASH_BLOCKED_X(ai) ((ai)->bit2)
#define DASH_BLOCKED_Y(ai) ((ai)->bit3)

/* State of a sprite, kept while the sprite is gone. */
struct SpriteSave
{
    u16 valid    : 1;
    u16 flipX    : 1;
    u16 prio0    : 2;
    u16 prio1    : 2;
    u8 mode      : 2;
    u16 animDone : 1;
    u16 hold     : 1;
    u16 unused1  : 6;

    u8 filler2; /* unknown; only the stray read in enemy_check_move uses it */
    u8 anim;
    u8 frame;
    u16 frameTime;
    u16 animTime;
    u16 scaleX;
    u16 scaleY;
};

/* Bro.contactTool: what of a bro touches something; the last ones are also WaterShot.kind */
enum ContactTool
{
    TOOL_NONE = -1, /* the bro himself */
    TOOL_HAMMER,
    TOOL_HAND,
    TOOL_SPRAY,    /* water: the stream that comes out while Luigi presses */
    TOOL_SPIT,     /* a gush for each blow of the hammer */
    TOOL_SPIT_ALL, /* what is left, right in front of the bro */
};

/* What an enemy does after the battle it started, 0: no battle has been */
enum EnemyAfterBattle
{
    ENEMY_DEFEATED = 1,    /* blinks and is gone */
    ENEMY_ESCAPED_FROM = 2 /* the bros ran away: it blinks and does nothing for a while */
};

/* What an enemy does once a bro has thrown it up from below (Enemy::step_toss) */
enum TossStep
{
    TOSS_NONE,
    TOSS_SPIN, /* it spins up and down again */
    TOSS_PAUSE,
    TOSS_SHAKE /* and shakes its head */
};

/* What a bro who meets the object starts */
union FieldObjMeeting
{
    u32 script;

    /* of an enemy or a rock */
    struct
    {
        u32 number : 10; /* an enemy's battle; a rock: the hammer that breaks it, in bits 0-1 */
        u32 flagId : 12; /* the flag that keeps it away: the enemy is defeated or the rock broken */
        u32        : 10;
    } bits;
};

/* An object on the map: a bro, enemy, person, item or block. Positions are 24.8 fixed point pixels,
 * 0x1000 is one map cell. */
class FieldObj
{
public:
    s8 touchedIndex; /* entry of the first object touched this frame, -1: none */
    s8 standingOn;   /* entry of the object it rides on, -1: none */
    u8 heading;      /* 0-0xFF, facing direction * 32 */
    u8 pitch;
    s16 action;  /* enum BroAction; the others only have the first four */
    s16 screenX; /* screen position in pixels, without zOffset */
    s16 screenY;
    s16 screenZ; /* zOffset in pixels */

    s32 posX;
    s32 posY;
    s32 posZ;      /* height of the ground below it */
    s32 zOffset;   /* height above posZ: jumps, hovering */
    s32 depth;     /* 0x1C: order among linked objects */
    MapTile *tile; /* the map cell it stands on */

    /* 0x24 */
    u32 dir          : 3; /* facing direction 0-7, 45 degrees each */
    u32 objSides     : 4; /* the sides another object is touched on */
    u32 objContact   : 2; /* 1: that object is above it, 2: it stands on it */
    u32 touchedBro   : 1;
    u32 touchedObj   : 1; /* touched an object that is no bro */
    u32 tileSides    : 4; /* the sides a blocking map cell was hit on */
    u32 tileContact  : 2;
    u32 onUpperFloor : 1; /* stands on the cell's upper floor */
    u32 slopeDir     : 2;
    u32 layers       : 2; /* the cell's collision layers */
    u32              : 2;

    FieldObjPose prev; /* 0x28: the frame before; its last word holds the sprite position */
    u16 prevSpriteX;   /* 0x50 */
    s16 prevSpriteY;
    u8 index;         /* its place in Room.entries */
    u8 defaultRecord; /* 0x55 */
    u8 filler56[2];   /* unknown */

    FieldObjAi ai; /* 0x58 */

    /* 0x20C */
    u16 active        : 1; /* takes part in contacts, moves and tile checks */
    u32 trigger       : 3;
    u32 turnsToBro    : 1; /* when a bro starts its script (FieldScript::start_object_event) */
    u32 solidToBros   : 1; /* stops a bro who walks into it */
    u32 stoppedByBros : 1;
    u32 touchable     : 1; /* a bro notices touching it (Bro::touches_obj) */

    /* 0x20D */
    u32 stoppedByObjs  : 1;
    u32 solidToObjs    : 1;
    u32 allowsActions  : 1; /* a bro who touches it can still use his actions */
    u32 stoppedByTiles : 1; /* map cells block it (FieldObj::stop_at_tiles) */
    u32 autoPriority   : 1; /* the sprite priority follows the map cell (FieldObj::update_priority) */
    u32 airborne       : 1; /* keeps its height when the floor below it changes */
    u32 followsFloor   : 1; /* stands on the floor and falls to it; moves ignore the height */
    u32 shadowKind     : 3; /* SHADOW_... */

    /* 0x20E */
    u32 activeOffscreen : 1; /* goes on moving when it is off the screen */
    u32 type            : 3;
    u32 ownPaletteAnim  : 1; /* has one that its definition or a script has set */
    u32 standable       : 1; /* others can stand on it */

    /* 0x20F */
    u32 interacts : 1; /* touching it can start something */
    u32 visible   : 1; /* its sprite is in the draw list */
    u32 hasShadow : 1; /* draws a shadow below itself */
    u32           : 5;

    /* 0x210 */
    u32 climbsInAir       : 1; /* treated as if on the ground while airborne */
    u32 passesHardFloor   : 1; /* floors that cannot be dug through do not stop it */
    u32 stoppedByLedges   : 1; /* not set for Luigi while he is buried: he passes below them */
    u32 blockedByOpenTop  : 1;
    u32 savedSolidToBros  : 1; /* solidToBros as defined */
    u32 stopsBuried       : 1;
    u32 usesUpperFloor    : 1; /* sees the upper floor of cells that have one */
    u32 usesFinalPriority : 1;

    /* 0x211 */
    u32 alwaysOnScreen : 1; /* not checked for being off the screen */
    u32                : 7;

    /* 0x212 */
    u32                : 5;
    u32 shapeLoaded    : 1; /* FieldObj::load_boxes has run */
    u32 shadowOnGround : 1; /* has its shadow also while it stands */
    u32 blinkMode      : 2;

    /* 0x213 */
    u32 moved    : 4; /* since the frame before */
    u32 rising   : 1;
    u32 blinkEnd : 2;

    /* 0x214 */
    u32 state        : 3; /* what the sprite shows (FieldObj::set_state) */
    u32 prevState    : 3;
    u32 stateChanged : 1;
    u32 kindSaved0   : 1; /* savedKind0 is what FieldObj::undo_override_0 puts back */

    /* 0x215 */
    u32 kindSaved1 : 1; /* savedKind1 is what FieldObj::undo_override_1 puts back */
    u32 hasAnim0   : 1;
    u32 hasAnim1   : 1;
    u32 flipAnim0  : 1;
    u32 flipAnim1  : 1;
    u32 depthLayer : 4; /* goes before the y position in the draw order: 0 to DEPTH_LAYER_BACK */

    /* 0x216 */
    u32 hasTileMap         : 1;
    u32 dirMode            : 2; /* how many directions the sprite is drawn in */
    u32 allDirsDrawn       : 1; /* no mirrored directions */
    u32 disabled           : 1; /* no moves, no contacts */
    u32 paletteAnimStarted : 1;
    u32 defaultSprite      : 1; /* spriteKind is one of the bros' normal sprites */

    /* 0x217 */
    u32 updateLevels : 1; /* look at the map cell even when not moving */
    u32              : 7;

    u16 spriteKind; /* 0x218: what sprite table entry it shows */
    u16 savedKind0;
    u16 savedKind1;
    u16 spriteExtra;
    u8 slotAnim[2];      /* 0x220: sprite animation saved per slot (FieldObj::save_anim) */
    u8 spriteKindIndex;  /* index into spriteKinds, 0xFF: sprite 0x8006 */
    u8 spriteExtraIndex; /* index into spriteExtras */
    MapTile *hitTile;    /* the map cell FieldObj::stop_at_tiles was last stopped by */
    u32 startScript;     /* the script it starts with */
    FieldObjMeeting onMeet;

    s32 cellX; /* 0x230: the position its map cell is read at, -1: posX */
    s32 cellY;
    s8 linkIndex; /* 0x238: entry of the object it is linked to, -1: none */
    s8 animSpeed;
    s8 spriteOfsX; /* pixels added to the sprite's position */
    s8 spriteOfsY;
    u8 shadowPriority;  /* 0x23C: OAM priority of the shadow */
    u8 shadow;          /* 0 none, else gOamEntryTemplateTable index + 1 */
    s16 moveSpeed;      /* 0x23E: walking speed; the air speed while jumping */
    s16 savedMoveSpeed; /* moveSpeed before the jump, restored on landing */
    s16 speedX;
    s16 speedY;

    s32 gravity;         /* 0x248: taken off speedZ each frame of a jump */
    s32 jumpStartZ;      /* posZ + zOffset when the jump started */
    s32 jumpStartOffset; /* zOffset when the jump started */
    s32 jumpSpeed;       /* speedZ the jump started with */
    s32 speedZ;          /* 0x258: added to zOffset each frame */
    s32 jumpFrame;       /* frames since the jump started, -1 = not jumping */

    s16 walkSpeed; /* 0x260: defaults of moveSpeed for walking and jumping */
    u16 airSpeed;
    s16 defaultJumpSpeed;
    s16 defaultGravity;
    s16 savedGravity; /* defaultGravity to restore (FieldObj::set_jump_gravity) */
    u8 filler26A[2];  /* unknown */
    u16 paletteAnim;  /* 0x26C: the animation of its palette (PaletteFader::anim_find), or NO_PALETTE_ANIM */
    u8 paletteSlot;   /* where it runs (PaletteFader::anim_start), or NO_PALETTE_SLOT */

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

    FieldMap *map; /* 0x290: the map its cells are read from (FieldMap::tile_at) */
    Sprite *sprite;
    SpriteSave spriteSave;  /* 0x298 */
    const u16 *spriteKinds; /* 0x2A8 */
    const u16 *spriteExtras;
    u8 *blinkPtr; /* 0x2B0: next {hidden, visible} frames of the blink sequence */
    s8 blinkTimer;

    /* 0x2B5 */
    u32 moveMode         : 3; /* the move that runs, 0: none */
    u32 jumpRuns         : 1; /* a jump goes on (FieldObj::start_jump) */
    u32 scaleXMode       : 2; /* TweenMode of the sprite tweens below */
    u32 scaleYMode       : 2;
    u32 stretchXMode     : 2;
    u32 stretchYMode     : 2;
    u32 rotationMode     : 2;
    u32 moveStopsAtObjs  : 1; /* the move ends when it touches an object */
    u32 moveStopsAtTiles : 1; /* the move ends when a map cell stops it */
    u32 moveLock         : 3; /* the axes that have arrived */
    s32 pivotEntry       : 8; /* the object a swinging move turns around, < 0: none */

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

    s32 pivotX; /* 0x2E4: a swinging move turns around it */
    s32 pivotY;
    s32 pivotZ;
    s32 arcAngle; /* 0x2F0: how far to swing, 8.8 angle units */
    s32 arcPos;   /* how far it has swung */
    s16 arcStep;

    s16 scaleXStart; /* 0x2FA */
    s16 scaleYStart;
    s16 stretchXStart;
    s16 stretchYStart;
    s16 scaleXTarget;
    s16 scaleYTarget;
    s16 stretchXTarget;
    s16 stretchYTarget;
    s16 scaleXStep; /* 0x30A */
    s16 scaleYStep;
    s16 stretchXStep;
    s16 stretchYStep;
    u16 scaleXCount;
    u16 scaleYCount;
    u16 stretchXCount;
    u16 stretchYCount;
    u16 scaleXFrames;
    u16 scaleYFrames;
    u16 stretchXFrames;
    u16 stretchYFrames;

    s16 rotationStart;  /* 0x322: the sprite's rotation when the tween started */
    s16 rotationStep;   /* step per frame */
    s32 rotationTarget; /* 0x328: target offset from the base, 8.8 */
    s32 rotationOffset;
    u16 rotationCount;          /* frames run */
    u16 rotationFrames;         /* frames to take */
    PaletteFader *paletteFader; /* 0x334 */

    FieldObj(s32 def, u32 index);

    virtual ~FieldObj() {}

    /* The sprite, how it is made and shown */
    virtual void create_sprite(const u16 *kinds, const u16 *extras, PaletteFader *fader);
    virtual void save_sprite();
    virtual void show_sprite();
    virtual void store_previous();          /* copies the pose to prev */
    virtual void refresh_motion(u32 force); /* animation for how it moves */
    virtual void sync_facing(u8 force);     /* animation record for its facing */

    /* Where it is drawn, and its shadow */
    virtual void place_sprite(s16 camX, s16 camY, FieldObj **entries);
    virtual void update_priority();
    virtual OamNode *emit_shadow(OamNode *oam, FieldObj **entries);

    /* Contacts with the bros and the tiles */
    virtual void clear_contacts();
    virtual void resolve_contacts(FieldObj **entries, s32 count, u8 buried);
    virtual u8 stop_at_tiles(); /* returns tileSides */
    virtual void update_depth(FieldObj **entries, u8 cellStep);
    virtual void settle_on_tiles(u8 cellStep);

    /* Blinking and sprites from the tables */
    virtual void start_blink(u32 mode);
    virtual void step_blink();
    virtual void override_table_sprite(u8 tableIdx);
    virtual void set_table_sprite(u8 tableIdx);

    /* Running each frame */
    void update_action();
    void step_jump();
    void step_move(FieldObj **entries);

    /* Jumps */
    void jump_to_height(s32 height, s32 gravity, s32 airSpeed);
    void jump_at_speed(u32 velocity, u32 gravity, s32 airSpeed);
    void start_jump(u32 mode, u32 speedOrHeight);
    bool jump_running();
    void end_jump();
    void reset_jump();

    /* Speeds of the moves and the jumps */
    void set_speeds(u16 speed, u32 airSpeed, u32 jumpSpeed, u32 gravity);
    void set_jump_gravity(s16 gravity);
    void set_move_speed(s16 speed);
    void set_anim_speed(s8 speed);

    /* Moves to a place */
    bool start_straight_move(s32 kind, s32 relative, s32 x, s32 y, s32 z, u16 speedOrFrames);
    bool start_swing_move(u32 kind, u32 relative, s32 pivotX, s32 pivotY, s32 pivotZ, s32 axisX, s32 axisY,
                          s32 axisZ, u16 scaleX, u16 scaleY, u16 scaleZ, u16 angle, u16 speedOrFrames,
                          s32 direction, u32 pivotEntry);
    void check_move_end();
    bool move_running();
    void end_move();

    /* Scaling and stretching */
    bool tween_scale_x(u32 mode, u32 relative, s16 value, u16 speed);
    bool tween_scale_y(u32 mode, u32 relative, s16 value, u16 speed);
    bool tween_stretch_x(u32 mode, u32 relative, u16 value, u16 speed);
    bool tween_stretch_y(u32 mode, u32 relative, u16 value, u16 speed);
    void step_tweens();

    /* Tweens that run */
    bool scale_x_tween_running();
    bool scale_y_tween_running();
    bool stretch_x_tween_running();
    bool stretch_y_tween_running();
    bool rotation_tween_running();

    /* Stopping the tweens */
    void stop_scale_x_tween();
    void stop_scale_y_tween();
    void stop_stretch_x_tween();
    void stop_stretch_y_tween();
    void stop_rotation_tween();

    /* Turning */
    bool tween_rotation(u32 mode, u16 angle, s32 turn, u16 stepOrFrames);
    u32 move_angle();
    void set_dir(u8 dir);

    /* Palette animations */
    void set_palette_anim(u16 anim);
    void start_palette_anim(u8 useSlot);
    void stop_palette_anim(u8 restorePalette);
    void pause_palette_anim();
    void resume_palette_anim();
    void set_palette_slot(u32 slot);

    /* The sprite and its animation */
    void load_sprite();
    void restart_anim(u8 mode, s32 anim, s32 flip);
    void reload_anim();
    void set_dir_anim(s32 index, u32 loadFlags);
    void save_anim(s32 slot);
    void set_state(u8 state);
    void undo_override_0();
    void undo_override_1();

    /* Priority and visibility */
    void set_priority(u32 low, u32 high);
    void set_auto_priority();
    void set_active(u32 on);
    void set_visible(u32 visible);

    /* Depth and position */
    void place(s32 x, s32 y, s32 z, u32 forgetPrev, u32 relative);
    s32 compare_depth(FieldObj *b);
    void set_depth_layer(FieldObj *src, u32 behind);

    /* Boxes and the map */
    void load_boxes();
    void set_box_size(u32 box, u8 width, u8 depth, u8 height);
    MapTile *tile_heights(s32 x, s32 y, s32 *floor, s32 *blockBottom, s32 *blockTop);
    void ride_platform(FieldObj **list);
    bool in_low_passage();
    s32 link_on_floor();
};

/* One of the two bros. The prev fields are the frame before's (Bro::store_previous). */
class Bro : public FieldObj
{
public:
    /* 0x33C */
    s8 contactIndex     : 7; /* entry of the object touched, -1: none */
    u8 contactChild     : 1; /* its child (Enemy.body) is meant */
    s8 prevContactIndex : 7;
    u8 prevContactChild : 1;
    s8 blockIndex; /* 0x33E: entry of the block hit, -1: none */
    s8 prevBlockIndex;
    u8 contactTrigger; /* 0x340: trigger of the object touched */
    u8 prevContactTrigger;
    s8 contactTool; /* enum ContactTool: what touched it */
    s8 prevContactTool;

    s8 doing; /* 0x344: enum BroDoing */
    s8 prevDoing;
    u8 zoneWidth; /* 0x346: pixels around him checked for blocking cells (Bro::find_exit) */
    u8 zoneHeight;
    s32 slideX; /* 0x348: where the bro slid from a slanted cell */
    s32 slideY;

    /* 0x350 */
    u32 sides         : 4; /* sides the contact is on */
    u32 contact       : 2; /* with the object at those sides */
    u32 contactByShot : 1; /* the contact is that of the water he spat */
    u32 prevSides     : 4;

    /* 0x351 */
    u32 prevContact       : 2;
    u32 prevContactByShot : 1;
    u32 busy              : 1; /* an action runs: the player does not steer him */
    u32 onlyMeetsBoards   : 1; /* overrules the bits below */

    /* 0x352: the kinds of objects something happens with when he touches them now */
    u32 meetsChars    : 1;
    u32 meetsBoards   : 1;
    u32 meetsBlocks   : 1;
    u8 meetsEnemies   : 1;
    u32 meetsUnused1  : 1; /* two more kinds, which nothing asks for */
    u32 meetsUnused2  : 1;
    u32 drawnBelowAll : 1; /* he is below the ground */
    u32 leads         : 1; /* walks in front */

    /* 0x353 */
    u32 attachedFollows : 1; /* attached is placed at him */
    u32 offMap          : 1; /* outside the map */
    u32 hasStruck       : 1; /* the hammer has hit something */
    u32 canTurn         : 1; /* turns to where the pad points */
    u32 slowdown        : 2; /* walks at moveSpeed >> slowdown */
    u32 inZone          : 1;
    u32 wasInZone       : 1;
    s8 prevLinkIndex;
    s8 counter;          /* 0x355 */
    u16 savedSpriteKind; /* 0x356 */

    /* 0x358 */
    u32 savedDir : 3;
    u32 joined   : 1; /* takes part in an action of both bros */
    u32 queuePos : 8; /* next point of Room.queue to write */

    /* 0x359 */
    u32 queueing    : 1; /* walked on this frame: the queue grew */
    u32 statusIndex : 3;

    /* 0x35A */
    u32 insideObj     : 1; /* came out inside an object and has not left it yet */
    u32 onTileCorners : 1; /* Bro::hits_tile */
    u32 exhausted     : 1; /* stands bent over with 1 HP or less */
    u32               : 5;

    /* 0x35B */
    u32 : 3;

    u32 mini        : 1; /* hammered small */
    u32 underground : 1; /* hammered into the ground */
    u32 waterFilled : 1; /* has drunk water he can spit */
    u32 inBarrel    : 1; /* walks around in a barrel */
    u32             : 1;
    s32 maxZ;                   /* 0x35C: he does not rise above it */
    u8 filler24[0x362 - 0x360]; /* unknown */
    s16 prevSpeedX;             /* 0x362 */
    s16 prevSpeedY;

    BroButtonState *button; /* 0x368 */
    Sprite *attached;       /* 0x36C: a second sprite drawn with him */
    u16 attachedKind;
    s8 attachedX; /* its position relative to his */
    s8 attachedY;
    s8 attachedDepth;
    SpriteSave attachedSave; /* 0x378 */
    Bro *partner;            /* 0x388 */

    Bro(s32 def, u32 index);

    /* The sprite and the pose */
    virtual void create_sprite(const u16 *kinds, const u16 *extras, PaletteFader *fader);
    virtual void save_sprite();
    virtual void store_previous();
    virtual void sync_facing(u8 force);
    virtual void place_sprite(s16 camX, s16 camY, FieldObj **entries);

    /* Contacts and the tiles */
    virtual void clear_contacts();
    virtual void resolve_contacts(FieldObj **entries, s32 count, u8 buried);
    virtual u8 stop_at_tiles();
    virtual void override_table_sprite(u8 tableIdx);
    virtual void set_table_sprite(u8 tableIdx);

    /* What he does in an action */
    void update_action(bool underwater);
    void update_doing(u32 move);
    void set_action_set(u32 actionSet);
    void restore_action_set();
    void swim_up();

    /* Exhaustion */
    void start_exhausted();
    void end_exhausted();

    /* The hammer and the hand */
    void swing_hammer(bool underwater);
    void end_hammer();
    void charge_hand();
    void end_hand();

    /* Effects and sprites shown on him */
    void set_sprite(u16 spriteId);
    void show_battle_hit(u32 what, u32 anim);
    void attach_glow(u32 place);
    void attach_barrel_debris();
    void attach_bean_sign();
    void attach_sign_unused();
    void attach_hit_star();

    /* Walking on the ground */
    void settle_on_floor(FieldObj **entries, bool cellStep, bool force);
    void land_on_tiles(bool cellStep, bool force);
    void update_slowdown();
    bool in_mini_passage();
    bool hits_tile();
    s32 slip_around_corner();

    /* What he touches */
    u8 touches_obj(FieldObj *other);
    bool overlaps_obj(FieldObj *other);
    bool tool_hits_obj(u32 tool, FieldObj **list, u32 count);
    bool tool_hits_tile(u32 tool);
    void sort_among(FieldObj **list, s32 count);
    void scan_objs_above(FieldObj **list, s32 count);

    /* Zones, exits and moves */
    RoomZone *find_zone(RoomZoneTable *table);
    RoomExit *find_exit(RoomExit *exit, s32 *offsetX, s32 *offsetY, bool grounded, bool useDir);
    void step_motion(FieldObj **entries);
};

/* An enemy. Some are made of two objects; the first one passes every call on to its body. */
class Enemy : public FieldObj
{
public:
    /* 0x33C */
    u32 behaves      : 1;
    u32 afterBattle  : 2;
    u32 stateSaved   : 1; /* savedState holds the state from before the spin */
    u32 savedState   : 3;
    u32 statePending : 1;

    /* 0x33D */
    u32 pendingState       : 3; /* the state to take once the battle is over */
    u32 hidesBodyForBattle : 1; /* its body is gone after a battle */
    u32 spiked             : 4; /* 1: jumping on it hurts */

    /* 0x33E */
    u32 spinStep       : 2;
    u32 savedAirborne  : 1; /* airborne from before the spin */
    u32 dropped        : 1; /* a Paratroopea has dropped onto a bro; nothing asks for it */
    u32 startsWithBody : 1; /* its body is active when it comes back */
    u32                : 3;
    u8 savedHeading; /* 0x33F: from before the spin */
    s8 spinTimer;    /* 0x340 */
    EnemyBody *body; /* 0x344: the second object it is made of */

    Enemy(u32 defId, u32 index);
    virtual ~Enemy();

    /* The sprite */
    virtual void create_sprite(const u16 *kinds, const u16 *extras, PaletteFader *fader);
    virtual void save_sprite();
    virtual void show_sprite();
    virtual void store_previous();
    virtual void refresh_motion(u32 force);

    /* Where it is drawn, and its shadow */
    virtual void place_sprite(s16 camX, s16 camY, FieldObj **entries);
    virtual void update_priority();
    virtual OamNode *emit_shadow(OamNode *oam, FieldObj **entries);

    /* Contacts, tiles and blinking */
    virtual void clear_contacts();
    virtual void resolve_contacts(FieldObj **entries, s32 count, u8 buried);
    virtual u8 stop_at_tiles();
    virtual void update_depth(FieldObj **entries, u8 cellStep);
    virtual void step_blink();

    /* Being thrown up from below */
    void start_toss();
    void step_toss();

    /* Defeat, recovery and blinking */
    void start_defeat();
    void start_recovery();
    void end_blink();
    void revive();
};

/* The second object an enemy is made of (Enemy.body) */
class EnemyBody : public FieldObj
{
public:
    u8 behaves      : 1;
    u8 statePending : 1;
    u8 pendingState : 3; /* the same for the body */
    u8              : 3;
    u8 filler1[7]; /* unknown */
    Enemy *enemy;  /* 0x344: the object it belongs to */

    EnemyBody(u32 def, u32 index, u8 bodyDef, Enemy *enemy);
};

/* A hit block */
class Block : public FieldObj
{
public:
    /* 0x33C */
    u32 hittable   : 1;
    u32 unusedFlag : 1; /* only cleared */
    u32 fromMap    : 1; /* made from an entry of the room's block table */
    u32 look       : 3; /* its sprite and animation: row of gSpriteSelectAnimTable */
    u32 drop       : 4; /* what its drop looks like (drop_roll bits 0-3) */
    u32 dropCount  : 7;
    s32 bumpStep   : 8; /* step of the wave it makes when hit, -1: not moving */
    u32            : 7;

    s16 hitsLeft;          /* 0x340 */
    s16 hitTimer;          /* frames left for the next hit, -1: not hit yet */
    s16 blockId;           /* 0x344: its flag is FLAG_BLOCK_HIT_BASE + blockId; -1: none */
    BlockDef *mapDef;      /* 0x348: its entry in the block table */
    Sprite *pendingSprite; /* built in the background, shown once it is loaded */

    Block(u32 def, u32 index);
    Block(BlockDef *def, u16 blockId, u32 unused, u32 index);
    virtual void create_sprite(const u16 *kinds, const u16 *extras, PaletteFader *fader);
    virtual void save_sprite();
    virtual void show_sprite();
    bool roll_drop(u32 broIndex);
    void refill();
    void use_up();
    void step_anim(u32 frame);
    void start_bump();
};

/* An object that a script places on the screen instead of the map */
class OverlayObj : public FieldObj
{
public:
    OverlayObj(u32 def, u32 index);
    virtual void create_sprite(const u16 *kinds, const u16 *extras, PaletteFader *fader);
    virtual void store_previous();
    virtual void place_sprite(s16 camX, s16 camY, FieldObj **entries);
    virtual void clear_contacts();
    virtual u8 stop_at_tiles();
};

/* FieldObj.shadow. The first two are three pictures each, for heights up to 10, up to 20 and above 20
 * pixels. */
enum ShadowPicture
{
    SHADOW_PIC_NONE,
    SHADOW_PIC_SMALL,
    SHADOW_PIC_LARGE = SHADOW_PIC_SMALL + 3,
    SHADOW_PIC_SMALL_FIXED = SHADOW_PIC_LARGE + 3,
    SHADOW_PIC_LARGE_FIXED,
};

#define NO_SPRITE_KIND  0xFF /* FieldObj.spriteKindIndex */
#define NO_SPRITE_EXTRA 0xFF /* FieldObj.spriteExtraIndex */

#define SPRITE_PLACEHOLDER 0x8006 /* the sprite of an object without one */

/* [dirMode][allDirsDrawn][direction]: the frame within the group (bits 0-6) and whether it is drawn flipped
 * (bit 7). dirMode 0: the frames face one direction, 1: four, 2 and 3: eight. */
extern u8 gFrameAttrTable[];

#endif /* GUARD_STRUCT_FIELD_OBJ_H */
