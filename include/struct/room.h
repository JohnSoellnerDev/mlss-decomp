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
    u32 left   : 8; /* the cells it covers */
    u32 top    : 8;
    u32 right  : 8;
    u32 bottom : 8;

    u16 fixedPlace   : 1; /* they come in at one point, else as far along the edge as they left */
    u32 dir          : 3; /* the direction they walk out and in */
    u16 upperFloor   : 1; /* it is on the upper floor of its cells */
    u16 toUpperFloor : 1; /* and leads to the upper floor there */
    u16 room         : 9;
    u16              : 1;
    u8 filler6; /* unknown */

    u8 cellX; /* where they come in, */
    u8 cellY;
    u16 pixelX : 4; /* and the point in that cell */
    u16 pixelY : 4;
    u16 walkIn : 1; /* they walk in from the edge */
    u16 last   : 1; /* the list ends here */
    u16        : 6;
};

/* A box in the room that starts a script when a bro is in it (Bro::find_zone). A cell is 16 pixels wide,
 * heights are in 8 pixels. */
struct RoomZone
{
    u8 cellX;
    u8 cellY;
    u8 width;
    u8 depth;
    u8 z;       /* bits 0-6; bit 7: always */
    u8 height;  /* bits 0-6, 0x7F: no upper end; bit 7: ends the action */
    u8 trigger; /* bits 0-1, enum ZoneTrigger */
    UnalignedScriptAddr script;
} __attribute__((packed));

#define ZONE_SIZE_MASK 0x7F
#define ZONE_ENDLESS   0x7F /* height: no upper end */

enum ZoneTrigger
{
    ZONE_TOUCH,  /* he touches it */
    ZONE_INSIDE, /* he stands well inside */
    ZONE_BUTTON  /* and presses his button (3: the same) */
};

/* What Room.zoneTable points at; the zones lie before it. */
struct RoomZoneTable
{
    UnalignedScriptAddr enterScript; /* runs when the bros come in */
    u8 count;
    u8 offset[2]; /* back to the first zone */
};

struct AreaEntry;
class Block;
class Bro;
class Enemy;
class FieldMap;
class FieldObj;
class FieldScript;
class GradientTask;
class RingWipe;
struct RoomExit;
class RoomSpriteTask;
class RoomTriggerTask;
struct RoomZone;
struct RoomZoneTable;
class SideScript;
class WaterShot;

/* What the bros do together (Room.pairMove, Room::bros_set_pair_move) */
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

/* What goes on in the room (Room.phase). From ROOM_LEAVE_6 on the room is left: Room::update waits for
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

/* Room.leader while Mario walks in front */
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

/* How Room::start_scroll moves the camera to a place */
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
    Sprite *sprite;
    u16 x;
    u16 y;
};

/* The graphics a room keeps loaded: tiles and cell maps of the sprites every room uses, and of those its own
 * list (Room.spriteList) names. */
struct RoomGfx
{
    UnpackJob *tiles[11];
    u8 *tileMaps[12];
    UnpackJob *roomTiles[64];
    u8 *roomTileMaps[64];
    RoomPopup popups[ROOM_POPUPS];
    u8 message[0x44]; /* the text that names an item from a block */
};

/* A copy of the game's variables (gGameVars) and of the bits at Room.maySwitch (Room::save_backup) */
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
    s32 vars[0x570 / 4];
};

#define BRO_QUEUE_POINTS 512

/* The room object: the field's manager for the current room. It holds the room's field objects
 * (entries[0] and entries[1] are the two bros, also kept in front and back), the room's data
 * tables, the hit list, the pair's shared state, the scroll and camera, and the room's tasks. */
class Room : public Task
{
public:
    RoomGfx *gfx;
    RoomBackup *backup;
    u16 *palettes; /* copy of the 16 BG and the 16 OBJ palettes */

