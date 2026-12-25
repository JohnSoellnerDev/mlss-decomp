#ifndef GUARD_STRUCT_ROOM_H
#define GUARD_STRUCT_ROOM_H

#include "global.h"
#include "struct/vec.h"
#include "struct/bean_spot.h"
#include "struct/wipe_task.h"
#include "struct/battle_params.h"
#include "struct/bro_button.h"
#include "struct/dir.h"
#include "struct/sys.h"
#include "struct/task.h"
#include "struct/unpack_job.h"

/* A place where the bros leave the room, and where they get to (gRoomExits: a list per room). A
 * cell is 16 pixels wide. */
struct RoomExit
{
    u8 left; /* the cells it covers */
    u8 top;
    u8 right;
    u8 bottom;

    u16 fixedPlace   : 1; /* they come in at one point, else as far along the edge as they left */
    u16 dir          : 3; /* the direction they walk out and in */
    u16 upperFloor   : 1; /* it is on the upper floor of its cells */
    u16 toUpperFloor : 1; /* and leads to the upper floor there */
    u16 room         : 9;
    u16              : 1;
    u8 filler6;

    u8 cellX; /* where they come in, */
    u8 cellY;
    u8 pixelX : 4; /* and the point in that cell */
    u8 pixelY : 4;
    u8 walkIn : 1; /* they walk in from the edge */
    u8 last   : 1; /* the list ends here */
    u8        : 6;
    u8 fillerB;
};

/* A box in the room that starts a script when a bro is in it (bro_find_zone). A cell is 16 pixels wide,
 * heights are in 8 pixels. */
struct RoomZone
{
    u8 cellX;
    u8 cellY;
    u8 width;
    u8 depth;
    u8 z;       /* bits 0-6; ZONE_ALWAYS */
    u8 height;  /* bits 0-6, 0x7F: no upper end; ZONE_ENDS_ACTION */
    u8 trigger; /* bits 0-1, enum ZoneTrigger */
    u8 script[4];
} __attribute__((packed));

#define ZONE_SIZE_MASK         0x7F
#define ZONE_ENDLESS           0x7F                  /* height: no upper end */
#define ZONE_ALWAYS(zone)      ((zone)->z >> 7)      /* also while he stays in it or flies over it */
#define ZONE_ENDS_ACTION(zone) ((zone)->height >> 7) /* an action of both bros is ended first */

enum ZoneTrigger
{
    ZONE_TOUCH,  /* he touches it */
    ZONE_INSIDE, /* he stands well inside */
    ZONE_BUTTON  /* and presses his button (3: the same) */
};

#define ZONE_TRIGGER(zone) ((zone)->trigger & 3)

/* What Room.zoneTable points at; the zones lie before it. */
struct RoomZoneTable
{
    u8 enterScript[4]; /* runs when the bros come in */
    u8 count;
    u8 offset[2]; /* back to the first zone */
};

/* The zones are in front of their table. */
#define FIRST_ZONE(table) \
    ((struct RoomZone *)((u8 *)(table) - (((table)->offset[1] << 8) | (table)->offset[0])))

struct RoomExit;
struct RoomZone;
struct RoomZoneTable;
struct WaterShot;
struct FieldMap;
struct RingWipe;
struct GradientTask;

/* What the bros do together (Room.pairMove, bros_set_pair_move) */
enum PairMove
{
    PAIR_MOVE_NONE,
    PAIR_MOVE_WATER,       /* the bro in front is full of water and can spit it */
    PAIR_MOVE_MINI,        /* the bro in front has been hammered small */
    PAIR_MOVE_UNDERGROUND, /* Luigi has been hammered into the ground */
    PAIR_MOVE_BARREL,      /* one of them is in a barrel */
    PAIR_MOVE_DASH,        /* Luigi has set Mario on fire, he runs with Luigi behind him */
    PAIR_MOVE_SYNC,        /* Mario has electrified Luigi, both walk in step */
    PAIR_MOVE_SURF         /* on the surfboards */
};

/* What goes on in the room (Room.phase). From ROOM_LEAVE_6 on the room is left: room_update waits for
 * the fade and then starts what comes next. */
