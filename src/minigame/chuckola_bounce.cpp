/* "Chuckola Bounce": the bros hold a line between them and bounce back the rocks that the Chuckoroks around
 * them throw in. */

#include "global.h"
#include "agb/libagbsyscall.h"
#include "gfx/sprite.h"
#include "gfx/sprite_alloc.h"
#include "gfx/sprite_draw.h"
#include "math/vec3_lerp.h"
#include "minigame/chuckola_bounce.h"
#include "minigame/common.h"
#include "minigame/dialog_window.h"
#include "minigame/minigame_start.h"
#include "script/script_vars.h"
#include "struct/chuckola_game.h"
#include "struct/dialog_window.h"
#include "struct/mini_obj.h"
#include "struct/party.h"
#include "struct/rope_jump.h"
#include "struct/songs.h"
#include "struct/sprite.h"
#include "struct/sys.h"
#include "struct/task.h"
#include "struct/vec.h"
#include "system/fade_task.h"
#include "system/hardware.h"
#include "system/heap.h"
#include "system/main.h"
#include "system/ram_routines.h"
#include "system/sound.h"
#include "system/task.h"

class MiniObj;
class Timer;
class Scroller;

/* What is said in the game, in each language */
extern u8 *const gTextChuckolaWelcome[]; /* "Welcome to Winkle Colosseum." */

extern u8 *const gTextChuckolaRules[];
extern u8 *const gTextChuckolaChuckoroks[]; /* "These are Chuckoroks." */
extern u8 *const gTextChuckolaRock[];       /* "One shot out a rock." */
extern u8 *const gTextChuckolaColor[];      /* "Chuckola Rocks change color." */
extern u8 *const gTextChuckolaMushroom[];   /* "This is a Barrier Mushroom." */
extern u8 *const gTextChuckolaBarrier[];    /* "You're wrapped in a barrier." */
extern u8 *const gTextChuckolaBarrierOff[]; /* the buttons that turn it off */
extern u8 *const gTextChuckolaHowMany[];    /* "how many Chuckoroks can you beat" */
extern u8 *const gTextChuckolaGoodbye[];
extern u8 *const gTextChuckolaFirstRecord[]; /* "Incredible! You did it!" */
extern u8 *const gTextChuckolaRecord[];
extern u8 *const gTextChuckolaFirstAsk[]; /* "Ready to try Chuckola Bounce?" */
extern u8 *const gTextChuckolaAsk[];
extern u8 *const gTextChuckolaAskAgain[];

/* Variables and flags of the game */
#define VAR_CHUCKOLA_BEST_SCORE 0x1CDB /* of this visit */

#define VAR_CHUCKOLA_RECORD          0x1CE1
#define FLAG_CHUCKOLA_NEW_BEST       0x1EB
#define FLAG_CHUCKOLA_VISITED        0x1EE
#define FLAG_CHUCKOLA_RECORD_SET     0x1EF /* the first record has been beaten */
#define CHUCKOLA_FIRST_RECORD        20
#define SE_CHUCKOLA_BOUNCE           0x36 /* a rock bounces off the line */
#define SE_CHUCKOLA_BARRIER          0x37 /* a brother gets a barrier */
#define SE_CHUCKOROK_HIT             0x40
#define SE_CHUCKOLA_FIRE             0x4C /* a brother fires a rock */
#define SE_CHUCKOLA_HIT              0x50 /* a brother is hit */
#define SE_CHUCKOLA_TALK             0x6F
#define SE_CHUCKOROK_IN_PLACE        0x120
#define SPRITE_CHUCKOLA_TRAIL        0x415A
#define SPRITE_CHUCKOLA_TRAIL_COLORS 0x40CF /* the sprite whose palettes the trail uses */
#define SPRITE_CHUCKOLA_BOUNCE       0x5006

/* The animations of SPRITE_CHUCKOLA_BOUNCE */
enum ChuckolaAnim
{
    CHUCKOLA_ANIM_LINE,
    CHUCKOLA_ANIM_MARIO,     /* + 1: hit */
    CHUCKOLA_ANIM_LUIGI = 3, /* + 1: hit */

    CHUCKOROK_ANIM_THROW = 5,
    CHUCKOROK_ANIM_HIT,

    CHUCKOLA_ANIM_ROCK,
    CHUCKOLA_ANIM_ROCK_BOUNCED,
    CHUCKOLA_ANIM_MUSHROOM,
    CHUCKOLA_ANIM_BARRIER,
    CHUCKOLA_ANIM_ROCK_FIRED,
    CHUCKOLA_ANIM_HOST_WALK = 14,

    CHUCKOROK_ANIM_CHARGE = 16,
    CHUCKOROK_ANIM_HURT_THROW,
    CHUCKOROK_ANIM_HURT_HIT,
    CHUCKOROK_ANIM_HURT_CHARGE,
    CHUCKOLA_ANIM_HOST_RUN
};

/* The field: a square with its corners cut off */
#define FIELD_LOW (88 * ONE_PIXEL)

#define FIELD_HIGH   (168 * ONE_PIXEL)
#define FIELD_CENTER (128 * ONE_PIXEL)
#define CORNER_SIZE  (24 * ONE_PIXEL)
#define CORNER_LOW   (FIELD_LOW + CORNER_SIZE)
#define CORNER_HIGH  (FIELD_HIGH - CORNER_SIZE)

/* ChuckolaBro.flags */
#define CHUCKOLA_BRO_BARRIER 1 /* wrapped in a barrier: R or L, or a rock that hits him, fires it */

#define CHUCKOLA_BRO_NO_HITS 2
#define CHUCKOLA_BRO_HIT     8 /* was hit: the clock runs faster for a while */

/* ChuckolaBro.base.anim while he blinks after a hit; otherwise whether he moves */
#define CHUCKOLA_BRO_ANIM_HIT 4

#define PAIR_HALF_LENGTH 18

/* Mario or Luigi, at one end of the line */
class ChuckolaBro : public MiniObj
{
public:
    u16 flags;   /* CHUCKOLA_BRO_... */
    s16 hitTime; /* frames left of the hit animation */
    u16 index;
    s32 sine; /* of the pair's angle */
    s32 cosine;
    s32 distance; /* from the middle of the pair, in pixels, negative for Mario */

    ChuckolaBro(u32 kind, s32 distance, u32 index);
    virtual ~ChuckolaBro();
    void place(u32 moved, u32 angle, Vec3 *center, u32 anim);

    void set_flag(u16 mask)
    {
        flags |= mask;
    }

    void clear_flag(u16 mask)
    {
        flags &= ~mask;
    }

    bool has_flag(u16 mask)
    {
        return (flags & mask) != 0;
    }
};

/* ChuckolaPair.mode */
enum ChuckolaPairMode
{
    PAIR_PLAY,
    PAIR_NO_INPUT,
    PAIR_ENDING,         /* no input, and the Chuckoroks fade out or vanish */
    PAIR_CHUCKOROKS_STOP /* no input, and the Chuckoroks stop moving */
};

/* The two brothers with the line between them: the d-pad moves them, A and B turn them, R fires Mario's
 * barrier and L Luigi's. */
class ChuckolaPair
{
public:
    ChuckolaBro *bros[2];
    MiniObj *line;        /* flashes when a rock bounces off it */
    MiniObj *barriers[2]; /* shown around a brother while he has one */

    Vec3 pos;
    Vec3 step; /* this frame's d-pad step */
    s32 angle; /* 0-255 */
    s32 sine;
    s32 cosine;

    Vec3 lineStart; /* the line rocks bounce off */
    Vec3 lineEnd;

    u32 mode;      /* enum ChuckolaPairMode */
    s32 score;     /* Chuckoroks hit */
    s32 catchable; /* goes up with each hit, for 4 of them a Barrier Mushroom is thrown */
    s32 turnSpeed; /* of the ring of Chuckoroks, reversed each time one is hit */

    ChuckolaPair(MiniObjList *objList, s32 x, s32 y, s32 z);
    ~ChuckolaPair();
    void place(u32 moved);
    void update(ChuckolaField *field, MiniObjList *list);
    void reset();
};

/* ChuckolaRock.state */
enum ChuckolaRockState
{
    ROCK_BARRIER_MUSHROOM, /* wraps the brother it touches in a barrier */
    ROCK_THROWN,           /* hits the brothers, bounces off the line */
    ROCK_BOUNCED,          /* hits Chuckoroks within 18 px (hurt ones: 10) */
    ROCK_FIRED,            /* fired by a brother: hits Chuckoroks within 24 px (hurt ones: 12) */
    ROCK_VANISH,           /* missed: sets up the fade */
    ROCK_FADE,             /* shrinks away */
    ROCK_HIT,              /* stops moving, then fades */
    ROCK_HIT_FADE
};

#define ROCK_LIFETIME 120

/* What the Chuckoroks throw: a rock or a Barrier Mushroom */
class ChuckolaRock : public MiniObj
{
public:
    u32 state; /* enum ChuckolaRockState */
    Vec3 velocity;
    u32 angle; /* direction, 0-255 */
    s32 time;  /* frames left before it vanishes, then those of the fade */

    ChuckolaRock(Vec3 *src, Vec3 *dst, u32 kind);
    virtual ~ChuckolaRock();
    void step(ChuckolaPair *pair, MiniObjList *objs);
    void fire(ChuckolaBro *bro);
    bool touches(ChuckolaBro *bro);
    bool try_catch(ChuckolaBro *bro);
};

/* Chuckorok.state */
enum ChuckorokState
{
    CHUCKOROK_APPEAR, /* grows in while it moves onto its orbit */
    CHUCKOROK_ORBIT,
    CHUCKOROK_HIT,      /* set from outside when it gets hit */
    CHUCKOROK_KNOCKED,  /* flies outward, leaving a trail */
    CHUCKOROK_CHARGE,   /* throws after 30 frames */
    CHUCKOROK_THROWN,   /* waits for the animation to end */
    CHUCKOROK_FADE_OUT, /* the game is over: shrinks away */
    CHUCKOROK_GONE,     /* hidden for 120 frames */
    CHUCKOROK_REAPPEAR
};

/* A Chuckorok circling the middle of the field on an ellipse */
class Chuckorok : public MiniObj
{
public:
    Vec3 center;
    s32 baseAngle;
    u32 angle; /* baseAngle plus the turn of the ring */
    s32 radiusX;
    s32 radiusZ;

    u16 idleTime; /* frames spent orbiting; the one that waited longest throws next */
    s16 hitTimer;
    s16 state; /* enum ChuckorokState */
    s16 stateTimer;
    u16 flags;

    u16 rockKind; /* ROCK_BARRIER_MUSHROOM or ROCK_THROWN */
    Vec3 *target;
    u16 hits; /* from the second hit on it looks hurt */

    Chuckorok(s32 centerX, s32 centerZ, s32 angle, u32 radiusX, u32 radiusZ, s32 moveTime);
    virtual ~Chuckorok();

    void set_flag(u16 mask)
    {
        flags |= mask;
    }