    union
    {
        FieldObj *entries[32]; /* the room's field objects (bros, items, enemies, entities) */
        Bro *bros[2];          /* the first two of them */
        Enemy *enemies[32];    /* those of each kind are at enemyStart, blockStart, ... */
        Block *blocks[32];
    };

    WaterShot *shots[ROOM_SHOTS]; /* the water the bros spit out */
    u16 *spriteList;
    u16 *paletteList;
    KeyRecord *keys; /* &gSys.keys[KEY_SLOT_GAME] */
    AreaEntry *area;
    RoomZoneTable *zoneTable;
    u8 *blockTable;     /* count, first block id (u16), offset back to its 8-byte entries (u16) */
    RoomExit *exits;    /* the ways out of the room */
    RoomExit *exit;     /* the one the bros take */
    RoomZone *zones[2]; /* the zone each bro (front, back) stands in */
    u32 dirtyMask;
    u16 fadedBgPalettes;
    u16 fadedObjPalettes;

    /* 0xF8 */
    u32 callbacksPending   : 1; /* see sprites_free */
    u32 fromSave           : 1; /* made from the save image */
    u32 afterGameOver      : 1; /* entered again after a lost battle */
    u32 unusedArg          : 1; /* last argument of Room() */
    u32 firstLoad          : 1; /* not left since it was made */
    u32 keysFiltered       : 1; /* Room::block_keys has run in this frame */
    u32 cameraFollows      : 1; /* the camera follows entries[cameraTarget] */
    u32 savedCameraFollows : 1;

    /* 0xF9 */
    u32 scrollMode      : 2;
    u32 cameraCentered  : 1; /* no dead zone around the bro the camera follows */
    u32 runsEnterScript : 1;
    u32 suspended       : 1; /* left for a menu or battle until the bros play again: no contacts */
    u32 noContacts      : 1; /* the player switches to the bro in another room */
    u32 fadedOut        : 1; /* the fade before the room is left is over */
    u32 tornDown        : 1; /* its parts are gone while a menu or battle is on */

    /* 0xFA */
    u32 linksReported : 4; /* entries that have been told a bro stands on them (Room::mark_link) */
    u32 unusedFlag    : 1;
    u32 cameraTarget  : 5; /* entries[] index */
    u32 underwater    : 1; /* everything runs at half speed and with half the gravity */
    u32 animSpeed     : 5; /* speed of the sprites here: 0x10, underwater 8 */

    /* 0xFC */
    u16 restoresVolume : 1; /* the music was turned down for a menu */

    u16 messageAtBottom : 1;
    u16 messageDue      : 1;
    u16 fadeMode        : 4; /* the last one started */
    s16 waveMode        : 4; /* 0: the map waves (Room::start_waves), -1: it does not */
    u16 restoresColor9  : 1;
    u16                 : 4;
    u16 savedColor9; /* color 9 of BG palette 15 while a fade uses it */

    s16 walkSpeed;         /* of the bros, 8.8 */
    WipeCircle circleWipe; /* the fade modes 6 and 7 (Room::start_circle_wipe) */
    s8 messageDelay;       /* frames until the message window opens */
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
    u16 room;      /* room id; some enemies have edge rules of their own in single rooms */
    u16 objList;   /* of AreaEntry */
    u16 fadeColor; /* the backdrop while the room is faded out */
    u8 phase;      /* enum RoomPhase */
    s8 minigame;   /* to start, NO_MINIGAME */

    /* 0x12C */
    s16 opensSaveMenu : 1;
    s16 opensMap      : 1;
    s16 menuId        : 6; /* the menu to open next, NO_MENU */

    /* 0x12D */
    u16 opensShop    : 1;
    u16 shopBuying   : 1;
    u16 shop         : 2;
    u16 gameOver     : 1;
    u16 startsEnding : 1;
    u16              : 2;

    s16 shakeX; /* added to the camera's position */
    s16 shakeY;
    BeanSpot beanSpots[16];
    u8 beanSpotCount;
    s16 konamiTimer;
    s8 konamiPos;
    u16 savedVolume;
    RingWipe *ringWipe; /* fade modes 3-5 */
    Bro *front;         /* the bro who leads */
    Bro *back;          /* the one who follows */