enum RoomPhase
{
    ROOM_IDLE,
    ROOM_ENTER, /* the picture fades in and the bros walk in */
    ROOM_PLAY,
    ROOM_BROS_JOIN,     /* the second bro walks up to the first one */
    ROOM_SWITCH_LEADER, /* the camera moves to the other bro, who is on his own */
    ROOM_FILL_WATER,    /* wait until the bro is full of water */

    ROOM_LEAVE_6,
    ROOM_CHANGE_ROOM,
    ROOM_CHANGE_ROOM_SURFING, /* the same through a whirlpool */
    ROOM_UNLOAD,

    ROOM_BATTLE,
    ROOM_MENU,
    ROOM_SAVE_MENU,
    ROOM_MAP,
    ROOM_SHOP,
    ROOM_GAME_OVER,
    ROOM_ENDING,
    ROOM_SWITCH_ROOM /* the other bro takes the lead in the room he was left in */
};

/* How far the room is loaded (Room.task.state). A new room starts with the first step, the way back from a
 * minigame with ROOM_LOAD_TEXT and from other screens with ROOM_LOAD_FADER. */
enum RoomStep
{
    ROOM_LOAD_OBJECTS,
    ROOM_LOAD_TEXT,
    ROOM_LOAD_FADER,
    ROOM_LOAD_MAP,
    ROOM_WAIT_MAP,

    ROOM_LOAD_SHARED_TILES,
    ROOM_LOAD_SHARED_TILE_MAPS,
    ROOM_LOAD_TILES,
    ROOM_LOAD_TILE_MAPS,
    ROOM_LOAD_PALETTES,
    ROOM_CREATE_SPRITES,

    ROOM_LOAD_SCRIPT_TEXT,
    ROOM_WAIT_UNPACKING,
    ROOM_FINISH_LOADING,
    ROOM_FADE_IN,
    ROOM_RUN
};

/* Room.leader while Mario walks in front. Unsigned like the field: compared with a signed number the field is
 * read as a whole word first (docs/matching.md). */
#define LEADER_MARIO 0u

/* Room.iconsY: the icons of the buttons are above the screen */
#define ICONS_HIDDEN_Y (-56)

/* Room.iconsForce: when they are there */
enum IconsForce
{
    ICONS_WITH_KEYS, /* while the bros can be controlled */
    ICONS_STAY,
    ICONS_STAY_AWAY
};

/* How room_start_scroll moves the camera to a place */
enum ScrollMode
{
    SCROLL_NONE,
    SCROLL_BY_SPEED,
    SCROLL_BY_FRAMES
};

/* How the picture of the room comes and goes (Room.fadeMode) */
enum RoomFade
{
    FADE_NONE,
    FADE_IN,
    FADE_OUT,
    FADE_RINGS_CLOSE, /* the ring wipes */
    FADE_RINGS_OPEN,
    FADE_RINGS_CLOSE_2,
    FADE_CIRCLE_OPEN, /* a circle around a point */
    FADE_CIRCLE_CLOSE
};

/* The start of a battle: the star that breaks up the picture and what comes before it (Room.gfxState) */
enum TransitionStep
{
    TRANSITION_HIT = -2,         /* the move that opens the battle hits the enemy */
    TRANSITION_END_ACTIONS = -1, /* the bros end what they are doing */
    TRANSITION_STAR = 0,         /* what else is on the screen stops */
    TRANSITION_STAR_SPRITES,     /* memory for the star, and all sprites go below it */
    TRANSITION_STAR_GRAPHICS,
    TRANSITION_STAR_GROWS
};

/* The minigames a script can start (Room.minigame, minigame_start) */
#define NO_MINIGAME (-1)
#define ROOM_SHOTS  8
#define ROOM_POPUPS 4

#define NO_BRO_LEFT 0x1F /* Room.leftBro */

/* Room.enterZ: a height, or one of these */
#define ENTER_ON_FLOOR       (-1)
#define ENTER_ON_UPPER_FLOOR (-2)

/* Room.enterMusic: a song, 0 to stop the music, or one of these */
#define ENTER_MUSIC_OF_ROOM   (-1) /* starts anew */
#define ENTER_MUSIC_UNCHANGED (-2)
#define ENTER_MUSIC_IF_OTHER  (-3) /* that of the room; goes on if it is playing already */