    void clear_flag(u16 mask)
    {
        flags &= ~mask;
    }

    bool has_flag(u32 mask)
    {
        bool has = (flags & mask) != 0;

        return has;
    }

    bool step(ChuckolaPair *pair, u32 turn, MiniObjList *list);
    void orbit();
    void start_throw(Vec3 *target, u16 rockKind);
};

#define CHUCKOROKS_TURN_SPEED 16
#define ORBIT_RADIUS_X        90
#define ORBIT_RADIUS_Z        80
#define CHUCKOLA_MAX_ROCKS    3
#define CHUCKOLA_HIT_BOOST    30 /* frames for which a hit makes the clock run faster */

/* MiniObj.kind in Chuckola Bounce */
enum ChuckolaObjKind
{
    CHUCKOLA_OBJ_MARIO,
    CHUCKOLA_OBJ_LUIGI,
    CHUCKOLA_OBJ_LINE,
    CHUCKOLA_OBJ_CHUCKOROK,      /* on its orbit */
    CHUCKOLA_OBJ_CHUCKOROK_AWAY, /* hit or fading */
    CHUCKOLA_OBJ_ROCK,
    CHUCKOLA_OBJ_TRAIL,
    CHUCKOLA_OBJ_BARRIER
};

/* The clock: the host walks across the screen to the goal and arrives when the time is over. */
#define TIME_BAR_START (16 * ONE_PIXEL)

#define TIME_BAR_END (224 * ONE_PIXEL)

class TimeBar
{
public:
    s32 limit;       /* frames he takes: two minutes */
    s32 elapsed;     /* frames counted so far */
    s32 boostFrames; /* while nonzero, time runs 4 times as fast */
    MiniObj *icon;   /* the host */
    MiniObj *label;

    TimeBar();
    ~TimeBar();
    void step();
    void reset();
    bool is_over();
    void boost(s32 frames);
};

/* TimeBar.icon->anim */
#define TIME_BAR_ANIM_WALK 0

#define TIME_BAR_ANIM_RUN 1

const u8 gChuckolaFieldMap[] = {
#include "data/minigame/chuckola_bounce/gChuckolaFieldMap.inc"
};

const u8 gChuckolaFloorMap[] = {
#include "data/minigame/chuckola_bounce/gChuckolaFloorMap.inc"
};

const u8 gChuckolaTiles[] = {
#include "data/minigame/chuckola_bounce/gChuckolaTiles.inc"
};

const u8 gChuckolaPalettes[] = {
#include "data/minigame/chuckola_bounce/gChuckolaPalettes.inc"
};

const u8 gChuckolaPalettesBright[] = {
#include "data/minigame/chuckola_bounce/gChuckolaPalettesBright.inc"
};

/* The step (x, z) of a frame for each combination of the d-pad's keys, DPAD_... >> 4 */
const s16 gChuckolaDirectionSteps[][2] = {
#include "data/minigame/chuckola_bounce/gChuckolaDirectionSteps.inc"
};

const s16 gChuckorokWaitScript[] = {
#include "data/minigame/chuckola_bounce/gChuckorokWaitScript.inc"
};

const s16 gCounterSpriteRecordByLang[] = {
#include "data/minigame/chuckola_bounce/gCounterSpriteRecordByLang.inc"
};

static s16 (*gHBlankScrollRows)[2];

/* Places a brother at his end of the line, and turns him. After a hit he blinks and shows animation anim + 1
 * until hitTime is over. */
void ChuckolaBro::place(u32 moved, u32 angle, Vec3 *center, u32 anim)
{
    s32 distance = this->distance;

    pos.x = center->x - distance * cosine;
    pos.z = center->z + distance * sine;
    angle &= 0xFF;
    sprite->rotation = angle << 8;

    if (hitTime != 0)
    {
        if (this->anim != CHUCKOLA_BRO_ANIM_HIT)
        {
            this->anim = CHUCKOLA_BRO_ANIM_HIT;
            sprite_set_anim(sprite, anim + 1, 0, NULL, 0);
        }

        if ((hitTime >> 1) & 1)
            hide();
        else
            show();

        if (--hitTime <= 0)
        {
            hitTime = 0;
            show();
        }
    }
    else if (moved != prevAnim)
    {
        sprite_set_anim(sprite, anim, 0, NULL, 0);
        this->anim = moved;
        if (!moved)
            sprite->hold = 1;
    }
}

/* ==========================================================================
 * The draw task and the wave of the background
 * ========================================================================== */

ChuckolaDrawTask::ChuckolaDrawTask(u8 prio, const char *tag) : Task(prio, tag)
{
    scrollY = 0;
    scrollX = 0;
}

ChuckolaDrawTask::~ChuckolaDrawTask() {}

/* At each VBlank: the first row of the scroll table goes to BG3, and DMA 0 copies one more at each HBlank. */
static void start_hblank_scroll_dma(void)
{
    REG_BG3HOFS = gHBlankScrollRows[0][0];
    REG_BG3VOFS = gHBlankScrollRows[0][1];
    DMA_START(0, &gHBlankScrollRows[1], REG_ADDR_BG3HOFS, DMA_EACH_HBLANK(DMA_32BIT | DMA_DEST_RELOAD, 1));
}

ChuckolaBro::ChuckolaBro(u32 kind, s32 distance, u32 index) : MiniObj(kind)
{
    flags = 0;
    hitTime = 0;
    this->index = index;
    sine = 0;
    cosine = 0x100;
    this->distance = distance;
}

ChuckolaBro::~ChuckolaBro() {}

/* ==========================================================================
 * The two brothers and the line between them
 * ========================================================================== */

/* Sets up the two brothers, the line between them and their barriers, hidden at first. */
ChuckolaPair::ChuckolaPair(MiniObjList *objList, s32 x, s32 y, s32 z)
{
    /* the pair starts without input */
    mode = PAIR_NO_INPUT;
    sine = 0;
    angle = 0;
    cosine = 0x100;

    vec3_set(&pos, x, y, z);
    vec3_set(&step, 0, 0, 0);
    vec3_set(&lineStart, 0, 0, 0);
    vec3_set(&lineEnd, 0, 0, 0);
    score = 0;
    catchable = 0;
    turnSpeed = CHUCKOROKS_TURN_SPEED;

    /* at the left end of the line stands Mario, at the right end Luigi */
    bros[PARTY_MARIO] = new (0, "K_MA", 0) ChuckolaBro(CHUCKOLA_OBJ_MARIO, -PAIR_HALF_LENGTH, 0);
    objList->append(bros[PARTY_MARIO]);
    bros[PARTY_LUIGI] = new (0, "K_LU", 0) ChuckolaBro(CHUCKOLA_OBJ_LUIGI, PAIR_HALF_LENGTH, 1);
    objList->append(bros[PARTY_LUIGI]);

    line = new (0, "K_BO", 0) MiniObj(CHUCKOLA_OBJ_LINE);
    objList->append(line);
    line->create_sprite(4, SPRITE_CHUCKOLA_BOUNCE, 0, CHUCKOLA_ANIM_LINE, 2);
    line->sprite->hold = 1;

    /* each brother gets his sprite, and a barrier that starts hidden */
    for (s32 i = 0; i < 2; i++)
    {
        bros[i]->create_sprite(4, SPRITE_CHUCKOLA_BOUNCE, 0, CHUCKOLA_ANIM_MARIO + i * 2, 2);
        bros[i]->sprite->hold = 1;
        barriers[i] = new (0, "K_BA", 0) MiniObj(CHUCKOLA_OBJ_BARRIER);
        objList->append(barriers[i]);
        barriers[i]->create_sprite(4, SPRITE_CHUCKOLA_BOUNCE, 0, CHUCKOLA_ANIM_BARRIER, 2);
        barriers[i]->hide();
    }

    place(0);
}

/* Places the brothers, their barriers and the line around the middle of the pair. */
void ChuckolaPair::place(u32 moved)
{
    u32 barrier = CHUCKOLA_BRO_BARRIER;

    for (s32 side = 0; side < 2; side++)
    {
        bros[side]->place(moved, angle + 128, &pos, CHUCKOLA_ANIM_MARIO + side * 2);
        vec3_copy(&barriers[side]->pos, &bros[side]->pos);

        if (bros[side]->flags & barrier)
            barriers[side]->show();
        else
            barriers[side]->hide();
    }

    vec3_copy(&line->pos, &pos);
    line->sprite->rotation = angle << 8;
    s32 offX = cosine * PAIR_HALF_LENGTH;
    s32 centerX = pos.x;
    lineStart.x = centerX - offX;

    s32 offZ = sine * PAIR_HALF_LENGTH;
    s32 centerZ = pos.z;
    lineStart.z = centerZ + offZ;
    lineEnd.x = centerX + offX;
    lineEnd.z = centerZ - offZ;
}

/* ==========================================================================
 * Steering the pair: turning, walking and barriers
 * ========================================================================== */

/* One frame of the pair: the d-pad moves it, A and B turn it (a hit of one brother turns it too), R and L
 * fire the barriers. */
void ChuckolaPair::update(ChuckolaField *field, MiniObjList *list)
{
    KeyRecord *keys = &gSys.keys[0];
    u32 moved = 0;
    u32 turn = 0;
    s32 stepZ = 0;
    s32 stepX = 0;

    /* only while the pair plays can the player steer or fire */
    if (mode == PAIR_PLAY)
    {
        /* the d-pad gives the step of the pair */
        if (keys->held & DPAD_ANY)
        {
            u32 dpad = (keys->held >> 4) & 0xF;

            stepX = gChuckolaDirectionSteps[dpad][0];
            stepZ = gChuckolaDirectionSteps[dpad][1];
        }

        /* a hit turns the pair: Mario's hit one way, Luigi's the other */
        if (bros[PARTY_MARIO]->hitTime + bros[PARTY_LUIGI]->hitTime > 0)
        {
            if (bros[PARTY_MARIO]->hitTime != 0)
                turn = 4;
            if (bros[PARTY_LUIGI]->hitTime != 0)
                turn -= 4;
        }
        else
        {
            /* without a hit, B and A turn the pair */
            if (keys->held & B_BUTTON)
                turn = 2;
            if (keys->held & A_BUTTON)
                turn -= 2;
        }

        /* the brothers walk when the pair moves or turns */
        if (stepX != 0 || stepZ != 0 || turn != 0)
            moved = 1;

        /* R throws Mario's barrier, L throws Luigi's: only a brother with a barrier can */
        if ((keys->pressed & R_BUTTON) && bros[PARTY_MARIO]->has_flag(CHUCKOLA_BRO_BARRIER))
        {
            ChuckolaRock *rock = new (0, "K_MI", 0) ChuckolaRock(&bros[PARTY_MARIO]->pos, &pos, ROCK_THROWN);

            list->append(rock);
            rock->fire(bros[PARTY_MARIO]);
        }
        else if ((keys->pressed & L_BUTTON) && bros[PARTY_LUIGI]->has_flag(CHUCKOLA_BRO_BARRIER))
        {
            ChuckolaRock *rock = new (0, "K_MI", 0) ChuckolaRock(&bros[PARTY_LUIGI]->pos, &pos, ROCK_THROWN);

            list->append(rock);
            rock->fire(bros[PARTY_LUIGI]);
        }
    }

    angle = (angle + turn) & 0xFF;
    bros[PARTY_MARIO]->sine = bros[PARTY_LUIGI]->sine = sine = gSineTable[angle & 0xFF] / 64;
    bros[PARTY_MARIO]->cosine = bros[PARTY_LUIGI]->cosine = cosine = gCosineTable[angle & 0xFF] / 64;

    step.x = stepX;
    step.z = stepZ;

    /* the field stops the pair at its edges */
    field->keep_inside(&pos, &step);

    /* both brothers take their frame and run their scripts */
    for (s32 i = 0; i < 2; i++)
    {
        bros[i]->keep_frame();
        bros[i]->run_script();
    }

    /* the brothers, their barriers and the line are put in place */
    place(moved);
}

