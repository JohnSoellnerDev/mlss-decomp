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

struct MiniObj;
struct Timer;
struct Scroller;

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
    void place(u32 moved, u32 angle, struct Vec3 *center, u32 anim);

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
    struct ChuckolaBro *bros[2];
    struct MiniObj *line;        /* flashes when a rock bounces off it */
    struct MiniObj *barriers[2]; /* shown around a brother while he has one */

    struct Vec3 pos;
    struct Vec3 step; /* this frame's d-pad step */
    s32 angle;        /* 0-255 */
    s32 sine;
    s32 cosine;

    struct Vec3 lineStart; /* the line rocks bounce off */
    struct Vec3 lineEnd;

    u32 mode;      /* enum ChuckolaPairMode */
    s32 score;     /* Chuckoroks hit */
    s32 catchable; /* goes up with each hit, for 4 of them a Barrier Mushroom is thrown */
    s32 turnSpeed; /* of the ring of Chuckoroks, reversed each time one is hit */

    ChuckolaPair(struct MiniObjList *objList, s32 x, s32 y, s32 z);
    ~ChuckolaPair();
    void place(u32 moved);
    void update(struct ChuckolaField *field, struct MiniObjList *list);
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
    struct Vec3 velocity;
    u32 angle; /* direction, 0-255 */
    s32 time;  /* frames left before it vanishes, then those of the fade */

    ChuckolaRock(struct Vec3 *src, struct Vec3 *dst, u32 kind);
    virtual ~ChuckolaRock();
    void step(struct ChuckolaPair *pair, struct MiniObjList *objs);
    void fire(struct ChuckolaBro *bro);
    bool touches(struct ChuckolaBro *bro);
    bool try_catch(struct ChuckolaBro *bro);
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
    struct Vec3 center;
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
    struct Vec3 *target;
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

    bool step(struct ChuckolaPair *pair, u32 turn, struct MiniObjList *list);
    void orbit();
    void start_throw(struct Vec3 *target, u16 rockKind);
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
    s32 limit;            /* frames he takes: two minutes */
    s32 elapsed;          /* frames counted so far */
    s32 boostFrames;      /* while nonzero, time runs 4 times as fast */
    struct MiniObj *icon; /* the host */
    struct MiniObj *label;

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

extern const u8 gChuckorokWaitScript[];

/* The step (x, z) of a frame for each combination of the d-pad's keys, DPAD_... >> 4 */
extern const s16 gChuckolaDirectionSteps[][2];

extern const s16 gCounterSpriteRecordByLang[];

extern const u8 gChuckolaTiles[];
extern const u8 gChuckolaFieldMap[];
extern const u8 gChuckolaFloorMap[];
extern const u8 gChuckolaPalettesBright[];
extern const u8 gChuckolaPalettes[];
extern s16 (*gHBlankScrollRows)[2];

/* Places a brother at his end of the line, and turns him. After a hit he blinks and shows animation anim + 1
 * until hitTime is over. */
void ChuckolaBro::place(u32 moved, u32 angle, struct Vec3 *center, u32 anim)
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

/* Sets up the two brothers, the line between them and their barriers, hidden at first. */
ChuckolaPair::ChuckolaPair(struct MiniObjList *objList, s32 x, s32 y, s32 z)
{
    s32 i;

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

    bros[PARTY_MARIO] = new (0, "K_MA", 0) ChuckolaBro(CHUCKOLA_OBJ_MARIO, -PAIR_HALF_LENGTH, 0);
    objList->append(bros[PARTY_MARIO]);

    bros[PARTY_LUIGI] = new (0, "K_LU", 0) ChuckolaBro(CHUCKOLA_OBJ_LUIGI, PAIR_HALF_LENGTH, 1);
    objList->append(bros[PARTY_LUIGI]);

    line = new (0, "K_BO", 0) MiniObj(CHUCKOLA_OBJ_LINE);
    objList->append(line);
    line->create_sprite(4, SPRITE_CHUCKOLA_BOUNCE, 0, CHUCKOLA_ANIM_LINE, 2);
    line->sprite->hold = 1;

    for (i = 0; i < 2; i++)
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
    s32 side;
    s32 offX;
    s32 offZ;
    s32 centerX;
    s32 centerZ;

    for (side = 0; side < 2; side++)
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

    offX = cosine * PAIR_HALF_LENGTH;
    centerX = pos.x;
    lineStart.x = centerX - offX;
    offZ = sine * PAIR_HALF_LENGTH;
    centerZ = pos.z;
    lineStart.z = centerZ + offZ;
    lineEnd.x = centerX + offX;
    lineEnd.z = centerZ - offZ;
}