/* A sprite that shows for a moment what a bro got, and its place on the map */
struct RoomPopup
{
    struct Sprite *sprite;
    u16 x;
    u16 y;
};

/* The graphics a room keeps loaded: tiles and cell maps of the sprites every room uses, and of those its own
 * list (Room.spriteList) names. */
struct RoomGfx
{
    struct UnpackJob *tiles[11];
    u8 *tileMaps[12];
    struct UnpackJob *roomTiles[64];
    u8 *roomTileMaps[64];
    struct RoomPopup popups[ROOM_POPUPS];
    u8 message[0x44]; /* the text that names an item from a block */
};

/* A copy of the game's variables (gGameVars) and of the bits at Room.maySwitch (room_save_backup) */
struct RoomBackup
{
    u8 taken        : 1;
    u8 maySwitch    : 1;
    u8 playerSteers : 1;
    u8 leader       : 1;
    u8 joinsOnTouch : 1;
    u8 together     : 1;
    u8 switching    : 1;
    u8 joinsOnLeave : 1;
    u32 vars[0x570 / 4];
};

#define BRO_QUEUE_POINTS 512

/* The room object: the field's manager for the current room. It holds the room's field objects
 * (entries[0] and entries[1] are the two bros, also kept in front and back), the room's data
 * tables, the hit list, the pair's shared state, the scroll and camera, and the room's tasks. */
struct Room
{
    struct Task task;

    struct RoomGfx *gfx;
    struct RoomBackup *backup;
    u16 *palettes;                       /* copy of the 16 BG and the 16 OBJ palettes */
    struct FieldObj *entries[32];        /* the room's field objects (bros, items, enemies, entities) */
    struct WaterShot *shots[ROOM_SHOTS]; /* the water the bros spit out */
    u16 *spriteList;
    u16 *paletteList;
    struct KeyRecord *keys; /* &gSys.keys[1] */
    const struct AreaEntry *area;
    struct RoomZoneTable *zoneTable;
    u8 *blockTable;            /* count, first block id (u16), offset back to its 8-byte entries (u16) */
    struct RoomExit *exits;    /* the ways out of the room */
    struct RoomExit *exit;     /* the one the bros take */
    struct RoomZone *zones[2]; /* the zone each bro (front, back) stands in */
    u32 dirtyMask;
    u16 fadedBgPalettes;
    u16 fadedObjPalettes;

    /* 0xF8 */
    u8 callbacksPending   : 1; /* see sprites_free */
    u8 fromSave           : 1; /* made from the save image */
    u8 afterGameOver      : 1; /* entered again after a lost battle */
    u8 unusedArg          : 1; /* last argument of room_init */
    u8 firstLoad          : 1; /* not left since it was made */
    u8 keysFiltered       : 1; /* room_block_keys has run in this frame */
    u8 cameraFollows      : 1; /* the camera follows entries[cameraTarget] */
    u8 savedCameraFollows : 1;

    /* 0xF9 */
    u8 scrollMode      : 2; /* enum ScrollMode */
    u8 cameraCentered  : 1; /* no dead zone around the bro the camera follows */
    u8 runsEnterScript : 1;
    u8 suspended       : 1; /* left for a menu or battle until the bros play again: no contacts */
    u8 noContacts      : 1; /* the player switches to the bro in another room */
    u8 fadedOut        : 1; /* the fade before the room is left is over */
    u8 tornDown        : 1; /* its parts are gone while a menu or battle is on */

    /* 0xFA */
    u16 linksReported : 4; /* entries that have been told a bro stands on them (room_mark_link) */
    u16 unusedFlag    : 1;
    u32 cameraTarget  : 5; /* entries[] index */
    u8 underwater     : 1; /* everything runs at half speed and with half the gravity */
    u16 animSpeed     : 5; /* speed of the sprites here: 0x10, underwater 8 */

    /* 0xFC */
    u16 restoresVolume : 1; /* the music was turned down for a menu */

    u16 messageAtBottom : 1;
    u16 messageDue      : 1;
    u16 fadeMode        : 4; /* enum RoomFade, the last one started */
    s32 waveMode        : 4; /* 0: the map waves (room_start_waves), -1: it does not */
    u16 restoresColour9 : 1;
    u16                 : 4;
    u16 savedColour9; /* colour 9 of BG palette 15 while a fade uses it */