ChuckolaPair::~ChuckolaPair() {}

void ChuckolaPair::reset()
{
    turnSpeed = CHUCKOROKS_TURN_SPEED;
    catchable = 0;
    bros[PARTY_MARIO]->clear_flag(CHUCKOLA_BRO_HIT | CHUCKOLA_BRO_BARRIER);
    bros[PARTY_LUIGI]->clear_flag(CHUCKOLA_BRO_HIT | CHUCKOLA_BRO_BARRIER);
}

/* ==========================================================================
 * Rocks and the Barrier Mushroom
 * ========================================================================== */

/* Sets up a rock or a Barrier Mushroom that flies from src towards dst. */
ChuckolaRock::ChuckolaRock(Vec3 *src, Vec3 *dst, u32 kind) : MiniObj(CHUCKOLA_OBJ_ROCK)
{
    angle = arc_tan2((dst->x - src->x) >> 8, (dst->z - src->z) >> 8) >> 8;
    s32 sinValue = gSineTable[angle & 0xFF] / 64;
    s32 cosValue = gCosineTable[angle & 0xFF] / 64;
    velocity.y = 0;
    time = ROCK_LIFETIME;

    if (kind != ROCK_BARRIER_MUSHROOM)
    {
        create_sprite(4, SPRITE_CHUCKOLA_BOUNCE, 0, CHUCKOLA_ANIM_ROCK, 2);
        state = ROCK_THROWN;
        velocity.x = (cosValue * 9) >> 3;
        velocity.z = (sinValue * 9) >> 3;
        set_pos(src->x + velocity.x, 0, src->z + velocity.z);
    }
    else
    {
        create_sprite(4, SPRITE_CHUCKOLA_BOUNCE, 0, CHUCKOLA_ANIM_MUSHROOM, 2);
        state = ROCK_BARRIER_MUSHROOM;
        velocity.x = (cosValue * 208) >> 8;
        velocity.z = (sinValue * 208) >> 8;
    }
}

/* One frame of a rock: it flies on and hits whatever its state says, then fades away. */
void ChuckolaRock::step(ChuckolaPair *pair, MiniObjList *objs)
{
    s32 dx, dy;
    s32 distSq;
    s32 relX, relY;
    s32 proj;
    s32 cross;
    s32 dist;
    s32 insideSegment;

    /* the rock moves on with its velocity */
    vec3_add(&pos, &velocity);

    switch (state)
    {
    case ROCK_BARRIER_MUSHROOM:
        /* a Barrier Mushroom wraps Mario if it is near him, else Luigi */
        if (!try_catch(pair->bros[PARTY_MARIO]))
            try_catch(pair->bros[PARTY_LUIGI]);
        if (--time <= 0)
            state = ROCK_VANISH;

        break;

    case ROCK_THROWN:
        /* the rock's distance from the line between the two brothers */
        dx = (pair->lineEnd.x - pair->lineStart.x) >> 8;
        dy = (pair->lineEnd.z - pair->lineStart.z) >> 8;
        distSq = dx * dx + dy * dy;
        relX = (pos.x - pair->lineStart.x) >> 8;

        relY = (pos.z - pair->lineStart.z) >> 8;
        proj = relX * dx + relY * dy;

        /* beyond the far end, the distance is measured from that end */
        if (distSq < proj)
        {
            relX = (pair->lineEnd.x - pos.x) >> 8;
            relY = (pair->lineEnd.z - pos.z) >> 8;
            proj = relX * dx + relY * dy;
        }

        /* before the start or past the end, the rock is not on the line */
        if (proj < 0)
        {
            dist = gSqrt(relX * relX + relY * relY);
            insideSegment = 0;
        }
        else
        {
            dist = DIV(abs(relX * dy - relY * dx), gSqrt(distSq));
            insideSegment = 1;
        }

        /* the rock touches the line: it bounces off and the line's picture changes */
        if (dist <= 3)
        {
            play_sound(SE_CHUCKOLA_BOUNCE, -1);
            time = ROCK_LIFETIME;
            sprite_set_anim(sprite, CHUCKOLA_ANIM_ROCK_BOUNCED, 0, NULL, 0);
            sprite_set_anim(pair->line->sprite, CHUCKOLA_ANIM_LINE, 0, NULL, 0);
            pair->line->sprite->endMode = ANIM_HOLD_LAST;

            /* the new velocity: the rock bounces off the line like a ball off a wall */
            dx = pair->lineEnd.x - pair->lineStart.x;
            dy = pair->lineEnd.z - pair->lineStart.z;
            proj = DIV((velocity.x * dx + velocity.z * dy) << 4, (dx * dx + dy * dy) >> 8);
            dx = (((dx * proj) >> 12) - velocity.x) << 1;
            dy = (((dy * proj) >> 12) - velocity.z) << 1;

            /* inside the line it is reflected, beyond an end it turns straight back */
            if (insideSegment)
            {
                velocity.x += dx;
                velocity.z += dy;
            }
            else
            {
                velocity.x = -velocity.x;
                velocity.z = -velocity.z;
            }

            /* the pair's walk pushes the rock a little */
            velocity.x += pair->step.x >> 1;
            velocity.z += pair->step.z >> 1;
            state = ROCK_BOUNCED;
        }
        else if (dist <= 6)
        {
            /* near a brother: Mario is tested first, then Luigi */
            if (!touches(pair->bros[PARTY_MARIO]))
                touches(pair->bros[PARTY_LUIGI]);
        }

        /* the rock's time is up: it fades */
        if (--time <= 0)
            state = ROCK_VANISH;

        break;

    case ROCK_BOUNCED:
        /* a bounced rock looks for a Chuckorok close to it */
        for (Chuckorok *chuckorok = (Chuckorok *)objs->head; chuckorok != NULL;
             chuckorok = (Chuckorok *)chuckorok->next)
        {
            if (chuckorok->kind == CHUCKOLA_OBJ_CHUCKOROK)
            {
                dx = (pos.x - chuckorok->pos.x) >> 8;
                dy = (pos.z - chuckorok->pos.z) >> 8;
                distSq = dx * dx + dy * dy;

                /* a Chuckorok that is already hurt needs a closer hit */
                if (chuckorok->hits > 1)
                {
                    if (distSq < 10 * 10)
                    {
                        chuckorok->kind = CHUCKOLA_OBJ_CHUCKOROK_AWAY;
                        chuckorok->state = CHUCKOROK_HIT;
                        time = ROCK_LIFETIME;
                        state = ROCK_HIT;
                        break;
                    }
                }
                else if (distSq < 18 * 18)
                {
                    chuckorok->kind = CHUCKOLA_OBJ_CHUCKOROK_AWAY;
                    chuckorok->state = CHUCKOROK_HIT;
                    time = ROCK_LIFETIME;
                    state = ROCK_HIT;
                    break;
                }
            }
        }

        if (--time <= 0)
            state = ROCK_VANISH;

        break;

    case ROCK_FIRED:
        /* a fired rock reaches further than a bounced one */
        for (Chuckorok *chuckorok = (Chuckorok *)objs->head; chuckorok != NULL;
             chuckorok = (Chuckorok *)chuckorok->next)
        {
            if (chuckorok->kind == CHUCKOLA_OBJ_CHUCKOROK)
            {
                dx = (pos.x - chuckorok->pos.x) >> 8;
                dy = (pos.z - chuckorok->pos.z) >> 8;
                distSq = dx * dx + dy * dy;

                if (chuckorok->hits > 1)
                {
                    if (distSq < 12 * 12)
                    {
                        chuckorok->kind = CHUCKOLA_OBJ_CHUCKOROK_AWAY;
                        chuckorok->state = CHUCKOROK_HIT;
                        time = ROCK_LIFETIME;
                        state = ROCK_HIT;
                        break;
                    }
                }
                else if (distSq < 24 * 24)
                {
                    chuckorok->kind = CHUCKOLA_OBJ_CHUCKOROK_AWAY;
                    chuckorok->state = CHUCKOROK_HIT;
                    time = ROCK_LIFETIME;
                    state = ROCK_HIT;
                    break;
                }
            }
        }

        if (--time <= 0)
            state = ROCK_VANISH;

        break;

    case ROCK_VANISH:
        /* the rock shrinks for ten frames, then it is removed */
        time = 0;
        state = ROCK_FADE;

    case ROCK_FADE:
        if (++time > 9)
        {
            objs->unlink(this);
            delete this;
            return;
        }

        sprite->scaleX = sprite->scaleY = smoothstep_lerp(0x100, 0x10, 10, time);
        break;

    case ROCK_HIT:
        /* a rock that hit a Chuckorok stops and shrinks for twenty frames */
        velocity.z = 0;
        velocity.x = 0;
        time = 0;
        state = ROCK_HIT_FADE;

    case ROCK_HIT_FADE:
        if (++time > 19)
        {
            objs->unlink(this);
            delete this;
            return;
        }

        sprite->scaleX = sprite->scaleY = smoothstep_lerp(0x200, 0x10, 20, time);
        break;
    }
}

ChuckolaRock::~ChuckolaRock() {}

/* Fires the barrier of a brother: the rock flies away from the middle of the pair. */
void ChuckolaRock::fire(ChuckolaBro *bro)
{
    bro->clear_flag(CHUCKOLA_BRO_BARRIER);
    play_sound(SE_CHUCKOLA_FIRE, -1);
    time = ROCK_LIFETIME;
    sprite_set_anim(sprite, CHUCKOLA_ANIM_ROCK_FIRED, 0, NULL, 0);

    s32 distance = bro->distance;
    velocity.x = -distance * (bro->cosine >> 3);
    velocity.z = distance * (bro->sine >> 3);
    state = ROCK_FIRED;
}