    /* 0x208 */
    u32 maySwitch : 1; /* Start switches the leading bro */

    /* 0: a script has the bros; enemies take it for the index of a bro to go for */
    u32 playerSteers : 1;
    u32 leader       : 1; /* index of the bro that walks in front (front) */
    u32 joinsOnTouch : 1; /* bros who are apart walk together again when they touch; 0: a script runs then */
    u32 together     : 1; /* the two walk together; 0: only the leader moves */
    u32 catchUp      : 1; /* the second bro is still above the first one and walks on */
    u32 switching    : 1; /* apart only while the leader is switched */
    u32 joinsOnLeave : 1; /* they are only apart for a passage: together again in the next room */

    /* 0x209 */
    u32 changingPlaces : 1; /* the bros run to each other's place (Room::bros_change_places) */
    u32 iconSwap       : 4; /* frame of the A and B icons changing places */
    u32 backApproaches : 1; /* the second bro moves up to the first one for an action of both */
    u32 noCombos       : 1; /* actions of both bros are off here */
    u32 drawnInFront   : 2; /* on the same height of the screen 1: front, 2: back is drawn in front */

    /* 0x20A */
    u8 fastMoves        : 1; /* the actions run at double speed */
    u32 atDistanceLimit : 1; /* the bro in front was held back by followDistance in the last frame */

    /* the bros are carried through the air by a technique: zones on the ground do not count */
    u32 flying      : 1;
    u32 prevFlying  : 1;
    u32 pendingZone : 2; /* 1, 2: the script of the zone the bro stands in runs once the action is over */
    u32 iconsForce  : 2;
    u32 shrinksOtherButton : 1; /* apart: the icon of the bro behind is small */
    u32 backLeads          : 1; /* the queue is walked from back to front */
    u32 forceQueue         : 1; /* queue a point although the bro has not moved */
    u32 resumesPairMove    : 1; /* the bros met again and go back to their pairMove */
    u32 unusedSetting      : 1; /* a script can set it */
    u32 dashesIn           : 1; /* they come into the room dashing */
    u32 inAction           : 1; /* the bros are in the middle of an action */

    BroButtonState buttons[2];
    Vec2 *queue;        /* motion queue of BRO_QUEUE_POINTS, filled by bros_extend_trail */
    s16 followDistance; /* between the bros, 8.8 */
    s16 iconsX;         /* place of the action icons */
    s16 iconsY;         /* 0, or down to ICONS_HIDDEN_Y */

    /* 0x246 */
    u8 resetsAction  : 1; /* the bros stand without an action when the room is back */
    u8 orderSwitched : 1; /* in this action the second bro has come in front of the first one */
    u8 pairMove      : 3;
    u8 savedDir      : 3;

    s16 returnX; /* where the bro behind jumps back to, in pixels */
    s16 returnY;
    s16 mountX; /* from the barrel to there */
    s16 mountY;
    s8 curveStep;                /* of the one below, who goes down like a spring */
    s8 flightTime;               /* frames left of the spin jump */
    u8 spinTimer;                /* frames until the spinning bros turn on */
    s32 spinZ;                   /* height the spinning bros stay at */
    u16 spinPad;                 /* d-pad bits they fly by */
    s16 whirlSpeed;              /* of rising in a whirlwind */
    u8 spinEntry;                /* entry they spin on */
    u8 filler25D[0x260 - 0x25D]; /* unknown */
    u8 turnFrom;                 /* the turn while they roll: heading at its start, */
    s8 turnAngle;                /* how far it goes, 0: no turn, */
    s32 turned;                  /* how far they have come (8.8), */
    s16 turnSpeed;               /* and how much more each frame */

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
    s16 timer;                 /* of the step of the action that runs */
    s16 pauseTimer;            /* a second one, also a height */
    u16 soundTimer;            /* until the hammer hits */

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
    u8 inTransition       : 1; /* the room fades out or in (Room::step_battle_star) */
    u8 restoresBg0        : 1; /* the transition used BG0: savedBg0Cnt goes back into it */
    u8 transitionToBattle : 1;
    u8 unusedKind         : 3;
    u8                    : 2;
    s16 transitionTimer;
    u16 savedBg0Cnt;
    u8 filler296[0x2A8 - 0x296]; /* unknown */