    s16 walkSpeed;                /* of the bros, 8.8 */
    struct WipeCircle circleWipe; /* the fade modes 6 and 7 (room_start_circle_wipe) */
    s8 messageDelay;              /* frames until the message window opens */
    u8 entryCount;
    u8 spriteCount;
    u8 paletteCount;

    /* entries[] is sorted by enum FieldObjType: index of the first one of each kind (0: none) and how
     * many */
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
    u16 contactKeys; /* the keys held when a bro last touched something */

    /* 0x120: gSys.keyMask and the rest of its word, kept while the room is torn down */
    u16 savedKeyMask       : 10;
    u16 savedDpadTurns     : 2;
    u16 savedSwapUpDown    : 1;
    u16 savedSwapRightLeft : 1;
    u16 unused;
    u16 room;       /* room id; some enemies have edge rules of their own in single rooms */
    u16 objList;    /* of AreaEntry */
    u16 fadeColour; /* the backdrop while the room is faded out */
    u8 phase;       /* enum RoomPhase */
    s8 minigame;    /* to start, NO_MINIGAME */

    /* 0x12C */
    s8 opensSaveMenu : 1;
    s8 opensMap      : 1;
    s8 menuId        : 6; /* the menu to open next, NO_MENU */

    /* 0x12D */
    u8 opensShop    : 1;
    u8 shopBuying   : 1;
    u8 shop         : 2;
    u8 gameOver     : 1;
    u8 startsEnding : 1;
    u8              : 2;

    s16 shakeX; /* added to the camera's position */
    s16 shakeY;
    u8 filler132[0x134 - 0x132];
    struct BeanSpot beanSpots[16];
    u8 beanSpotCount;
    u8 filler1F5;
    s16 konamiTimer;
    s8 konamiPos;
    u8 filler1F9;
    u16 savedVolume;
    struct RingWipe *ringWipe; /* fade modes 3-5 */
    struct FieldObj *front;    /* the bro who leads */
    struct FieldObj *back;     /* the one who follows */

    /* 0x208 */
    u8 maySwitch : 1; /* Start switches the leading bro */

    /* 0: a script has the bros; enemies take it for the index of a bro to go for */
    unsigned playerSteers : 1;
    unsigned leader       : 1; /* index of the bro that walks in front (front) */
    u8 joinsOnTouch  : 1; /* bros who are apart walk together again when they touch; 0: a script runs then */
    u16 together     : 1; /* the two walk together; 0: only the leader moves */
    u8 catchUp       : 1; /* the second bro is still above the first one and walks on */
    u16 switching    : 1; /* apart only while the leader is switched */
    u16 joinsOnLeave : 1; /* they are only apart for a passage: together again in the next room */

    /* 0x209 */
    u8 changingPlaces : 1; /* the bros run to each other's place (bros_change_places) */
    unsigned iconSwap : 4; /* frame of the A and B icons changing places */
    u8 backApproaches : 1; /* the second bro moves up to the first one for an action of both */
    u8 noCombos       : 1; /* actions of both bros are off here */
    u16 drawnInFront  : 2; /* on the same height of the screen 1: front, 2: back is drawn in front */

    /* 0x20A */
    u8 fastMoves       : 1; /* the actions run at double speed */
    u8 atDistanceLimit : 1; /* the bro in front was held back by followDistance in the last frame */

    /* the bros are carried through the air by a technique: zones on the ground do not count */
    u16 flying     : 1;
    u16 prevFlying : 1;
    u8 pendingZone : 2; /* 1, 2: the script of the zone the bro stands in runs once the action is over */
    u16 iconsForce : 2; /* enum IconsForce */
    u16 shrinksOtherButton : 1; /* apart: the icon of the bro behind is small */
    u8 backLeads           : 1; /* the queue is walked from back to front */
    u8 forceQueue          : 1; /* queue a point although the bro has not moved */
    u8 resumesPairMove     : 1; /* the bros met again and go back to their pairMove */
    u8 unusedSetting       : 1; /* a script can set it */
    u8 dashesIn            : 1; /* they come into the room dashing */
    u8 inAction            : 1; /* the bros are in the middle of an action */