/* A rock against a brother: within 7 px it hits him, or fires his barrier. Returns whether it touched him. */
bool ChuckolaRock::touches(ChuckolaBro *bro)
{
    if (bro->hitTime == 0)
    {
        s32 dx = pos.x - bro->pos.x;
        s32 dz = pos.z - bro->pos.z;

        if (((dx * dx + dz * dz) >> 8) < ((7 * 7) << 8))
        {
            if (!bro->has_flag(CHUCKOLA_BRO_BARRIER))
            {
                if (!bro->has_flag(CHUCKOLA_BRO_NO_HITS))
                {
                    play_sound(SE_CHUCKOLA_HIT, -1);
                    bro->hitTime = 60;
                    bro->set_flag(CHUCKOLA_BRO_HIT);
                    state = ROCK_HIT;
                }
            }
            else
            {
                fire(bro);
            }

            return true;
        }
    }

    return false;
}

/* A Barrier Mushroom against a brother: within 12 px it wraps him in a barrier. Returns whether it did. */
bool ChuckolaRock::try_catch(ChuckolaBro *bro)
{
    if (bro->has_flag(CHUCKOLA_BRO_BARRIER))
        return false;

    s32 dx = pos.x - bro->pos.x;
    s32 dz = pos.z - bro->pos.z;
    if (((dx * dx + dz * dz) >> 8) >= ((12 * 12) << 8))
        return false;

    play_sound(SE_CHUCKOLA_BARRIER, -1);
    bro->set_flag(CHUCKOLA_BRO_BARRIER);
    state = ROCK_HIT;
    return true;
}

/* ==========================================================================
 * Chuckoroks: coming in, orbiting and throwing
 * ========================================================================== */

/* Sets up a Chuckorok: it comes in from twice the radius of its orbit, over moveTime + 60 frames. */
Chuckorok::Chuckorok(s32 centerX, s32 centerZ, s32 angle, u32 radiusX, u32 radiusZ, s32 moveTime)
    : MiniObj(CHUCKOLA_OBJ_CHUCKOROK)
{
    create_sprite(4, SPRITE_CHUCKOLA_BOUNCE, 0, CHUCKOROK_ANIM_THROW, 2);
    this->sprite->hold = 1;
    Sprite *sprite = this->sprite;
    sprite->scaleY = 0x200;
    sprite->scaleX = 0x200;

    stateTimer = 0;
    hitTimer = 0;
    this->angle = angle;
    baseAngle = angle;

    this->radiusX = radiusX;
    this->radiusZ = radiusZ;
    flags = 0;
    hits = 0;
    idleTime = rand_between(0, 128);

    vec3_set(&center, centerX, 0, centerZ);
    s32 startX = centerX + (((gSineTable[angle & 0xFF] / 64) * radiusX) << 1);
    s32 startZ = (((gCosineTable[angle & 0xFF] / 64) * radiusZ) << 1) + centerZ;
    set_pos(startX, 0, startZ);

    s32 orbitX = centerX + (gSineTable[angle & 0xFF] / 64) * radiusX;
    s32 orbitZ = (gCosineTable[angle & 0xFF] / 64) * radiusZ + centerZ;
    move_to(orbitX, 0, orbitZ, moveTime + 60, MOVE_EASED);
    set_script(gChuckorokWaitScript);
    state = CHUCKOROK_APPEAR;
}

Chuckorok::~Chuckorok() {}

/* One frame of a Chuckorok, which always looks at the pair. Returns whether it is free to throw something. */
bool Chuckorok::step(ChuckolaPair *pair, u32 turn, MiniObjList *list)
{
    Sprite *sprite;
    s32 scale;

    /* the Chuckorok turns with the pair, from its own place on the circle */
    angle = (turn + baseAngle) & 0xFF;
    keep_frame();
    run_script();

    switch (state)
    {
    case CHUCKOROK_APPEAR:
        /* when the fly-in is over, the Chuckorok starts to orbit */
        if (is_done())
        {
            play_sound(SE_CHUCKOROK_IN_PLACE, -1);
            kind = CHUCKOLA_OBJ_CHUCKOROK;
            state = CHUCKOROK_ORBIT;
            sprite = this->sprite;
            sprite->scaleY = 0x100;
            sprite->scaleX = 0x100;
        }
        else
        {
            /* while it comes in it shrinks from twice its size */
            scale = smoothstep_lerp(0x200, 0x100, 60, stateTimer);
            sprite = this->sprite;
            sprite->scaleY = scale;
            sprite->scaleX = scale;
            stateTimer++;
        }

        break;

    case CHUCKOROK_ORBIT:
        /* at the end of the round it leaves, fading out */
        if (pair->mode == PAIR_ENDING)
        {
            state = CHUCKOROK_FADE_OUT;
            kind = CHUCKOLA_OBJ_CHUCKOROK_AWAY;
        }
        else if (pair->mode != PAIR_CHUCKOROKS_STOP)
        {
            /* the idle time counts up: the one that has waited longest throws next */
            idleTime++;
            orbit();
        }

        break;

    case CHUCKOROK_CHARGE:
        if (pair->mode == PAIR_ENDING)
        {
            list->unlink(this);
            delete this;
            return false;
        }

        /* while it charges it still orbits */
        if (pair->mode != PAIR_CHUCKOROKS_STOP)
            orbit();

        /* after 30 frames of charging, the rock is thrown */
        if (++stateTimer >= 30)
        {
            ChuckolaRock *rock = new (0, "K_MI", 0) ChuckolaRock(&pos, target, rockKind);

            list->append(rock);

            /* a hurt Chuckorok throws from closer: the rock starts 8 steps out, not 16 */
            if (hits > 1)
            {
                rock->set_pos(pos.x + rock->velocity.x * 8, 0, pos.z + rock->velocity.z * 8);
                sprite_set_anim(this->sprite, CHUCKOROK_ANIM_HURT_THROW, 0, NULL, 0);
            }
            else
            {
                rock->set_pos(pos.x + rock->velocity.x * 16, 0, pos.z + rock->velocity.z * 16);
                sprite_set_anim(this->sprite, CHUCKOROK_ANIM_THROW, 0, NULL, 0);
            }

            this->sprite->endMode = ANIM_HOLD_LAST;
            state = CHUCKOROK_THROWN;
        }

        break;

    case CHUCKOROK_THROWN:
        if (pair->mode == PAIR_ENDING)
        {
            list->unlink(this);
            delete this;
            return false;
        }

        if (pair->mode != PAIR_CHUCKOROKS_STOP)
            orbit();

        /* the throw animation is over: back to the orbit */
        if (this->sprite->hold)
        {
            idleTime = rand_between(0, 128);

            if (hits > 1)
                sprite_set_anim(this->sprite, CHUCKOROK_ANIM_HURT_THROW, 0, NULL, 0);
            else
                sprite_set_anim(this->sprite, CHUCKOROK_ANIM_THROW, 0, NULL, 0);

            this->sprite->hold = 1;
            state = CHUCKOROK_ORBIT;
        }

        break;

    case CHUCKOROK_HIT:
        /* a hit: the sound plays, the pair turns the other way, and the score goes up */
        play_sound(SE_CHUCKOROK_HIT, -1);
        pair->turnSpeed = -pair->turnSpeed;
        pair->score++;
        pair->catchable++;

        if (hits > 1)
            sprite_set_anim(this->sprite, CHUCKOROK_ANIM_HURT_HIT, 0, NULL, 0);
        else
            sprite_set_anim(this->sprite, CHUCKOROK_ANIM_HIT, 0, NULL, 0);

        /* it is knocked back out from the centre, over 60 frames */
        move_to(center.x + gSineTable[angle & 0xFF] / 64 * radiusX * 2, 0,
                center.z + gCosineTable[angle & 0xFF] / 64 * radiusZ * 2, 60, MOVE_STEADY);
        state = CHUCKOROK_KNOCKED;
        hits++;

        /* fall through */

    case CHUCKOROK_KNOCKED:
        /* after 60 frames of knock-back it is hidden */
        if (++hitTimer >= 60)
        {
            stateTimer = 0;
            hide();
            state = CHUCKOROK_GONE;
        }
        else if ((hitTimer & 7) == 1)
        {
            /* every eighth frame a trail is left behind */
            list->append(new (1, "K_SM", 0) ChuckolaTrail(&pos, (gSineTable[angle & 0xFF] / 64) << 3,
                                                          (gCosineTable[angle & 0xFF] / 64) << 3));
        }

        break;

    case CHUCKOROK_FADE_OUT:
        /* a Chuckorok that leaves shrinks for 60 frames, then it is removed */
        if (++hitTimer >= 60)
        {
            list->unlink(this);
            delete this;
            return false;
        }

        scale = smoothstep_lerp(0x100, 0x10, 60, hitTimer);
        sprite = this->sprite;
        sprite->scaleY = scale;
        sprite->scaleX = scale;
        break;

    case CHUCKOROK_GONE:
        if (pair->mode == PAIR_ENDING)
        {
            list->unlink(this);
            delete this;
            return false;
        }

        /* hidden after a hit, it comes back after 120 frames */
        if (++stateTimer >= 120)
        {
            hitTimer = 0;
            stateTimer = 0;
            state = CHUCKOROK_REAPPEAR;
        }

        break;

    case CHUCKOROK_REAPPEAR:
        if (pair->mode == PAIR_ENDING)
        {
            list->unlink(this);
            delete this;
            return false;
        }

        /* it comes back on its orbit with a random idle time */
        idleTime = rand_between(0, 128);
        show();

        if (hits > 1)
            sprite_set_anim(this->sprite, CHUCKOROK_ANIM_HURT_THROW, 0, NULL, 0);
        else
            sprite_set_anim(this->sprite, CHUCKOROK_ANIM_THROW, 0, NULL, 0);

        this->sprite->hold = 1;

        /* it starts outside its orbit and moves in */
        set_pos(center.x + gSineTable[angle & 0xFF] / 64 * radiusX * 2, 0,
                center.z + gCosineTable[angle & 0xFF] / 64 * radiusZ * 2);
        move_to(center.x + gSineTable[angle & 0xFF] / 64 * radiusX, 0,
                center.z + gCosineTable[angle & 0xFF] / 64 * radiusZ, 60, MOVE_EASED);

        state = CHUCKOROK_APPEAR;
        break;
    }

    /* the sprite turns to face the pair */
    this->sprite->rotation = arc_tan2(((pair->pos.z - pos.z) << 8) >> 16, ((pair->pos.x - pos.x) << 8) >> 16);

    /* only an orbiting Chuckorok is free to throw */
    if (state == CHUCKOROK_ORBIT)
        return true;

    return false;
}

/* Moves a Chuckorok on along its orbit once it has got where it was going. */
void Chuckorok::orbit()
{
    if (is_done())
        move_to(center.x + gSineTable[angle & 0xFF] / 64 * radiusX, 0,
                center.z + gCosineTable[angle & 0xFF] / 64 * radiusZ, 22, MOVE_STEADY);
}