    /* 0x2A8 */
    u16 battleEntry   : 5; /* entries[] index of the enemy the battle is with */
    u16 battleBody    : 1; /* its body was touched */
    u16 startsBattle  : 1;
    u16 staysAfterWin : 1; /* the enemy is not removed when it is beaten */

    /* 0x2A9 */
    u16 mayLose          : 1; /* a lost battle does not end the game */
    u16 staysAfterFlight : 1; /* the enemy is not stopped when the bros fled */
    u16 battleStart      : 3;
    u16 battleBro        : 1; /* index of the bro who met the enemy */
    u16 battleScrolling  : 1; /* the camera moves to the bros */
    u16 scrollsBack      : 1; /* and again after the battle */
    u16 touchedBattleId;      /* the battle of the enemy that was touched */
    BattleParams battle;      /* 0x2AC: the next battle, and how the last one ended */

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
    u8 leftBro    : 5; /* index, NO_BRO_LEFT */
    u8 leftBroDir : 3;
    u16 leftBroRoom;
    s32 leftBroX;
    s32 leftBroY;
    s32 leftBroZ;
    s32 leftBroZOffset;
    s16 scrollFromX;
    s16 scrollFromY;
    u8 filler2F0[0x2F2 - 0x2F0]; /* unknown */
    s16 scrollToX;
    s16 scrollToY;
    u8 filler2F6[0x2F8 - 0x2F6]; /* unknown */
    u16 scrollUnused;
    u16 scrollTime;
    u16 scrollDuration;
    u8 scrollAngle;
    u8 filler2FF[0x304 - 0x2FF]; /* unknown */

    FieldMap *map;          /* the map FieldMap::map_tile_heights reads */
    GradientTask *gradient; /* never made */
    RoomSpriteTask *oamTask;
    RoomTriggerTask *entryTask;
    PaletteFader *fader;
    WipeTask *wipe;         /* the fade modes 6 and 7 */
    FieldScript *script;    /* runs all threads but the side thread */
    SideScript *sideScript; /* runs the side thread */

    Room(u8 prio, const char *tag, u32 id, bool runsEnterScript, bool unusedArg);
    ~Room();
    virtual void run();

    /* One frame of the room */
    void update();
    void step_contacts();
    void step_entries();
    u32 bros_touching(u32 idx);
    bool test_keys(u32 which);
    bool step_konami_code();
    void play_buzzer();

    /* The graphics, objects and palettes that are loaded */
    void load_shared_tiles();
    void load_shared_tile_maps();
    void copy_shared_tiles();
    void load_tiles(u16 bank);
    void load_tile_maps();
    void create_sprites(u16 def);
    void build_entries(u32 def);
    void build_blocks();
    void revive_enemies();
    void destroy_entries();
    u32 find_bean_spot(FieldObj *entry);

    void load_palettes(u16 id);
    void replace_palette(u32 bank, u32 index, s32 slot);
    void keep_palettes(u32 maskHi, u16 maskLo);
    void restore_palettes();

    /* The picture: fades, waves and the display */
    void restore_display();
    void start_fade(u32 mode, u32 frames, u16 color, u16 bgMask, u16 objMask);
    void start_circle_wipe(u32 mode, u32 duration, s16 x, s16 y);
    bool fade_running();
    void fade_palettes(u32 closes, u32 frames, u16 color, u16 bgMask, u16 objMask);
    void hold_fade();
    void resume_fade(s32 reverse);
    void start_waves(s32 flag);
    void restart_waves();
    void stop_waves();