    struct BroButtonState buttons[2];
    struct Vec2 *queue; /* motion queue of BRO_QUEUE_POINTS, filled by bros_extend_trail */
    s16 followDistance; /* between the bros, 8.8 */
    s16 iconsX;         /* place of the action icons */
    s16 iconsY;         /* 0, or down to ICONS_HIDDEN_Y */

    /* 0x246 */
    u8 resetsAction  : 1; /* the bros stand without an action when the room is back */
    u8 orderSwitched : 1; /* in this action the second bro has come in front of the first one */
    u8 pairMove      : 3; /* enum PairMove */
    u8 savedDir      : 3;
    u8 filler247;

    s16 returnX; /* where the bro behind jumps back to, in pixels */
    s16 returnY;
    s16 mountX; /* from the barrel to there */
    s16 mountY;
    s8 curveStep;  /* of the one below, who goes down like a spring */
    s8 flightTime; /* frames left of the spin jump */
    u8 spinTimer;  /* frames until the spinning bros turn on */
    u8 filler253;
    s32 spinZ;      /* height the spinning bros stay at */
    u16 spinPad;    /* d-pad bits they fly by */
    s16 whirlSpeed; /* of rising in a whirlwind */
    u8 spinEntry;   /* entry they spin on */
    u8 filler25D[0x260 - 0x25D];
    u8 turnFrom;  /* the turn while they roll: heading at its start, */
    s8 turnAngle; /* how far it goes, 0: no turn, */
    u8 filler262[0x264 - 0x262];
    s32 turned;    /* how far they have come (8.8), */
    s16 turnSpeed; /* and how much more each frame */

    /* 0x26A */
    u16                   : 1;
    u16 leavesByWhirlpool : 1; /* it leads into another room */
    u16 braking           : 1; /* the pad points against the way they roll */
    u16 lowJump           : 1; /* they jumped while braking */
    u16                   : 2;
    u16 syncStays         : 1; /* the bros stay in step until something else ends it */
    u16 barrelIndex       : 6; /* entry of the barrel a bro is in */
    u16 waterShots        : 3; /* how often the bro who drank can still spit */
    s8 pushFrames;             /* frames the bros have been held up while the player steers */
    u8 filler26D;
    s16 timer;      /* of the step of the action that runs */
    s16 pauseTimer; /* a second one, also a height */
    u16 soundTimer; /* until the hammer hits */

    s16 focusX; /* 0x274: the point the camera follows, in map pixels */
    s16 focusY;
    s16 focusFloorY; /* focusY of the floor below it */
    s16 scrollX;
    s16 scrollY;
    s16 camX;
    s16 camY;
    u16 prevScrollX;
    u16 prevScrollY;
    u16 mapWidth; /* pixels */
    u16 mapHeight;

    /* The camera moves when the bro it follows leaves this part of the screen */
    u8 followLeft;
    u8 followRight;
    u8 followTop;
    u8 followBottom;
    u8 jumpFollowTop; /* the same while he jumps */
    u8 jumpFollowBottom;
    s8 gfxState; /* enum TransitionStep */

    /* 0x291 */
    u8 inTransition       : 1; /* the room fades out or in (room_step_battle_star) */
    u8 restoresBg0        : 1; /* the transition used BG0: savedBg0Cnt goes back into it */
    u8 transitionToBattle : 1;
    u8 unusedKind         : 3;
    u8                    : 2;
    s16 transitionTimer;
    u16 savedBg0Cnt;
    u8 filler296[0x2A8 - 0x296];

    /* 0x2A8 */
    u16 battleEntry  : 5; /* entries[] index of the enemy the battle is with */
    u16 battleBody   : 1; /* its body was touched */
    u8 startsBattle  : 1;
    u8 staysAfterWin : 1; /* the enemy is not removed when it is beaten */

    /* 0x2A9 */
    u8 mayLose          : 1;    /* a lost battle does not end the game */
    u8 staysAfterFlight : 1;    /* the enemy is not stopped when the bros fled */
    u8 battleStart      : 3;    /* enum BattleStart */
    u8 battleBro        : 1;    /* index of the bro who met the enemy */
    u16 battleScrolling : 1;    /* the camera moves to the bros */
    u8 scrollsBack      : 1;    /* and again after the battle */
    u16 touchedBattleId;        /* the battle of the enemy that was touched */
    struct BattleParams battle; /* 0x2AC: the next battle, and how the last one ended */