/* Makes a Chuckorok throw something at target: it charges first. */
void Chuckorok::start_throw(Vec3 *target, u16 rockKind)
{
    this->target = target;
    this->rockKind = rockKind;
    stateTimer = 0;
    state = CHUCKOROK_CHARGE;

    if (hits > 1)
        sprite_set_anim(sprite, CHUCKOROK_ANIM_HURT_CHARGE, 0, NULL, 0);
    else
        sprite_set_anim(sprite, CHUCKOROK_ANIM_CHARGE, 0, NULL, 0);
}

ChuckolaTrail::ChuckolaTrail(Vec3 *pos, s32 offX, s32 offZ) : MiniObj(CHUCKOLA_OBJ_TRAIL)
{
    create_sprite(3, SPRITE_CHUCKOLA_TRAIL, 0, 0, 2);
    sprite->endMode = ANIM_HOLD_LAST;
    set_pos(pos->x - offX, pos->y, pos->z - offZ);
}

ChuckolaTrail::~ChuckolaTrail() {}

/* The trail vanishes once its animation is over. */
void chuckola_trail_step(MiniObj *trail, MiniObjList *list)
{
    if (trail->sprite->hold)
    {
        list->unlink(trail);
        delete trail;
    }
}

/* ==========================================================================
 * The time bar
 * ========================================================================== */

TimeBar::TimeBar()
{
    icon = new (0, "K_MI", 0) MiniObj(0);
    icon->create_sprite(4, SPRITE_CHUCKOLA_BOUNCE, 0, CHUCKOLA_ANIM_HOST_WALK, 2);
    icon->pos.y = 160 * ONE_PIXEL;

    label = new (0, "K_GL", 0) MiniObj(0);
    label->create_sprite(4, SPRITE_CHUCKOLA_BOUNCE, 0, gCounterSpriteRecordByLang[gSys.lang], 2);
    label->pos.x = TIME_BAR_END;
    label->pos.y = 160 * ONE_PIXEL;

    boostFrames = 0;
    elapsed = 0;
    limit = 2 * 60 * 60;
    step();
}

/* One frame of the clock: the host walks on, or runs at four times the speed while boostFrames last. */
void TimeBar::step()
{
    icon->keep_frame();

    /* while time is left, the host moves along the bar */
    if (elapsed < limit)
    {
        if (boostFrames != 0)
        {
            boostFrames--;
            elapsed += 4;
            icon->anim = TIME_BAR_ANIM_RUN;
        }
        else
        {
            elapsed++;
            icon->anim = TIME_BAR_ANIM_WALK;
        }

        /* the host's place on the bar follows the elapsed time, from start to end */
        icon->pos.x = lerp_step(TIME_BAR_START, TIME_BAR_END, limit, elapsed);
    }
    else
    {
        icon->anim = TIME_BAR_ANIM_WALK;
    }

    /* the picture is set only when the animation changes */
    if (icon->anim != icon->prevAnim)
    {
        switch (icon->anim)
        {
        case TIME_BAR_ANIM_WALK:
            sprite_set_anim(icon->sprite, CHUCKOLA_ANIM_HOST_WALK, 0, NULL, 0);
            break;
        case TIME_BAR_ANIM_RUN:
            sprite_set_anim(icon->sprite, CHUCKOLA_ANIM_HOST_RUN, 0, NULL, 0);
            break;
        }
    }

    icon->place_sprites(0, 0);
    icon->sprite->depth = 0;
    label->place_sprites(0, 0);
    label->sprite->depth = 4;
}

TimeBar::~TimeBar()
{
    delete label;
    delete icon;
}

void TimeBar::reset()
{
    elapsed = 0;
    boostFrames = 0;
}

bool TimeBar::is_over()
{
    if (elapsed >= limit)
        return true;
    else
        return false;
}

void TimeBar::boost(s32 frames)
{
    boostFrames += frames;
}

/* ==========================================================================
 * Keeping the pair inside the field
 * ========================================================================== */

/* Moves pos by vel but not over the edge of the field. A step straight against a cut corner turns to go along
 * it; if that does not work either, the edge stops it. */
void ChuckolaField::keep_inside(Vec3 *pos, Vec3 *vel)
{
    s32 x, y;
    s32 dx, dy;
    s32 turned = 0;

    /* after a turn along a cut corner, the step is checked again */
    for (;;)
    {
        s32 d;

        /* where the pair would be after this step */
        x = pos->x + vel->x;
        y = pos->z + vel->z;

        if (vel->x < 0 && vel->z == 0)
        {
            /* to the left: the corners at the lower and the upper left */
            if (y < CORNER_LOW)
            {
                if (x < CORNER_LOW)
                {
                    dx = x - FIELD_LOW;
                    dy = pos->z - FIELD_LOW;

                    if (dx + dy < CORNER_SIZE - 1)
                    {
                        /* after a turn, the pair is put on the edge of the corner */
                        if (turned != 0)
                        {
                            x = CORNER_LOW - 1 - dy;
                        }
                        else
                        {
                            vel->x = gChuckolaDirectionSteps[(DPAD_LEFT | DPAD_DOWN) >> 4][0];
                            vel->z = gChuckolaDirectionSteps[(DPAD_LEFT | DPAD_DOWN) >> 4][1];
                            turned = 1;
                            continue;
                        }
                    }
                }
            }
            else if (y >= CORNER_HIGH && x < CORNER_LOW)
            {
                dx = x - FIELD_LOW;
                d = CORNER_HIGH;
                dy = pos->z - d;
                if (pos->z < -CORNER_HIGH)
                    d = 0;

                if (dx < dy)
                {
                    if (turned != 0)
                    {
                        x = pos->z - (CORNER_HIGH - FIELD_LOW);
                    }
                    else
                    {
                        vel->x = gChuckolaDirectionSteps[(DPAD_LEFT | DPAD_UP) >> 4][0];
                        vel->z = gChuckolaDirectionSteps[(DPAD_LEFT | DPAD_UP) >> 4][1];
                        turned = 1;
                        continue;
                    }
                }
            }
        }
        else if (vel->x > 0 && vel->z == 0)
        {
            /* to the right: the corners at the lower and the upper right */
            if (y < CORNER_LOW)
            {
                if (x >= CORNER_HIGH)
                {
                    dx = x - CORNER_HIGH;
                    dy = y - FIELD_LOW;

                    if (dx > dy)
                    {
                        if (turned != 0)
                        {
                            x = y + (CORNER_HIGH - FIELD_LOW);
                        }
                        else
                        {
                            vel->x = gChuckolaDirectionSteps[(DPAD_RIGHT | DPAD_DOWN) >> 4][0];
                            vel->z = gChuckolaDirectionSteps[(DPAD_RIGHT | DPAD_DOWN) >> 4][1];
                            turned = 1;
                            continue;
                        }
                    }
                }
            }
            else if (y >= CORNER_HIGH && x >= CORNER_HIGH)
            {
                dx = x - CORNER_HIGH;
                dy = y - CORNER_HIGH;

                if (dx + dy >= CORNER_SIZE)
                {
                    if (turned != 0)
                    {
                        x = FIELD_HIGH - 1 - dy;
                    }
                    else
                    {
                        vel->x = gChuckolaDirectionSteps[(DPAD_RIGHT | DPAD_UP) >> 4][0];
                        vel->z = gChuckolaDirectionSteps[(DPAD_RIGHT | DPAD_UP) >> 4][1];
                        turned = 1;
                        continue;
                    }
                }
            }
        }
        else if (vel->z < 0 && vel->x == 0)
        {
            /* down: the corners at the lower left and the lower right */
            if (x < CORNER_LOW)
            {
                if (y < CORNER_LOW)
                {
                    dx = x - FIELD_LOW;
                    dy = y - FIELD_LOW;

                    if (dx + dy < CORNER_SIZE - 1)
                    {
                        if (turned != 0)
                        {
                            y = CORNER_LOW - 1 - dx;
                        }
                        else
                        {
                            vel->x = gChuckolaDirectionSteps[(DPAD_RIGHT | DPAD_UP) >> 4][0];
                            vel->z = gChuckolaDirectionSteps[(DPAD_RIGHT | DPAD_UP) >> 4][1];
                            turned = 1;
                            continue;
                        }
                    }
                }
            }
            else if (x >= CORNER_HIGH && y < CORNER_LOW)
            {
                dx = x - CORNER_HIGH;
                dy = y - FIELD_LOW;

                if (dx > dy)
                {
                    if (turned != 0)
                    {
                        y = x - (CORNER_HIGH - FIELD_LOW);
                    }
                    else
                    {
                        vel->x = gChuckolaDirectionSteps[(DPAD_LEFT | DPAD_UP) >> 4][0];
                        vel->z = gChuckolaDirectionSteps[(DPAD_LEFT | DPAD_UP) >> 4][1];
                        turned = 1;
                        continue;
                    }
                }
            }
        }
        else if (vel->z > 0 && vel->x == 0)
        {
            /* up: the corners at the upper left and the upper right */
            if (x < CORNER_LOW)
            {
                if (y >= CORNER_HIGH)
                {
                    dx = x - FIELD_LOW;
                    dy = y - CORNER_HIGH;

                    if (dx < dy)
                    {
                        if (turned != 0)
                        {
                            y = x + (CORNER_HIGH - FIELD_LOW);
                        }
                        else
                        {
                            vel->x = gChuckolaDirectionSteps[(DPAD_RIGHT | DPAD_DOWN) >> 4][0];
                            vel->z = gChuckolaDirectionSteps[(DPAD_RIGHT | DPAD_DOWN) >> 4][1];
                            turned = 1;
                            continue;
                        }
                    }
                }
            }
            else if (x >= CORNER_HIGH && y >= CORNER_HIGH)
            {
                dx = x - CORNER_HIGH;
                dy = y - CORNER_HIGH;

                if (dx + dy >= CORNER_SIZE)
                {
                    if (turned != 0)
                    {
                        y = FIELD_HIGH - 1 - dx;
                    }
                    else
                    {
                        vel->x = gChuckolaDirectionSteps[(DPAD_LEFT | DPAD_DOWN) >> 4][0];
                        vel->z = gChuckolaDirectionSteps[(DPAD_LEFT | DPAD_DOWN) >> 4][1];
                        turned = 1;
                        continue;
                    }
                }
            }
        }
        else if (vel->x < 0 && vel->z < 0)
        {
            /* a diagonal step into a corner ends on its edge: here at the lower left */
            if (x < CORNER_LOW && y < CORNER_LOW)
            {
                dx = x - FIELD_LOW;
                dy = y - FIELD_LOW;

                if (dx + dy < CORNER_SIZE - 1)
                {
                    d = ((CORNER_SIZE - 1 - dy - dx) >> 1) + FIELD_LOW;
                    x = dx + d;
                    y = dy + d;
                }
            }
        }
        else if (vel->x > 0 && vel->z > 0)
        {
            /* the corner at the upper right */
            if (x >= CORNER_HIGH && y >= CORNER_HIGH)
            {
                dx = x - CORNER_HIGH;
                dy = y - CORNER_HIGH;

                if (dx + dy >= CORNER_SIZE)
                {
                    d = ((CORNER_SIZE - 1 - dy - dx) >> 1) + CORNER_HIGH;
                    x = dx + d;
                    y = dy + d;
                }
            }
        }
        else if (vel->x < 0 && vel->z > 0)
        {
            /* the corner at the upper left */
            if (x < CORNER_LOW && y >= CORNER_HIGH)
            {
                dx = x - FIELD_LOW;
                dy = y - CORNER_HIGH;

                if (dx < dy)
                {
                    d = ((dy - dx) >> 1) + dx;
                    x = d + FIELD_LOW;
                    y = d + CORNER_HIGH;
                }
            }
        }
        else if (vel->x > 0 && vel->z < 0)
        {
            /* the corner at the lower right */
            if (x >= CORNER_HIGH && y < CORNER_LOW)
            {
                dx = x - CORNER_HIGH;
                dy = y - FIELD_LOW;

                if (dx > dy)
                {
                    d = ((dx - dy) >> 1) + dy;
                    x = d + CORNER_HIGH;
                    y = d + FIELD_LOW;
                }
            }
        }

        break;
    }

    /* the edges of the field stop the pair */
    if (x < FIELD_LOW)
        x = FIELD_LOW;
    if (x >= FIELD_HIGH)
        x = FIELD_HIGH - 1;

    if (y < FIELD_LOW)
        y = FIELD_LOW;
    if (y >= FIELD_HIGH)
        y = FIELD_HIGH - 1;

    /* the pair takes the new place */
    pos->x = x;
    pos->z = y;
}