/* One frame of the pair: the d-pad moves it, A and B turn it (a hit of one brother turns it too), R and L
 * fire the barriers. */
void ChuckolaPair::update(struct ChuckolaField *field, struct MiniObjList *list)
{
    s32 i;
    struct KeyRecord *keys = &gSys.keys[0];
    u32 moved;
    s32 stepZ;
    u32 turn;
    s32 stepX;
    u32 dpad;
    struct ChuckolaRock *rock;

    moved = 0;
    turn = 0;
    stepZ = 0;
    stepX = 0;

    if (mode == PAIR_PLAY)
    {
        if (keys->held & DPAD_ANY)
        {
            dpad = (keys->held >> 4) & 0xF;
            stepX = gChuckolaDirectionSteps[dpad][0];
            stepZ = gChuckolaDirectionSteps[dpad][1];
        }

        if (bros[PARTY_MARIO]->hitTime + bros[PARTY_LUIGI]->hitTime > 0)
        {
            if (bros[PARTY_MARIO]->hitTime != 0)
                turn = 4;
            if (bros[PARTY_LUIGI]->hitTime != 0)
                turn -= 4;
        }
        else
        {
            if (keys->held & B_BUTTON)
                turn = 2;
            if (keys->held & A_BUTTON)
                turn -= 2;
        }

        if (stepX != 0 || stepZ != 0 || turn != 0)
            moved = 1;

        if ((keys->pressed & R_BUTTON) && bros[PARTY_MARIO]->has_flag(CHUCKOLA_BRO_BARRIER))
        {
            rock = new (0, "K_MI", 0) ChuckolaRock(&bros[PARTY_MARIO]->pos, &pos, ROCK_THROWN);
            list->append(rock);
            rock->fire(bros[PARTY_MARIO]);
        }
        else if ((keys->pressed & L_BUTTON) && bros[PARTY_LUIGI]->has_flag(CHUCKOLA_BRO_BARRIER))
        {
            rock = new (0, "K_MI", 0) ChuckolaRock(&bros[PARTY_LUIGI]->pos, &pos, ROCK_THROWN);
            list->append(rock);
            rock->fire(bros[PARTY_LUIGI]);
        }
    }

    angle = (angle + turn) & 0xFF;
    bros[PARTY_MARIO]->sine = bros[PARTY_LUIGI]->sine = sine = gSineTable[angle & 0xFF] / 64;
    bros[PARTY_MARIO]->cosine = bros[PARTY_LUIGI]->cosine = cosine = gCosineTable[angle & 0xFF] / 64;
    step.x = stepX;
    step.z = stepZ;
    field->keep_inside(&pos, &step);

    for (i = 0; i < 2; i++)
    {
        bros[i]->keep_frame();
        bros[i]->run_script();
    }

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

/* Sets up a rock or a Barrier Mushroom that flies from src towards dst. */
ChuckolaRock::ChuckolaRock(struct Vec3 *src, struct Vec3 *dst, u32 kind) : MiniObj(CHUCKOLA_OBJ_ROCK)
{
    s32 sinValue;
    s32 cosValue;

    angle = arc_tan2((dst->x - src->x) >> 8, (dst->z - src->z) >> 8) >> 8;
    sinValue = gSineTable[angle & 0xFF] / 64;
    cosValue = gCosineTable[angle & 0xFF] / 64;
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
void ChuckolaRock::step(struct ChuckolaPair *pair, struct MiniObjList *objs)
{
    struct Chuckorok *chuckorok;
    s32 dx;
    s32 dy;
    s32 distSq;
    s32 relX;
    s32 relY;
    s32 proj;
    s32 cross;
    s32 dist;
    s32 insideSegment;

    vec3_add(&pos, &velocity);
    switch (state)
    {
    case ROCK_BARRIER_MUSHROOM:
        if (!try_catch(pair->bros[PARTY_MARIO]))
            try_catch(pair->bros[PARTY_LUIGI]);
        if (--time <= 0)
            state = ROCK_VANISH;
        break;

    case ROCK_THROWN:
        dx = (pair->lineEnd.x - pair->lineStart.x) >> 8;
        dy = (pair->lineEnd.z - pair->lineStart.z) >> 8;
        distSq = dx * dx + dy * dy;
        relX = (pos.x - pair->lineStart.x) >> 8;
        relY = (pos.z - pair->lineStart.z) >> 8;

        proj = relX * dx + relY * dy;
        if (distSq < proj)
        {
            relX = (pair->lineEnd.x - pos.x) >> 8;
            relY = (pair->lineEnd.z - pos.z) >> 8;
            proj = relX * dx + relY * dy;
        }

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

        if (dist <= 3)
        {
            play_sound(SE_CHUCKOLA_BOUNCE, -1);

            time = ROCK_LIFETIME;
            sprite_set_anim(sprite, CHUCKOLA_ANIM_ROCK_BOUNCED, 0, NULL, 0);
            sprite_set_anim(pair->line->sprite, CHUCKOLA_ANIM_LINE, 0, NULL, 0);
            pair->line->sprite->endMode = ANIM_HOLD_LAST;

            dx = pair->lineEnd.x - pair->lineStart.x;
            dy = pair->lineEnd.z - pair->lineStart.z;
            proj = DIV((velocity.x * dx + velocity.z * dy) << 4, (dx * dx + dy * dy) >> 8);
            dx = (((dx * proj) >> 12) - velocity.x) << 1;
            dy = (((dy * proj) >> 12) - velocity.z) << 1;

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

            velocity.x += pair->step.x >> 1;
            velocity.z += pair->step.z >> 1;
            state = ROCK_BOUNCED;
        }
        else if (dist <= 6)
        {
            if (!touches(pair->bros[PARTY_MARIO]))
                touches(pair->bros[PARTY_LUIGI]);
        }

        if (--time <= 0)
            state = ROCK_VANISH;
        break;

    case ROCK_BOUNCED:

        for (chuckorok = (struct Chuckorok *)objs->head; chuckorok != NULL;
             chuckorok = (struct Chuckorok *)chuckorok->next)
        {
            if (chuckorok->kind == CHUCKOLA_OBJ_CHUCKOROK)
            {
                dx = (pos.x - chuckorok->pos.x) >> 8;
                dy = (pos.z - chuckorok->pos.z) >> 8;
                distSq = dx * dx + dy * dy;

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

        for (chuckorok = (struct Chuckorok *)objs->head; chuckorok != NULL;
             chuckorok = (struct Chuckorok *)chuckorok->next)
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
void ChuckolaRock::fire(struct ChuckolaBro *bro)
{
    s32 distance;

    bro->clear_flag(CHUCKOLA_BRO_BARRIER);
    play_sound(SE_CHUCKOLA_FIRE, -1);
    time = ROCK_LIFETIME;
    sprite_set_anim(sprite, CHUCKOLA_ANIM_ROCK_FIRED, 0, NULL, 0);
    distance = bro->distance;
    velocity.x = -distance * (bro->cosine >> 3);
    velocity.z = distance * (bro->sine >> 3);

    state = ROCK_FIRED;
}

/* A rock against a brother: within 7 px it hits him, or fires his barrier. Returns whether it touched him. */
bool ChuckolaRock::touches(struct ChuckolaBro *bro)
{
    s32 dx;
    s32 dz;

    if (bro->hitTime == 0)
    {
        dx = pos.x - bro->pos.x;
        dz = pos.z - bro->pos.z;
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
bool ChuckolaRock::try_catch(struct ChuckolaBro *bro)
{
    s32 dx;
    s32 dz;

    if (bro->has_flag(CHUCKOLA_BRO_BARRIER))
        return false;

    dx = pos.x - bro->pos.x;
    dz = pos.z - bro->pos.z;
    if (((dx * dx + dz * dz) >> 8) >= ((12 * 12) << 8))
        return false;

    play_sound(SE_CHUCKOLA_BARRIER, -1);
    bro->set_flag(CHUCKOLA_BRO_BARRIER);
    state = ROCK_HIT;

    return true;
}

/* Sets up a Chuckorok: it comes in from twice the radius of its orbit, over moveTime + 60 frames. */
Chuckorok::Chuckorok(s32 centerX, s32 centerZ, s32 angle, u32 radiusX, u32 radiusZ, s32 moveTime)
    : MiniObj(CHUCKOLA_OBJ_CHUCKOROK)
{
    s32 orbitX;
    s32 orbitZ;
    s32 startX;
    s32 startZ;
    struct Sprite *sprite;

    create_sprite(4, SPRITE_CHUCKOLA_BOUNCE, 0, CHUCKOROK_ANIM_THROW, 2);
    this->sprite->hold = 1;
    sprite = this->sprite;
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
    startX = centerX + (((gSineTable[angle & 0xFF] / 64) * radiusX) << 1);
    startZ = (((gCosineTable[angle & 0xFF] / 64) * radiusZ) << 1) + centerZ;
    set_pos(startX, 0, startZ);

    orbitX = centerX + (gSineTable[angle & 0xFF] / 64) * radiusX;
    orbitZ = (gCosineTable[angle & 0xFF] / 64) * radiusZ + centerZ;
    move_to(orbitX, 0, orbitZ, moveTime + 60, MOVE_EASED);
    set_script(gChuckorokWaitScript);

    state = CHUCKOROK_APPEAR;
}

Chuckorok::~Chuckorok() {}

/* One frame of a Chuckorok, which always looks at the pair. Returns whether it is free to throw something. */
bool Chuckorok::step(struct ChuckolaPair *pair, u32 turn, struct MiniObjList *list)
{
    struct ChuckolaRock *rock;
    struct Sprite *sprite;
    s32 scale;

    angle = (turn + baseAngle) & 0xFF;
    keep_frame();
    run_script();
    switch (state)
    {
    case CHUCKOROK_APPEAR:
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
            scale = smoothstep_lerp(0x200, 0x100, 60, stateTimer);
            sprite = this->sprite;
            sprite->scaleY = scale;
            sprite->scaleX = scale;
            stateTimer++;
        }
        break;

    case CHUCKOROK_ORBIT:
        if (pair->mode == PAIR_ENDING)
        {
            state = CHUCKOROK_FADE_OUT;
            kind = CHUCKOLA_OBJ_CHUCKOROK_AWAY;
        }
        else if (pair->mode != PAIR_CHUCKOROKS_STOP)
        {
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

        if (pair->mode != PAIR_CHUCKOROKS_STOP)
            orbit();
        if (++stateTimer >= 30)
        {
            rock = new (0, "K_MI", 0) ChuckolaRock(&pos, target, rockKind);
            list->append(rock);

            if (hits > 1)
            {
                rock->set_pos(pos.x + (rock->velocity.x << 3), 0, pos.z + (rock->velocity.z << 3));
                sprite_set_anim(this->sprite, CHUCKOROK_ANIM_HURT_THROW, 0, NULL, 0);
            }
            else
            {
                rock->set_pos(pos.x + (rock->velocity.x << 4), 0, pos.z + (rock->velocity.z << 4));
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
        play_sound(SE_CHUCKOROK_HIT, -1);
        pair->turnSpeed = -pair->turnSpeed;
        pair->score++;
        pair->catchable++;

        if (hits > 1)
            sprite_set_anim(this->sprite, CHUCKOROK_ANIM_HURT_HIT, 0, NULL, 0);
        else
            sprite_set_anim(this->sprite, CHUCKOROK_ANIM_HIT, 0, NULL, 0);
        move_to(center.x + gSineTable[angle & 0xFF] / 64 * radiusX * 2, 0,
                center.z + gCosineTable[angle & 0xFF] / 64 * radiusZ * 2, 60, MOVE_STEADY);
        state = CHUCKOROK_KNOCKED;
        hits++;
        /* fall through */

    case CHUCKOROK_KNOCKED:
        if (++hitTimer >= 60)
        {
            stateTimer = 0;
            hide();
            state = CHUCKOROK_GONE;
        }
        else if ((hitTimer & 7) == 1)
        {
            list->append(new (1, "K_SM", 0) ChuckolaTrail(&pos, (gSineTable[angle & 0xFF] / 64) << 3,
                                                          (gCosineTable[angle & 0xFF] / 64) << 3));
        }
        break;

    case CHUCKOROK_FADE_OUT:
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

        idleTime = rand_between(0, 128);
        show();

        if (hits > 1)
            sprite_set_anim(this->sprite, CHUCKOROK_ANIM_HURT_THROW, 0, NULL, 0);
        else
            sprite_set_anim(this->sprite, CHUCKOROK_ANIM_THROW, 0, NULL, 0);
        this->sprite->hold = 1;
        set_pos(center.x + gSineTable[angle & 0xFF] / 64 * radiusX * 2, 0,
                center.z + gCosineTable[angle & 0xFF] / 64 * radiusZ * 2);
        move_to(center.x + gSineTable[angle & 0xFF] / 64 * radiusX, 0,
                center.z + gCosineTable[angle & 0xFF] / 64 * radiusZ, 60, MOVE_EASED);

        state = CHUCKOROK_APPEAR;
        break;
    }

    this->sprite->rotation = arc_tan2(((pair->pos.z - pos.z) << 8) >> 16, ((pair->pos.x - pos.x) << 8) >> 16);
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
void Chuckorok::start_throw(struct Vec3 *target, u16 rockKind)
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

ChuckolaTrail::ChuckolaTrail(struct Vec3 *pos, s32 offX, s32 offZ) : MiniObj(CHUCKOLA_OBJ_TRAIL)
{
    create_sprite(3, SPRITE_CHUCKOLA_TRAIL, 0, 0, 2);
    sprite->endMode = ANIM_HOLD_LAST;
    set_pos(pos->x - offX, pos->y, pos->z - offZ);
}

ChuckolaTrail::~ChuckolaTrail() {}

/* The trail vanishes once its animation is over. */
void chuckola_trail_step(struct MiniObj *trail, struct MiniObjList *list)
{
    if (trail->sprite->hold)
    {
        list->unlink(trail);
        delete trail;
    }
}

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

        icon->pos.x = lerp_step(TIME_BAR_START, TIME_BAR_END, limit, elapsed);
    }
    else
    {
        icon->anim = TIME_BAR_ANIM_WALK;
    }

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

/* Moves pos by vel but not over the edge of the field. A step straight against a cut corner turns to go along
 * it; if that does not work either, the edge stops it. */
void ChuckolaField::keep_inside(struct Vec3 *pos, struct Vec3 *vel)
{
    s32 turned;
    s32 x, y;
    s32 dx, dy;
    s32 d;

    turned = 0;
    for (;;)
    {
        x = pos->x + vel->x;
        y = pos->z + vel->z;

        if (vel->x < 0 && vel->z == 0)
        {
            if (y < CORNER_LOW)
            {
                if (x < CORNER_LOW)
                {
                    dx = x - FIELD_LOW;
                    dy = pos->z - FIELD_LOW;
                    if (dx + dy < CORNER_SIZE - 1)
                    {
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

    if (x < FIELD_LOW)
        x = FIELD_LOW;
    if (x >= FIELD_HIGH)
        x = FIELD_HIGH - 1;
    if (y < FIELD_LOW)
        y = FIELD_LOW;
    if (y >= FIELD_HIGH)
        y = FIELD_HIGH - 1;

    pos->x = x;
    pos->z = y;
}

ChuckolaField::ChuckolaField() {}

ChuckolaField::~ChuckolaField() {}

ChuckolaGame::ChuckolaGame(u8 prio, const char *tag) : Task(prio, tag)
{
    u16 slots;
    struct ChuckolaDrawTask *task;
    s32 i;

    wait.set(MINIGAME_FADE_FRAMES);
    new (0, "K_FA", 0) FadeTask(8, "K_FA", FADE_FROM_BLACK, MINIGAME_FADE_FRAMES);

    stage = CHUCKOLA_GAME_START;
    step = 0;
    stepTime = 0;
    record = 0;
    flags = 0;
    wavePhase = 0;
    turn = 0;
    bestScore = CHUCKOLA_FIRST_RECORD;

    game_flag_set(FLAG_CHUCKOLA_NEW_BEST, 0);
    write_var(VAR_CHUCKOLA_BEST_SCORE, 0);
    record = read_var(VAR_CHUCKOLA_RECORD);
    if (record < CHUCKOLA_FIRST_RECORD)
        record = CHUCKOLA_FIRST_RECORD;

    if (!game_flag_get(FLAG_CHUCKOLA_VISITED))
    {
        game_flag_set(FLAG_CHUCKOLA_VISITED, 1);
        flags |= CHUCKOLA_GAME_OFFER_TUTORIAL | CHUCKOLA_GAME_FIRST_TIME;
    }

    if (game_flag_get(FLAG_CHUCKOLA_RECORD_SET))
        flags |= CHUCKOLA_GAME_RECORD_SET;

    sprite_load_tiles(4, SPRITE_CHUCKOLA_BOUNCE, -1, 1);
    sprite_load_tile_map(4, SPRITE_CHUCKOLA_BOUNCE, -1, 1);
    obj_palettes_load(4, SPRITE_CHUCKOLA_BOUNCE, 0, 0, 0, &slots, -1);
    sprite_load_tiles(3, SPRITE_CHUCKOLA_TRAIL, -1, 1);
    sprite_load_tile_map(3, SPRITE_CHUCKOLA_TRAIL, -1, 1);
    obj_palettes_load(3, SPRITE_CHUCKOLA_TRAIL_COLORS, 0, 0, 0, &slots, -1);

    objs = new (0, "K_LS", 0) MiniObjList();
    window = new (0, "K_MS", 0) DialogWindow(1, 2, 23, 13);
    window->set_sound(SE_CHUCKOLA_TALK);

    struct ChuckolaDrawTask *drawTask = new (0, "K_DR", 0) ChuckolaDrawTask(8, "K_DR");
    task = drawTask;

    this->drawTask = task;
    task->parent = this;

    banner = new (0, "K_ST", 0) Banner();
    field = new (0, "K_RU", 0) ChuckolaField();
    timeBar = new (0, "K_TI", 0) TimeBar();
    scoreLabel = new (0, "K_SC", 0) NumberLabel();

    vram_load_packed(gChuckolaTiles, BG_TILES(0, 0));
    vram_load_packed(gChuckolaFieldMap, BG_MAP(14));
    vram_load_packed(gChuckolaFloorMap, BG_MAP(15));

    if (gSys.gbPlayer == 1)
        vram_load_packed(gChuckolaPalettesBright, BG_PALETTE(0));
    else
        vram_load_packed(gChuckolaPalettes, BG_PALETTE(0));

    REG_BUF_BG2CNT = BGCNT_PRIORITY(2) | BGCNT_SCREENBASE(14) | BGCNT_WRAP;
    REG_BUF_BG3CNT = BGCNT_PRIORITY(3) | BGCNT_SCREENBASE(15) | BGCNT_WRAP;
    REG_BUF_DISPCNT = DISPCNT_OBJ_1D_MAP | DISPCNT_BG1_ON | DISPCNT_BG2_ON | DISPCNT_BG3_ON | DISPCNT_OBJ_ON;
    pair = new (0, "K_PC", 0) ChuckolaPair(objs, FIELD_CENTER, 0, FIELD_CENTER);
    view = new (0, "K_SC", 0) Scroller(4);
    draw();

    for (i = 0; i < 256; i++)
    {
        s32 value = gSineTable[(i * 8) & 0xFF];
        s32 sine;

        if (value < 0)
            value += 63;
        sine = value >> 6;
        value = gCosineTable[(i * 8) & 0xFF] / 64;
        scroll[i][0] = (value >> 6) + 8;
        scroll[i][1] = (sine >> 7) + 48;
    }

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

/* One frame of Chuckola Bounce. */
void ChuckolaGame::run()
{
    rand_between(0, 2);

    switch (stage)
    {
    case CHUCKOLA_GAME_START:
        gSys.palMask = -1;
        music_play(0, SONG_MINIGAME, -1);
        stage = CHUCKOLA_GAME_FADE_IN;

    case CHUCKOLA_GAME_FADE_IN:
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
        palette_fill(0);
        music_stop(0);
        write_var(VAR_CHUCKOLA_RECORD, record);
        REG_BUF_BLDCNT = 0;
        REG_BUF_BLDY = 0;

        delete this;

        return;
    }

    view->apply();
    draw();
}

/* The talk before the game: welcome, then the question whether to play, to practice or to leave. */
void ChuckolaGame::menu()
{
    struct DialogSpot spot;
    u32 flags;

    spot.x = timeBar->icon->sprite->x;
    spot.y = timeBar->icon->sprite->y - 24;
    flags = 0;

    switch (step)
    {
    case CHUCKOLA_MENU_ASK:
        if (++stepTime < 60)
            break;

        pair->mode = PAIR_NO_INPUT;

        if (this->flags & CHUCKOLA_GAME_FIRST_TIME)
        {
            window->say(gTextChuckolaWelcome[gSys.lang], spot.x, spot.y, flags);
            step = CHUCKOLA_MENU_WELCOME;
            break;
        }

        if (this->flags & CHUCKOLA_GAME_RECORD_SET)
        {
            window->say(gTextChuckolaAsk[gSys.lang], spot.x, spot.y, flags);
        }
        else
        {
            window->say(gTextChuckolaFirstAsk[gSys.lang], spot.x, spot.y, flags);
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
        wait.set(MINIGAME_FADE_FRAMES);
        new (0, "K_FA", 0) FadeTask(8, "K_FA", FADE_TO_BLACK, MINIGAME_FADE_FRAMES);
        stage = CHUCKOLA_GAME_FADE_OUT;
        break;
    }

    pair->update(field, objs);
    sprites_step_anims();
}

/* The tutorial: the host explains the rocks, the Barrier Mushroom and the barrier, one after the other. */
void ChuckolaGame::tutorial()
{
    struct DialogSpot spot;
    u32 flags;
    struct MiniObj *node;
    struct MiniObj *next;

    spot.x = timeBar->icon->sprite->x;
    spot.y = timeBar->icon->sprite->y - 24;
    flags = 0;

    switch (step)
    {
    case LESSON_CHUCKOROKS_ENTER:
        turn = 0;

        if (objs->count_kind(CHUCKOLA_OBJ_CHUCKOROK) == CHUCKOROKS)
        {
            if (++stepTime <= 70)
                break;

            stepTime = 0;
            window->say(gTextChuckolaChuckoroks[gSys.lang], spot.x, spot.y, flags);
            step = LESSON_ROCK_THROWN;
        }
        else
        {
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
        chuckoroks[5]->start_throw(&pair->pos, ROCK_THROWN);
        step = LESSON_ROCK_STOPS;
        break;

    case LESSON_ROCK_STOPS:
        if (++stepTime <= 60)
            break;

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
        if (objs->count_kind(CHUCKOLA_OBJ_CHUCKOROK) >= CHUCKOROKS)
            break;

        stepTime = 0;
        step = LESSON_MUSHROOM_THROWN;
        break;

    case LESSON_MUSHROOM_THROWN:
        if (++stepTime <= 60)
            break;

        stepTime = 0;
        chuckoroks[4]->start_throw(&pair->bros[PARTY_MARIO]->pos, ROCK_BARRIER_MUSHROOM);
        step = LESSON_MUSHROOM_STOPS;
        break;

    case LESSON_MUSHROOM_STOPS:
        if (++stepTime <= 60)
            break;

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
        window->say(gTextChuckolaBarrierOff[gSys.lang], spot.x, spot.y, flags);
        step = LESSON_BARRIER_OFF_TEXT;
        break;

    case LESSON_BARRIER_OFF_TEXT:
        if (window->update() != 0)
            break;

        window->close(0);
        window->say(gTextChuckolaHowMany[gSys.lang], spot.x, spot.y, flags);
        pair->mode = PAIR_ENDING;
        step = LESSON_OVER;
        break;

    case LESSON_OVER:
        if (window->update() != 0)
            break;
        if (objs->count_kind(CHUCKOLA_OBJ_CHUCKOROK_AWAY) != 0)
            break;

        pair->score = 0;
        window->close(0);
        step = CHUCKOLA_MENU_ASK;
        stage = CHUCKOLA_GAME_MENU;
        break;
    }

    if (!(this->flags & CHUCKOLA_GAME_HOLD))
    {
        node = objs->head;
        while (node != NULL)
        {
            next = node->next;

            switch (node->kind)
            {
            case CHUCKOLA_OBJ_CHUCKOROK:
            case CHUCKOLA_OBJ_CHUCKOROK_AWAY:
                ((struct Chuckorok *)node)->step(pair, 0, objs);
                break;
            case CHUCKOLA_OBJ_ROCK:
                ((struct ChuckolaRock *)node)->step(pair, objs);
                break;
            case CHUCKOLA_OBJ_TRAIL:

                struct MiniObj *trail = node;
                struct MiniObjList *list = objs;
                chuckola_trail_step(trail, list);

                break;
            }

            node = next;
        }
    }

    pair->update(field, objs);
    sprites_step_anims();
}

/* One round: first the record is shown, then the Chuckoroks come in and throw until the time is over. At the
 * end the host tells the result and asks whether to play again. */
void ChuckolaGame::play()
{
    s32 rocks;
    s32 longestWait;
    struct Chuckorok *thrower;
    struct MiniObj *node;
    struct MiniObj *next;
    u16 kind;

    switch (step)
    {
    case ROUND_SHOW_RECORD:
        turn = 0;
        stepTime = 0;
        pair->mode = PAIR_NO_INPUT;
        scoreLabel->show(1);

        step = ROUND_RECORD_SHOWN;

    case ROUND_RECORD_SHOWN:
        scoreLabel->set_value(record);
        if (!scoreLabel->is_done())
            break;

        wait.set(30);
        step = ROUND_HIDE_RECORD;
        break;

    case ROUND_HIDE_RECORD:
        if (!wait.tick())
            break;

        scoreLabel->hide();
        step = ROUND_SHOW_SCORE;
        break;

    case ROUND_SHOW_SCORE:
        if (!scoreLabel->is_done())
            break;

        show_score();
        scoreLabel->set_value(0);
        scoreLabel->show(0);
        step = ROUND_CHUCKOROKS_ENTER;
        break;

    case ROUND_CHUCKOROKS_ENTER:
        if (objs->count_kind(CHUCKOLA_OBJ_CHUCKOROK) == CHUCKOROKS)
        {
            pair->mode = PAIR_PLAY;
            if (++stepTime <= 40)
                break;

            stepTime = 0;
            banner->show_level(0);
            step = ROUND_PLAY;
        }
        else
        {
            objs->append(new (0, "K_SE", 0)
                             Chuckorok(FIELD_CENTER, FIELD_CENTER, (stepTime << 8) / CHUCKOROKS,
                                       ORBIT_RADIUS_X, ORBIT_RADIUS_Z, CHUCKOROKS - stepTime));
            stepTime++;
        }
        break;

    case ROUND_PLAY:
        turn = (turn + pair->turnSpeed) & 0xFFFF;

        if (timeBar->is_over())
        {
            pair->mode = PAIR_ENDING;
            step = ROUND_TIME_OVER;
            stepTime = 0;
        }
        break;

    case ROUND_TIME_OVER:
        if (++stepTime > 120)
        {
            if (pair->score > bestScore)
            {
                bestScore = pair->score;
                write_var(VAR_CHUCKOLA_BEST_SCORE, bestScore);
                game_flag_set(FLAG_CHUCKOLA_NEW_BEST, 1);
            }

            if (pair->score > record)
            {
                scoreLabel->flash_text();
                record = pair->score;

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

        pair->reset();

        break;

    case ROUND_SAY_SCORE:
        if (window->update() == 0 && scoreLabel->is_done())
        {
            window->say(gTextChuckolaAskAgain[gSys.lang], timeBar->icon->sprite->x + 8,
                        timeBar->icon->sprite->y - 16, 0);
            step = ROUND_ANSWER;
        }

        pair->reset();

        break;

    case ROUND_ANSWER:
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

        hide_score();
        step = ROUND_SHOW_RECORD;
        timeBar->reset();

        pair->score = 0;
        pair->catchable = 0;
        break;

    case ROUND_SAY_GOODBYE:
        if (!scoreLabel->is_done())
            break;

        window->say(gTextChuckolaGoodbye[gSys.lang], timeBar->icon->sprite->x + 8,
                    timeBar->icon->sprite->y - 16, 0);
        hide_score();
        step = ROUND_LEAVE;
        break;

    case ROUND_LEAVE:
        if (window->update() != 0)
            break;

        window->close(0);
        wait.set(MINIGAME_FADE_FRAMES);
        new (0, "K_FA", 0) FadeTask(8, "K_FA", FADE_TO_BLACK, MINIGAME_FADE_FRAMES);
        stage = CHUCKOLA_GAME_FADE_OUT;
        break;
    }

    rocks = 0;
    longestWait = 0;
    thrower = NULL;
    node = objs->head;
    while (node != NULL)
    {
        next = node->next;

        switch (node->kind)
        {
        case CHUCKOLA_OBJ_CHUCKOROK:
        case CHUCKOLA_OBJ_CHUCKOROK_AWAY:
        {
            struct Chuckorok *chuckorok = (struct Chuckorok *)node;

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
                rocks++;
            }
            break;
        }

        case CHUCKOLA_OBJ_ROCK:
            ((struct ChuckolaRock *)node)->step(pair, objs);
            rocks++;
            break;

        case CHUCKOLA_OBJ_TRAIL:

            struct MiniObj *trail = node;
            struct MiniObjList *list = objs;
            chuckola_trail_step(trail, list);

            break;
        }

        node = next;
    }

    if (thrower != NULL && rocks < CHUCKOLA_MAX_ROCKS && rand_between(0, 8) == 0)
    {
        if (pair->catchable > 3)
        {
            pair->catchable -= 4;
            kind = ROCK_BARRIER_MUSHROOM;
        }
        else
        {
            kind = ROCK_THROWN;
        }

        if (rand_between(0, 1) == 0)
            thrower->start_throw(&pair->bros[PARTY_MARIO]->pos, kind);
        else
            thrower->start_throw(&pair->bros[PARTY_LUIGI]->pos, kind);
    }

    pair->update(field, objs);
    banner->update();
    scoreLabel->update();
    if (pair->mode == PAIR_PLAY)
    {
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
        timeBar->boostFrames = 0;
        timeBar->step();
    }

    sprites_step_anims();
}

/* Places everything for the frame. The view follows the pair at half its speed; BG3 waves, by a scroll table
 * whose first row moves on. */
void ChuckolaGame::draw()
{
    struct ChuckolaPair *pair = this->pair;
    s32 x = (pair->pos.x + FIELD_CENTER) / 2 - 120 * ONE_PIXEL;
    s32 z = (pair->pos.z + FIELD_CENTER) / 2 - 80 * ONE_PIXEL;
    struct MiniObj *obj;
    s32 row;

    x = x > 0 ? (x > 16 * ONE_PIXEL ? 16 * ONE_PIXEL : x) : 0;
    z = z > 0 ? (z > 96 * ONE_PIXEL ? 96 * ONE_PIXEL : z) : 0;
    view->set_pos(x, z);

    for (obj = objs->head; obj != NULL; obj = obj->next)
    {
        obj->place_sprites(view->pixelX, view->pixelY);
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

    if (flags & CHUCKOLA_GAME_SHOW_SCORE)
        scoreLabel->set_value(this->pair->score);

    wavePhase = (wavePhase + 1) & 0xFF;
    row = ((gSineTable[wavePhase & 0xFF] / 64) >> 4) + 16;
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