    /* 0x2B8 */
    u8 newRoom     : 1; /* the bros have just come in from another room */
    u8 enterDir    : 3; /* the direction the bros come in */
    u8 entering    : 1; /* they walk in from the edge of the map */
    u8 backWaits   : 1; /* the second bro waits before he follows */
    u8 cameSurfing : 1; /* they come in through a whirlpool */
    u8             : 1;
    s8 enterMusic;
    u8 exitHeading; /* where the bros faced when the room before was left */
    u8 exitDir;

    s32 enterX; /* 0x2BC: where they come in */
    s32 enterY;
    s32 enterZ;
    s32 enterZOffset;
    s32 enterScript; /* script to run then, 0: the one of zoneTable */
    s32 exitOffsetX; /* how far into the exit the bro is */
    s32 exitOffsetY;

    /* 0x2D8: the bro who was left behind in another room */
    u8 leftBro : 5; /* index, NO_BRO_LEFT */
    enum Dir8 leftBroDir : 3;
    u8 filler2D9;
    u16 leftBroRoom;
    s32 leftBroX;
    s32 leftBroY;
    s32 leftBroZ;
    s32 leftBroZOffset;
    s16 scrollFromX;
    s16 scrollFromY;
    u8 filler2F0[0x2F2 - 0x2F0];
    s16 scrollToX;
    s16 scrollToY;
    u8 filler2F6[0x2F8 - 0x2F6];
    u16 scrollUnused;
    u16 scrollTime;
    u16 scrollDuration;
    u8 scrollAngle;
    u8 filler2FF[0x304 - 0x2FF];

    struct FieldMap *map;          /* the map map_tile_heights reads */
    struct GradientTask *gradient; /* never made */
    struct Task *oamTask;          /* class gRoomSpriteTaskClass */
    struct Task *entryTask;        /* class gRoomTriggerTaskClass */
    struct PaletteFader *fader;
    struct WipeTask *wipe;          /* the fade modes 6 and 7 */
    struct FieldScript *script;     /* runs all threads but the side thread */
    struct FieldScript *sideScript; /* runs the side thread */
};

/* Which part of the game runs (gRunningScreen) */
enum RunningScreen
{
    SCREEN_ROOM,
    SCREEN_BATTLE,
    SCREEN_MENU
};

/* Frees a part of the room with its destructor; DESTROY_AND_CLEAR also forgets it. */
#define DESTROY(part, destroy) \
    if ((part) != NULL)        \
        destroy((part), 3);

#define DESTROY_AND_CLEAR(part, destroy) \
    if ((part) != NULL)                  \
    {                                    \
        destroy((part), 3);              \
        (part) = NULL;                   \
    }

/* Index that stands for the bro who is active (room_entry_or_bro) */
#define ROOM_ACTIVE_BRO 0xFF

static inline struct FieldObj *room_entry(struct Room *room, s32 index)
{
    return *(room->entries + index);
}

/* A byte of the room, for code that handles several of its bit fields at once */
#define ROOM_BYTE(room, offset) (((u8 *)(room))[offset])

static inline bool room_is_underwater(struct Room *room)
{
    return room->underwater != 0;
}

static inline bool room_above_water(struct Room *room)
{
    return !room->underwater;
}

/* underwater as a whole word, read from its byte, where the code of the game does so */
#define ROOM_UNDERWATER_U32(room) (((u32)ROOM_BYTE(room, 0xFB) << 29) >> 31)

/* Flags as whole words */
static inline u32 room_underwater(struct Room *room)
{
    return room->underwater;
}

static inline u32 room_turned(struct Room *room)
{
    return room->turned;
}

static inline struct FieldObj *room_back(struct Room *room)
{
    return room->back;
}

static inline void room_allow_switch(struct Room *room, u32 allowed)
{
    room->maySwitch = allowed;
}

static inline u32 room_saved_camera_follows(struct Room *room)
{
    return room->savedCameraFollows;
}

extern const u8 gRoomTriggerTaskClass[];
extern const u8 gRoomSpriteTaskClass[];
extern u8 gRunningScreen; /* enum RunningScreen; nothing reads it */

#endif /* GUARD_STRUCT_ROOM_H */