ChuckolaField::ChuckolaField() {}

ChuckolaField::~ChuckolaField() {}

/* ==========================================================================
 * Setting up the game
 * ========================================================================== */

/* Sets up a game of Chuckola Bounce: the fade in, the brothers and the field, the screen and the best
 * score. The tutorial is offered at the first visit. */
ChuckolaGame::ChuckolaGame(u8 prio, const char *tag) : Task(prio, tag)
{
    u16 slots;

    /* the game fades in from black */
    wait.set(MINIGAME_FADE_FRAMES);
    new (0, "K_FA", 0) FadeTask(8, "K_FA", FADE_FROM_BLACK, MINIGAME_FADE_FRAMES);

    /* the starting values of the game */
    stage = CHUCKOLA_GAME_START;
    step = 0;
    stepTime = 0;
    record = 0;
    flags = 0;
    wavePhase = 0;
    turn = 0;
    bestScore = CHUCKOLA_FIRST_RECORD;

    /* no new best score yet in this game */
    game_flag_set(FLAG_CHUCKOLA_NEW_BEST, 0);
    write_var(VAR_CHUCKOLA_BEST_SCORE, 0);

    /* the record is read from the save; it is at least the first record */
    record = read_var(VAR_CHUCKOLA_RECORD);
    if (record < CHUCKOLA_FIRST_RECORD)
        record = CHUCKOLA_FIRST_RECORD;

    /* the first visit: the welcome and the tutorial are offered */
    if (!game_flag_get(FLAG_CHUCKOLA_VISITED))
    {
        game_flag_set(FLAG_CHUCKOLA_VISITED, 1);
        flags |= CHUCKOLA_GAME_OFFER_TUTORIAL | CHUCKOLA_GAME_FIRST_TIME;
    }

    /* a record was set before: the menu uses the usual question */
    if (game_flag_get(FLAG_CHUCKOLA_RECORD_SET))
        flags |= CHUCKOLA_GAME_RECORD_SET;

    /* the sprites of the game and its trail go to VRAM */
    sprite_load_tiles(4, SPRITE_CHUCKOLA_BOUNCE, -1, 1);
    sprite_load_tile_map(4, SPRITE_CHUCKOLA_BOUNCE, -1, 1);
    obj_palettes_load(4, SPRITE_CHUCKOLA_BOUNCE, 0, 0, 0, &slots, -1);
    sprite_load_tiles(3, SPRITE_CHUCKOLA_TRAIL, -1, 1);
    sprite_load_tile_map(3, SPRITE_CHUCKOLA_TRAIL, -1, 1);
    obj_palettes_load(3, SPRITE_CHUCKOLA_TRAIL_COLORS, 0, 0, 0, &slots, -1);

    /* the message list, the message window and the draw task */
    objs = new (0, "K_LS", 0) MiniObjList();
    window = new (0, "K_MS", 0) DialogWindow(1, 2, 23, 13);
    window->set_sound(SE_CHUCKOLA_TALK);

    ChuckolaDrawTask *drawTask = new (0, "K_DR", 0) ChuckolaDrawTask(8, "K_DR");
    ChuckolaDrawTask *task = drawTask;
    this->drawTask = task;
    task->parent = this;

    /* the banner, the field, the time bar and the score label */
    banner = new (0, "K_ST", 0) Banner();
    field = new (0, "K_RU", 0) ChuckolaField();
    timeBar = new (0, "K_TI", 0) TimeBar();
    scoreLabel = new (0, "K_SC", 0) NumberLabel();

    /* the background tiles and the two maps go to VRAM */
    vram_load_packed(gChuckolaTiles, BG_TILES(0, 0));
    vram_load_packed(gChuckolaFieldMap, BG_MAP(14));
    vram_load_packed(gChuckolaFloorMap, BG_MAP(15));

    /* the palette is brighter on a Game Boy Player */
    if (gSys.gbPlayer == 1)
        vram_load_packed(gChuckolaPalettesBright, BG_PALETTE(0));
    else
        vram_load_packed(gChuckolaPalettes, BG_PALETTE(0));

    /* the two background layers and the sprites are turned on */
    REG_BUF_BG2CNT = BGCNT_PRIORITY(2) | BGCNT_SCREENBASE(14) | BGCNT_WRAP;
    REG_BUF_BG3CNT = BGCNT_PRIORITY(3) | BGCNT_SCREENBASE(15) | BGCNT_WRAP;
    REG_BUF_DISPCNT = DISPCNT_OBJ_1D_MAP | DISPCNT_BG1_ON | DISPCNT_BG2_ON | DISPCNT_BG3_ON | DISPCNT_OBJ_ON;

    /* the pair of brothers, in the middle of the field */
    pair = new (0, "K_PC", 0) ChuckolaPair(objs, FIELD_CENTER, 0, FIELD_CENTER);
    view = new (0, "K_SC", 0) Scroller(4);
    draw();

    /* the wave of the background: a table of scroll values for each row */
    for (s32 i = 0; i < 256; i++)
    {
        s32 value = gSineTable[(i * 8) & 0xFF];

        if (value < 0)
            value += 63;

        s32 sine = value >> 6;
        value = gCosineTable[(i * 8) & 0xFF] / 64;
        scroll[i][0] = (value >> 6) + 8;
        scroll[i][1] = (sine >> 7) + 48;
    }

    /* the table is used line by line while the picture is drawn */
    gHBlankScrollRows = scroll;
    set_irq_callback(IRQ_SLOT_VBLANK, start_hblank_scroll_dma);
    BG_PALETTE(0)[0] = 0;
    gSys.bgPalDirty = ALL_PALETTES;
}

ChuckolaGame::~ChuckolaGame()
{
    set_irq_callback(IRQ_SLOT_VBLANK, NULL);
    REG_DMA0CNT_H = 0;
    delete view;
    delete pair;
    delete scoreLabel;

    delete timeBar;
    delete field;
    delete banner;
    delete drawTask;

    delete window;
    delete objs;
    minigame_free_sprites();
    parent->resume();
}

/* ==========================================================================
 * One frame of the game and its stages
 * ========================================================================== */

/* One frame of Chuckola Bounce. */
void ChuckolaGame::run()
{
    rand_between(0, 2);

    switch (stage)
    {
    case CHUCKOLA_GAME_START:
        /* the game starts: the music plays and the fade in begins */
        gSys.palMask = -1;
        music_play(0, SONG_MINIGAME, -1);
        stage = CHUCKOLA_GAME_FADE_IN;

    case CHUCKOLA_GAME_FADE_IN:
        /* during the fade in the brothers already move; then the menu starts */
        if (wait.tick())
            stage = CHUCKOLA_GAME_MENU;
        else
            pair->update(field, objs);

        break;

    case CHUCKOLA_GAME_MENU:
        menu();
        break;

    case CHUCKOLA_GAME_TUTORIAL:
        tutorial();
        break;

    case CHUCKOLA_GAME_PLAY:
        play();
        break;

    case CHUCKOLA_GAME_PAUSED:
        paused();
        break;

    case CHUCKOLA_GAME_FADE_OUT:
        if (wait.tick())
            stage = CHUCKOLA_GAME_EXIT;

        break;

    case CHUCKOLA_GAME_EXIT:
        /* the end: the palette goes dark, the music stops and the record is saved */
        palette_fill(0);
        music_stop(0);
        write_var(VAR_CHUCKOLA_RECORD, record);
        REG_BUF_BLDCNT = 0;
        REG_BUF_BLDY = 0;

        delete this;
        return;
    }

    /* the view follows the pair, then everything is drawn */
    view->apply();
    draw();
}

/* ==========================================================================
 * The talk before the game: the menu
 * ========================================================================== */

/* The talk before the game: welcome, then the question whether to play, to practice or to leave. */
void ChuckolaGame::menu()
{
    DialogSpot spot;

    /* the talk box sits above the time bar's icon */
    spot.x = timeBar->icon->sprite->x;
    spot.y = timeBar->icon->sprite->y - 24;
    u32 flags = 0;

    switch (step)
    {
    case CHUCKOLA_MENU_ASK:
        /* the host waits one second before he speaks */
        if (++stepTime < 60)
            break;

        /* while the host talks, the pair cannot be moved */
        pair->mode = PAIR_NO_INPUT;

        /* the first visit: the welcome comes first */
        if (this->flags & CHUCKOLA_GAME_FIRST_TIME)
        {
            window->say(gTextChuckolaWelcome[gSys.lang], spot.x, spot.y, flags);
            step = CHUCKOLA_MENU_WELCOME;
            break;
        }

        /* a record was set before: the usual question */
        if (this->flags & CHUCKOLA_GAME_RECORD_SET)
        {
            window->say(gTextChuckolaAsk[gSys.lang], spot.x, spot.y, flags);
        }
        else
        {
            window->say(gTextChuckolaFirstAsk[gSys.lang], spot.x, spot.y, flags);

            /* the first time, the cursor starts on the practice answer */
            if (this->flags & CHUCKOLA_GAME_OFFER_TUTORIAL)
            {
                this->flags &= ~CHUCKOLA_GAME_OFFER_TUTORIAL;
                window->startChoice = BORDER_ANSWER_PRACTICE - 1;
                window->choice = BORDER_ANSWER_PRACTICE - 1;
            }
        }

        step = CHUCKOLA_MENU_ANSWER;
        break;

    case CHUCKOLA_MENU_WELCOME:
        if (window->update() != 0)
            break;

        this->flags &= ~CHUCKOLA_GAME_FIRST_TIME;
        step = CHUCKOLA_MENU_ASK;
        break;

    case CHUCKOLA_MENU_ANSWER:
        /* the answer: yes starts the game, no or B says goodbye */
        switch (window->update())
        {
        case DIALOG_YES:
            window->close(0);
            step = CHUCKOLA_MENU_START;
            break;

        case DIALOG_NO:
        case DIALOG_CANCEL:
            window->close(0);
            window->say(gTextChuckolaGoodbye[gSys.lang], spot.x, spot.y, flags);
            step = CHUCKOLA_MENU_LEAVE;
            break;

        case BORDER_ANSWER_PRACTICE:
            /* practice: the rules are said, then the tutorial starts */
            window->close(0);
            window->say(gTextChuckolaRules[gSys.lang], spot.x, spot.y, flags);
            pair->mode = PAIR_CHUCKOROKS_STOP;
            step = CHUCKOLA_MENU_START;
            break;
        }

        break;

    case CHUCKOLA_MENU_START:
        if (window->update() != 0)
            break;

        window->close(0);

        /* practice goes to the tutorial; a game goes to the round */
        if (pair->mode == PAIR_CHUCKOROKS_STOP)
        {
            stage = CHUCKOLA_GAME_TUTORIAL;
            stepTime = 0;
        }
        else
        {
            stage = CHUCKOLA_GAME_PLAY;
        }

        step = 0;
        break;

    case CHUCKOLA_MENU_LEAVE:
        if (window->update() != 0)
            break;

        window->close(0);

        /* the picture fades to black, then the game is left */
        wait.set(MINIGAME_FADE_FRAMES);
        new (0, "K_FA", 0) FadeTask(8, "K_FA", FADE_TO_BLACK, MINIGAME_FADE_FRAMES);
        stage = CHUCKOLA_GAME_FADE_OUT;
        break;
    }

    /* the brothers and the animations go on during the talk */
    pair->update(field, objs);
    sprites_step_anims();
}