    /* Leaving for menus, battles, minigames and other rooms */
    void tear_down();
    void open_menu();
    void open_save_menu();
    void open_map();
    void open_shop();
    void start_game_over();
    void start_ending();
    void start_minigame();
    void start_next_battle();
    void open_menu_after_battle();

    void request_menu(u32 menuId);
    void request_save_menu();
    void request_map();
    void request_shop(u32 buying, u32 shop);
    void request_minigame(s32 slot);
    void request_game_over();
    void request_ending();

    void meet_enemy(u32 mode, Bro *lead, Enemy *other, bool scrolls);
    void set_battle(u32 battle, u8 index, u8 body, u32 start, u32 background, u32 music, u32 staysAfterWin,
                    u32 staysAfterFlight, u32 mayLose, u32 bro);
    void start_battle();
    void take_exit();
    void change_room(u16 id, u16 walkIn, u8 dir, s32 x, s32 y, s32 z, s32 zOffset, s32 script, s8 music,
                     bool leavesBro);
    void place_bros();
    void write_save();
    void save_backup();
    void restore_backup();

    /* The camera */
    void camera_jump_to_entry(s32 idx, u32 snap);
    void camera_update(s32 focusIndex);
    void camera_start_following();
    void camera_stop_following();
    void start_scroll(u32 mode, u32 relative, s32 targetX, s32 targetY, s16 speed);
    void step_scroll();
    bool is_scrolling();
    void stop_scroll();
    void entry_screen_pos(u32 index, s32 *screenX, s32 *screenY);

    /* What the bros got: the popup above them and the message */
    void show_popup(s32 x, s32 y, s32 z, s32 h, s32 drop, bool unused, bool sound);
    void show_popup_above(FieldObj *entry, u32 count, bool unused, s32 offset, bool sound);
    void hide_popups();
    void place_popups();
    void build_item_message(u32 unused, s32 kind, u32 id, u32 flag);

    /* Who steers the bros */
    void give_control();
    void take_control();
    void block_keys(u16 blocked);
    void start_obj_script(Bro *bro, FieldObj *other);

    /* The buttons of the two bros */
    void init_buttons();
    void slide_buttons();
    void bro_select_button(u32 idx, s32 count);
    void bro_press_button(Bro *sub);
    void bro_load_button_icon(Bro *bro);
    void bro_update_button(Bro *bro, u32 list, u32 switchable);
    u8 bro_button_value(u32 broIndex);
    void bros_reset_buttons(u32 which);
    void bros_refresh_buttons(u32 which);
    void bros_check_buttons();
    void front_bro_check_button(u32 animFlag);
    void back_bro_check_button(u32 active);

    /* The bros walk, one behind the other */
    void bros_update();
    void bros_step_walking();
    void front_bro_set_heading(u8 dir);
    void front_bro_steer(KeyRecord *keys);
    void back_bro_follow_trail();
    void bros_extend_trail();
    u32 bros_limit_distance();
    void bros_approach();
    void bros_line_up(u32 backLeads);
    void back_bro_update_slowdown();
    void bros_update_exhausted();
    void bros_stop(u8 stopLead, u8 stopFollower);

    void bro_step_collisions(Bro *bro);
    void bro_update_contacts(Bro *bro, u8 skipEntities);
    void bro_resolve_room_contacts(Bro *bro);
    void mark_link(Bro *bro);
    bool bro_is_stuck(Bro *sub);

    /* The bros join, part and change places */
    void bros_join(u32 atOnce);
    void bros_part(u8 switching, u8 shrinksOtherButton, u8 joinsOnLeave);
    void set_joins_on_touch(u32 value);
    void bros_change_places(s32 mode);
    void bros_step_change_places();
    void bros_switch_leader();
    void switch_bro(s32 mode);