/* ==========================================================================
 * The tutorial: the lessons with the host
 * ========================================================================== */

/* The tutorial: the host explains the rocks, the Barrier Mushroom and the barrier, one after the other. */
void ChuckolaGame::tutorial()
{
    DialogSpot spot;

    /* the talk box sits above the time bar's icon */
    spot.x = timeBar->icon->sprite->x;
    spot.y = timeBar->icon->sprite->y - 24;
    u32 flags = 0;

    switch (step)
    {
    case LESSON_CHUCKOROKS_ENTER:
        turn = 0;

        /* the Chuckoroks come in one by one; the host talks once they are all here */
        if (objs->count_kind(CHUCKOLA_OBJ_CHUCKOROK) == CHUCKOROKS)
        {
            /* a pause of 70 frames after the last one has come in */
            if (++stepTime <= 70)
                break;

            stepTime = 0;
            window->say(gTextChuckolaChuckoroks[gSys.lang], spot.x, spot.y, flags);
            step = LESSON_ROCK_THROWN;
        }
        else
        {
            /* a Chuckorok comes in from the middle, to its place on the orbit */
            objs->append(chuckoroks[stepTime] = new (0, "K_SE", 0)
                             Chuckorok(FIELD_CENTER, FIELD_CENTER, (stepTime << 8) / CHUCKOROKS,
                                       ORBIT_RADIUS_X, ORBIT_RADIUS_Z, CHUCKOROKS - stepTime));
            stepTime++;
        }

        break;

    case LESSON_ROCK_THROWN:
        if (window->update() != 0)
            break;

        stepTime = 0;
        window->close(0);

        /* a Chuckorok throws a rock at the pair */
        chuckoroks[5]->start_throw(&pair->pos, ROCK_THROWN);
        step = LESSON_ROCK_STOPS;
        break;

    case LESSON_ROCK_STOPS:
        /* after a second the lesson holds the game for the host */
        if (++stepTime <= 60)
            break;

        /* the game holds still while the host speaks */
        this->flags |= CHUCKOLA_GAME_HOLD;
        window->say(gTextChuckolaRock[gSys.lang], spot.x, spot.y, flags);
        step = LESSON_ROCK_TEXT;
        break;

    case LESSON_ROCK_TEXT:
        if (window->update() != 0)
            break;

        window->close(0);
        this->flags &= ~CHUCKOLA_GAME_HOLD;
        step = LESSON_ROCK_BOUNCES;
        break;

    case LESSON_ROCK_BOUNCES:
        if (++stepTime <= 120)
            break;

        /* the rock has bounced for two seconds: the host goes on to the colors */
        this->flags |= CHUCKOLA_GAME_HOLD;
        window->say(gTextChuckolaColor[gSys.lang], spot.x, spot.y, flags);
        step = LESSON_COLOR_TEXT;
        break;

    case LESSON_COLOR_TEXT:
        if (window->update() != 0)
            break;

        window->close(0);
        this->flags &= ~CHUCKOLA_GAME_HOLD;
        step = LESSON_WAIT_FOR_HIT;
        break;

    case LESSON_WAIT_FOR_HIT:
        /* the lesson waits until the Chuckoroks are back on their orbits */
        if (objs->count_kind(CHUCKOLA_OBJ_CHUCKOROK) >= CHUCKOROKS)
            break;

        stepTime = 0;
        step = LESSON_MUSHROOM_THROWN;
        break;

    case LESSON_MUSHROOM_THROWN:
        if (++stepTime <= 60)
            break;

        stepTime = 0;

        /* a Chuckorok throws a Barrier Mushroom at Mario */
        chuckoroks[4]->start_throw(&pair->bros[PARTY_MARIO]->pos, ROCK_BARRIER_MUSHROOM);
        step = LESSON_MUSHROOM_STOPS;
        break;

    case LESSON_MUSHROOM_STOPS:
        if (++stepTime <= 60)
            break;

        /* the game holds still for the host's text about the mushroom */
        this->flags |= CHUCKOLA_GAME_HOLD;
        window->say(gTextChuckolaMushroom[gSys.lang], spot.x, spot.y, flags);
        step = LESSON_MUSHROOM_TEXT;
        break;

    case LESSON_MUSHROOM_TEXT:
        if (window->update() != 0)
            break;

        window->close(0);
        this->flags &= ~CHUCKOLA_GAME_HOLD;
        step = LESSON_CATCH_MUSHROOM;
        stepTime = 0;
        break;

    case LESSON_CATCH_MUSHROOM:
        /* the lesson waits until Mario has the barrier */
        if (!pair->bros[PARTY_MARIO]->has_flag(CHUCKOLA_BRO_BARRIER))
            break;
        if (++stepTime < 60)
            break;

        window->say(gTextChuckolaBarrier[gSys.lang], spot.x, spot.y, flags);
        step = LESSON_BARRIER_TEXT;
        break;

    case LESSON_BARRIER_TEXT:
        if (window->update() != 0)
            break;

        window->close(0);

        /* another Chuckorok throws a rock at Mario, who can fire his barrier at it */
        chuckoroks[1]->start_throw(&pair->bros[PARTY_MARIO]->pos, ROCK_THROWN);
        step = LESSON_WAIT_FOR_FIRE;
        break;

    case LESSON_WAIT_FOR_FIRE:
        if (objs->count_kind(CHUCKOLA_OBJ_CHUCKOROK) >= CHUCKOROKS)
            break;

        stepTime = 0;
        step = LESSON_BARRIER_OFF;
        break;

    case LESSON_BARRIER_OFF:
        if (++stepTime <= 60)
            break;

        stepTime = 0;
        window->close(0);

        /* the host talks about the barrier going off */
        window->say(gTextChuckolaBarrierOff[gSys.lang], spot.x, spot.y, flags);
        step = LESSON_BARRIER_OFF_TEXT;
        break;

    case LESSON_BARRIER_OFF_TEXT:
        if (window->update() != 0)
            break;

        window->close(0);
        window->say(gTextChuckolaHowMany[gSys.lang], spot.x, spot.y, flags);

        /* the Chuckoroks leave; the lesson waits for them to be gone */
        pair->mode = PAIR_ENDING;
        step = LESSON_OVER;
        break;

    case LESSON_OVER:
        if (window->update() != 0)
            break;

        /* the lesson is over when no Chuckorok is leaving any more */
        if (objs->count_kind(CHUCKOLA_OBJ_CHUCKOROK_AWAY) != 0)
            break;

        /* the score is set back to zero, then the menu starts again */
        pair->score = 0;
        window->close(0);
        step = CHUCKOLA_MENU_ASK;
        stage = CHUCKOLA_GAME_MENU;
        break;
    }

    /* the objects move on, unless the game holds still for a text */
    if (!(this->flags & CHUCKOLA_GAME_HOLD))
    {
        MiniObj *node = objs->head;

        while (node != NULL)
        {
            MiniObj *next = node->next;

            /* each kind of object has its own step */
            switch (node->kind)
            {
            case CHUCKOLA_OBJ_CHUCKOROK:
            case CHUCKOLA_OBJ_CHUCKOROK_AWAY:
                ((Chuckorok *)node)->step(pair, 0, objs);
                break;

            case CHUCKOLA_OBJ_ROCK:
                ((ChuckolaRock *)node)->step(pair, objs);
                break;

            case CHUCKOLA_OBJ_TRAIL:
                MiniObj *trail = node;
                MiniObjList *list = objs;

                chuckola_trail_step(trail, list);
                break;
            }

            node = next;
        }
    }

    /* the brothers and the animations go on */
    pair->update(field, objs);
    sprites_step_anims();
}

/* ==========================================================================
 * One round: the record, the time and the score
 * ========================================================================== */

/* One round: first the record is shown, then the Chuckoroks come in and throw until the time is over. At the
 * end the host tells the result and asks whether to play again. */
void ChuckolaGame::play()
{
    switch (step)
    {
    case ROUND_SHOW_RECORD:
        /* the record is shown first; the brothers cannot move yet */
        turn = 0;
        stepTime = 0;
        pair->mode = PAIR_NO_INPUT;
        scoreLabel->show(1);
        step = ROUND_RECORD_SHOWN;

    case ROUND_RECORD_SHOWN:
        /* the label shows the record until it is done */
        scoreLabel->set_value(record);
        if (!scoreLabel->is_done())
            break;

        wait.set(30);
        step = ROUND_HIDE_RECORD;
        break;

    case ROUND_HIDE_RECORD:
        if (!wait.tick())
            break;

        /* the record goes away, and the score label comes next */
        scoreLabel->hide();
        step = ROUND_SHOW_SCORE;
        break;

    case ROUND_SHOW_SCORE:
        if (!scoreLabel->is_done())
            break;

        /* the score is shown: the label is reset to zero */
        show_score();
        scoreLabel->set_value(0);
        scoreLabel->show(0);
        step = ROUND_CHUCKOROKS_ENTER;
        break;

    case ROUND_CHUCKOROKS_ENTER:
        /* the Chuckoroks come in one by one; the round starts when all are here */
        if (objs->count_kind(CHUCKOLA_OBJ_CHUCKOROK) == CHUCKOROKS)
        {
            pair->mode = PAIR_PLAY;

            /* the pair can play; 40 frames later the round starts */
            if (++stepTime <= 40)
                break;

            stepTime = 0;

            /* the banner shows the level, and the round is on */
            banner->show_level(0);
            step = ROUND_PLAY;
        }
        else
        {
            /* a Chuckorok comes in from the middle of the field */
            objs->append(new (0, "K_SE", 0)
                             Chuckorok(FIELD_CENTER, FIELD_CENTER, (stepTime << 8) / CHUCKOROKS,
                                       ORBIT_RADIUS_X, ORBIT_RADIUS_Z, CHUCKOROKS - stepTime));
            stepTime++;
        }

        break;

    case ROUND_PLAY:
        /* the whole ring of Chuckoroks turns at the pair's turn speed */
        turn = (turn + pair->turnSpeed) & 0xFFFF;

        /* the time is up: the round ends */
        if (timeBar->is_over())
        {
            pair->mode = PAIR_ENDING;
            step = ROUND_TIME_OVER;
            stepTime = 0;
        }

        break;

    case ROUND_TIME_OVER:
        /* two seconds after the time is up, the result is told */
        if (++stepTime > 120)
        {
            /* a new best score of the game is saved */
            if (pair->score > bestScore)
            {
                bestScore = pair->score;
                write_var(VAR_CHUCKOLA_BEST_SCORE, bestScore);
                game_flag_set(FLAG_CHUCKOLA_NEW_BEST, 1);
            }

            /* a new record: the score label flashes */
            if (pair->score > record)
            {
                scoreLabel->flash_text();
                record = pair->score;

                /* the very first record: its text is said, then the game is left */
                if (!game_flag_get(FLAG_CHUCKOLA_RECORD_SET))
                {
                    game_flag_set(FLAG_CHUCKOLA_RECORD_SET, 1);
                    window->say(gTextChuckolaFirstRecord[gSys.lang], timeBar->icon->sprite->x + 8,
                                timeBar->icon->sprite->y - 16, 0);
                    step = ROUND_LEAVE;
                }
                else
                {
                    window->say(gTextChuckolaRecord[gSys.lang], timeBar->icon->sprite->x + 8,
                                timeBar->icon->sprite->y - 16, 0);
                    step = ROUND_SAY_SCORE;
                }
            }
            else
            {
                window->say(gTextGameOver[gSys.lang], timeBar->icon->sprite->x + 8,
                            timeBar->icon->sprite->y - 16, 0);
                step = ROUND_SAY_SCORE;
            }
        }

        /* the pair is reset while the result is told */
        pair->reset();
        break;

    case ROUND_SAY_SCORE:
        /* when the text is over, the host asks whether to play again */
        if (window->update() == 0 && scoreLabel->is_done())
        {
            window->say(gTextChuckolaAskAgain[gSys.lang], timeBar->icon->sprite->x + 8,
                        timeBar->icon->sprite->y - 16, 0);
            step = ROUND_ANSWER;
        }

        pair->reset();
        break;

    case ROUND_ANSWER:
        /* yes plays again, no or B says goodbye */
        switch (window->update())
        {
        case DIALOG_YES:
            window->close(0);
            scoreLabel->hide();
            step = ROUND_AGAIN;
            break;

        case DIALOG_NO:
        case DIALOG_CANCEL:
            window->close(0);
            scoreLabel->hide();
            step = ROUND_SAY_GOODBYE;
            break;
        }

        break;

    case ROUND_AGAIN:
        if (!scoreLabel->is_done())
            break;

        /* the score goes away, and the next round is set up */
        hide_score();
        step = ROUND_SHOW_RECORD;
        timeBar->reset();

        /* the next round starts with a score of zero */
        pair->score = 0;
        pair->catchable = 0;
        break;

    case ROUND_SAY_GOODBYE:
        if (!scoreLabel->is_done())
            break;

        /* the host says goodbye, and the score goes away */
        window->say(gTextChuckolaGoodbye[gSys.lang], timeBar->icon->sprite->x + 8,
                    timeBar->icon->sprite->y - 16, 0);
        hide_score();
        step = ROUND_LEAVE;
        break;

    case ROUND_LEAVE:
        if (window->update() != 0)
            break;

        window->close(0);

        /* the picture fades to black, and the game is left */
        wait.set(MINIGAME_FADE_FRAMES);
        new (0, "K_FA", 0) FadeTask(8, "K_FA", FADE_TO_BLACK, MINIGAME_FADE_FRAMES);
        stage = CHUCKOLA_GAME_FADE_OUT;
        break;
    }

    /* the rocks in the air are counted, so that there are not too many */
    s32 rocks = 0;
    s32 longestWait = 0;
    Chuckorok *thrower = NULL;

    MiniObj *node = objs->head;
    while (node != NULL)
    {
        MiniObj *next = node->next;

        switch (node->kind)
        {
        case CHUCKOLA_OBJ_CHUCKOROK:
        case CHUCKOLA_OBJ_CHUCKOROK_AWAY:
        {
            /* a Chuckorok steps; the one that has waited longest can throw */
            Chuckorok *chuckorok = (Chuckorok *)node;

            if (chuckorok->step(pair, turn >> 8, objs))
            {
                if (longestWait < chuckorok->idleTime)
                {
                    thrower = chuckorok;
                    longestWait = chuckorok->idleTime;
                }
            }
            else if (chuckorok->state == CHUCKOROK_CHARGE)
            {
                /* a Chuckorok that is charging a rock counts as a rock in the air */
                rocks++;
            }

            break;
        }

        case CHUCKOLA_OBJ_ROCK:
            /* a rock flies on and is counted */
            ((ChuckolaRock *)node)->step(pair, objs);
            rocks++;
            break;

        case CHUCKOLA_OBJ_TRAIL:
            MiniObj *trail = node;
            MiniObjList *list = objs;

            chuckola_trail_step(trail, list);
            break;
        }

        node = next;
    }

    /* now and then the longest waiting Chuckorok throws, if not too many rocks fly */
    if (thrower != NULL && rocks < CHUCKOLA_MAX_ROCKS && rand_between(0, 8) == 0)
    {
        u16 kind;

        /* after four hits a Barrier Mushroom is thrown instead of a rock */
        if (pair->catchable > 3)
        {
            pair->catchable -= 4;
            kind = ROCK_BARRIER_MUSHROOM;
        }
        else
        {
            kind = ROCK_THROWN;
        }

        /* the rock goes to Mario or Luigi at random */
        if (rand_between(0, 1) == 0)
            thrower->start_throw(&pair->bros[PARTY_MARIO]->pos, kind);
        else
            thrower->start_throw(&pair->bros[PARTY_LUIGI]->pos, kind);
    }

    /* the pair, the banner and the score label are updated */
    pair->update(field, objs);
    banner->update();
    scoreLabel->update();

    if (pair->mode == PAIR_PLAY)
    {
        /* a hit brother makes the clock run four times as fast for a while */
        if (pair->bros[PARTY_MARIO]->has_flag(CHUCKOLA_BRO_HIT))
        {
            pair->bros[PARTY_MARIO]->clear_flag(CHUCKOLA_BRO_HIT);
            timeBar->boostFrames += CHUCKOLA_HIT_BOOST;
        }
        else if (pair->bros[PARTY_LUIGI]->has_flag(CHUCKOLA_BRO_HIT))
        {
            pair->bros[PARTY_LUIGI]->clear_flag(CHUCKOLA_BRO_HIT);
            timeBar->boostFrames += CHUCKOLA_HIT_BOOST;
        }

        timeBar->step();
    }
    else if (pair->mode == PAIR_ENDING)
    {
        /* when the round ends, the boost is taken away */
        timeBar->boostFrames = 0;
        timeBar->step();
    }

    sprites_step_anims();
}

/* ==========================================================================
 * Placing and drawing the frame
 * ========================================================================== */

/* Places everything for the frame. The view follows the pair at half its speed; BG3 waves, by a scroll table
 * whose first row moves on. */
void ChuckolaGame::draw()
{
    /* the view is halfway between the middle of the field and the pair */
    s32 x = (this->pair->pos.x + FIELD_CENTER) / 2 - 120 * ONE_PIXEL;
    s32 z = (this->pair->pos.z + FIELD_CENTER) / 2 - 80 * ONE_PIXEL;

    /* the view stays inside the background */
    x = x > 0 ? (x > 16 * ONE_PIXEL ? 16 * ONE_PIXEL : x) : 0;
    z = z > 0 ? (z > 96 * ONE_PIXEL ? 96 * ONE_PIXEL : z) : 0;
    view->set_pos(x, z);

    /* each object is placed on the screen, relative to the view */
    for (MiniObj *obj = objs->head; obj != NULL; obj = obj->next)
    {
        obj->place_sprites(view->pixelX, view->pixelY);

        /* each kind of object gets its own depth in the picture */
        switch (obj->kind)
        {
        case CHUCKOLA_OBJ_MARIO:
        case CHUCKOLA_OBJ_LUIGI:
            obj->sprite->depth = 64;
            break;

        case CHUCKOLA_OBJ_BARRIER:
            obj->sprite->depth = 32;
            break;

        case CHUCKOLA_OBJ_LINE:
            obj->sprite->depth = 128;
            break;

        case CHUCKOLA_OBJ_CHUCKOROK:
        case CHUCKOLA_OBJ_CHUCKOROK_AWAY:
            obj->sprite->depth = 128;
            break;

        case CHUCKOLA_OBJ_ROCK:
        case CHUCKOLA_OBJ_TRAIL:
            obj->sprite->depth = 16;
            break;
        }
    }

    /* while the score is on, the label shows the pair's score */
    if (flags & CHUCKOLA_GAME_SHOW_SCORE)
        scoreLabel->set_value(this->pair->score);

    /* the wave moves on one step a frame */
    wavePhase = (wavePhase + 1) & 0xFF;

    /* the wave is a sine: its row of the scroll table moves up and down */
    s32 row = ((gSineTable[wavePhase & 0xFF] / 64) >> 4) + 16;
    gHBlankScrollRows = &scroll[row > 1 ? (row >= 32 ? 31 : row) : 1];
}

/* START goes on with the game. */
void ChuckolaGame::paused()
{
    if (gSys.keys[0].pressed & START_BUTTON)
        stage = CHUCKOLA_GAME_PLAY;
}

void ChuckolaGame::show_score()
{
    flags |= CHUCKOLA_GAME_SHOW_SCORE;
}

void ChuckolaGame::hide_score()
{
    flags &= ~CHUCKOLA_GAME_SHOW_SCORE;
}

/* Draws the sprites of the frame: sorts them, then writes them to the OAM buffer. */
void ChuckolaDrawTask::run()
{
    sprites_draw();
    gSortOamNodes(gObjLists.oamNodes, gObjLists.oamNodes + (OAM_NODE_COUNT - 1));
    gSys.oamCur = gWriteOamNodes(gObjLists.oamNodes, gSys.oamCur);
}