    /* They go through exits and passages */
    void bros_enter_room();
    void bros_step_entering();
    void bros_check_on_map();
    bool bro_check_exit(Bro *bro, bool engage, bool grounded, bool useDir);
    bool front_bro_at_passage(u32 underground);

    /* Techniques for two: which one runs */
    void bros_set_pair_move(u32 mode, u32 unstick);
    void bros_set_pair_move_unstuck(u32 mode);
    void bros_end_pair_move(u32 miniOnly, u32 unstick);
    void bros_end_pair_move_unstuck(u32 miniOnly);
    void bros_start_tool_technique();
    void bro_step_action(Bro *sub);
    void front_bro_end_tool();
    void bros_stop_hand_sounds();
    u32 hammer_level();
    void set_hammer_color();

    bool bros_in_technique();
    bool bros_pair_jumping();
    bool bros_on_peg();
    bool bros_in_whirl();
    bool bros_dashing();

    /* High jump and spin jump */
    void bros_start_high_jump();
    void bros_step_high_jump();
    void bros_start_spin_jump();
    void bros_spin_onto_peg();
    void bros_spin_into_whirl();
    void bros_step_spin_jump();

    /* Water in the mouth */
    void bros_start_spray();
    void bros_start_spit();
    void bros_start_spit_out();
    void bro_start_spit_out(Bro *bro);
    u32 bros_shot_state();
    void bros_step_water();

    /* Under the ground */
    void bros_start_bury();
    void bro_check_dig_out(Bro *bro);
    void bro_dig_out(Bro *bro);
    void bros_start_buried_jump();
    void bros_step_bury();

    /* In the barrel */
    void bro_enter_barrel(Bro *bro);
    void bro_break_barrel(Bro *bro);
    void bro_end_barrel(Bro *sub);
    void bros_start_barrel_hammer();
    void bros_start_barrel_mount();
    void bros_step_barrel();
    void bros_start_barrel_dismount();
    void bros_step_barrel_ride();

    /* Mini Mario */
    void bros_start_resize();
    void bros_start_mini_jump();
    void bros_step_mini();

    /* The hand techniques */
    void bros_start_dash();
    void bros_step_dash();
    void bros_start_sync();
    void bros_step_sync();
    void bros_start_squash();
    void bros_step_squash();

    void bros_start_burn();
    void bros_start_zap();
    void bros_step_burn();
    void bros_start_hand_no_effect();
    void bros_step_hand_no_effect();

    /* Surfing */
    void bros_start_surf();
    void bros_ready_surf();
    void bros_surf_into_whirlpool(u8 leavesRoom);
    void bros_end_surf();
    void bros_step_surf();
    void bros_stop_surf();

    /* The start of a battle */
    void start_battle_transition(u32 unused, u8 toBattle);
    void step_battle_transition();
    bool in_transition();
    void step_battle_star();
    void bros_step_battle_start();
    void bro_step_battle_start(Bro *bro);
    void bros_step_joined_battle_start();

    void bro_step_regrow(Bro *bro);
    void bro_regrow_for_battle(Bro *bro);
    void bro_dig_out_for_battle(Bro *bro);
    void bro_break_barrel_for_battle(Bro *bro);
    void bros_break_barrel_for_battle();
    void bro_spit_out_for_battle(Bro *bro);
    void bro_drop_technique(Bro *bro);

    /* Finding an object or a bro */
    bool find_able_bro(u8 *chosen);
    FieldObj *target_bro();
    FieldObj *entry_or_bro(u16 index);
};

/* Which part of the game runs (gRunningScreen) */
enum RunningScreen
{
    SCREEN_ROOM,
    SCREEN_BATTLE,
    SCREEN_MENU
};

/* Index that stands for the bro who is active (Room::entry_or_bro) */
#define ROOM_ACTIVE_BRO 0xFF

extern u8 gRunningScreen; /* enum RunningScreen; nothing reads it */

#endif /* GUARD_STRUCT_ROOM_H */
