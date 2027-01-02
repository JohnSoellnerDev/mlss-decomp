/* The Gunner Guy, the Boo and the Magikoopa on the map. */

#include "global.h"
#include "agb/libagbsyscall.h"
#include "field/enemies/enemy_base.h"
#include "field/enemies/gunner_guy_boo_magikoopa.h"
#include "field/enemies/troopea_and_others.h"
#include "field/obj_state.h"
#include "field/obj_tween.h"
#include "gfx/sprite.h"
#include "math/mt19937.h"
#include "script/conditions.h"
#include "script/script_vars.h"
#include "struct/box.h"
#include "struct/enemy_params.h"
#include "struct/field_obj.h"
#include "struct/map_units.h"
#include "struct/room.h"
#include "struct/sensor.h"
#include "struct/sprite.h"
#include "system/interwork_glue.h"
#include "system/ram_routines.h"

/* FieldObjAi flag of a Boo: the tween that shows or hides it has been started */
#define BOO_SCALING(ai) ((ai)->bit2)

/* FieldObjAi flags of a Magikoopa's spell: it has shrunk as far as it goes, and the bro has been out of its
 * reach, so that it aims at him again when he is back */
#define SPELL_NARROWEST(ai) ((ai)->bit2)
#define SPELL_LOWEST(ai)    ((ai)->bit3)
#define SPELL_MAY_REAIM(ai) ((ai)->bit4)

/* The room in which it does not shoot at once */
#define ROOM_GUNNER_GUY_WAITS 0x197

/* The first picture of the four of a pose (FieldObj::set_dir_anim) */
enum BooPose
{
    BOO_FLOATS = 0,
    BOO_HIDES_FACE = 4
};

enum MagikoopaPose
{
    MAGIKOOPA_RAISES_WAND = 4,
    MAGIKOOPA_SWINGS_WAND = 8,
    MAGIKOOPA_HOLDS_WAND = 12
};

enum SpellAnim
{
    SPELL_ANIM_FLIES = 12,
    SPELL_ANIM_FAILS
};

/* FieldObjAi.timer of a Magikoopa that casts a spell (magikoopa_wave_wand, then magikoopa_run_spell) */
enum CastPhase
{
    CAST_RAISES_WAND, /* also what magikoopa_play_cast shows */
    CAST_SWINGS_WAND,
    CAST_HOLDS_WAND, /* until the spell leaves the wand */
    SPELL_RISES,
    SPELL_AIMS, /* these two in every frame: the spell follows the bro */
    SPELL_FOLLOWS,
    SPELL_FLIES_STRAIGHT,
    SPELL_FAILS = 0x400,
    SPELL_FAILED
};

/* Below this scale the spell stops shrinking and ends */
#define SPELL_LAST_SCALE Q8(0.625)

static void gunner_guy_run(Room *room, Enemy *enemy);
static void gunner_guy_watch(Room *room, Enemy *enemy, EnemySteps *steps);
static void gunner_guy_start_shot(Room *room, Enemy *enemy, EnemySteps *steps);
static void gunner_guy_shoot(Room *room, Enemy *enemy, EnemySteps *steps);
static void gunner_guy_after_shot(Room *room, Enemy *enemy, EnemySteps *steps);
static void gunner_guy_start_follow(Room *room, Enemy *enemy, EnemySteps *steps);
static void gunner_guy_follow_bro(Room *room, Enemy *enemy, EnemySteps *steps);

static void gunner_shot_start_straight(Room *room, Enemy *shot, EnemySteps *steps);
static void gunner_shot_fly(Room *room, Enemy *shot, EnemySteps *steps);
static void gunner_shot_start_drop(Room *room, Enemy *shot, EnemySteps *steps);
static void gunner_shot_drop(Room *room, Enemy *shot, EnemySteps *steps);
static void gunner_shot_roll(Room *room, Enemy *shot, EnemySteps *steps);
static void gunner_shot_hide(FieldObj *shot);
static void gunner_guy_load_params(Enemy *enemy);
static void gunner_guy_rest(FieldObj *enemy, EnemySteps *steps);
static void gunner_shot_init(FieldObj *shot);
static void gunner_shot_launch(EnemyBody *shot, u8 kind);
static bool gunner_guy_bro_beside(FieldObj *enemy, FieldObj *bro);

static bool boo_is_seen(FieldObj *boo, FieldObj *bro);
static void boo_hide_face(Room *room, Enemy *enemy, EnemySteps *steps);
static void boo_hide_face_wait(Room *room, Enemy *enemy, EnemySteps *steps);
static void boo_start_chase(Room *room, Enemy *enemy, EnemySteps *steps);
static void boo_play_pose(FieldObj *enemy, u8 pose);
static bool boo_bro_faces_quadrant(FieldObj *bro, s32 pastFirst, s32 beforeLast, u8 ahead, u8 first, u8 last);
static void boo_change_visibility(FieldObj *enemy, u8 vanishes);

static void magikoopa_wave_wand(Room *room, Enemy *enemy, EnemySteps *steps);
static void magikoopa_run_spell(Room *room, Enemy *enemy, EnemySteps *steps);
static void magikoopa_play_cast(Room *room, FieldObj *enemy, u16 phase, u8 turns);
static void magikoopa_place_spell(Enemy *enemy, u8 flies);
static u32 spell_box_depth(s16 scale);
static u32 spell_box_height(s16 scale);
static u32 spell_box_width(s16 scale);
static bool magikoopa_sees(FieldObj *enemy, FieldObj *bro);
static s16 spell_scale(s8 kind);

/* Sets up a Gunner Guy and its shot. It stays where it is and watches for the bros. */
void gunner_guy_start(Room *room, Enemy *enemy)
{
    FieldObj *shot = enemy->body;

    enemy->startsWithBody = 1;

    /* with its gun pointing down it has a box of its own */
    if (enemy->sprite->anim == GUN_DOWN)
    {
        enemy->boxWidth = 10 * ONE_PIXEL;
        enemy->boxHeight = 16 * ONE_PIXEL;
        enemy->boxDepth = 10 * ONE_PIXEL;
    }

    gunner_guy_load_params(enemy);
    enemy->state = OBJ_STATE_PLAY;
    enemy->hidesBodyForBattle = 1;
    gunner_shot_init(shot);

    Sprite *sprite = enemy->sprite;
    const GunnerGuySensor *sensor = enemy->ai.tables[AI_SENSOR];
    s32 flipX = sensor->flipX;
    sprite->flipX = flipX;

    enemy->ai.hopHeight = enemy->sprite->anim;
    enemy->ai.homeX = enemy->posX;
    enemy->ai.homeY = enemy->posY;
    enemy->ai.index = rand_below(4, mt19937_next());

    FieldObjAi *shotAi = &shot->ai;
    shotAi->steps.now = NULL;
    enemy->ai.state = gunner_guy_run;
    enemy->ai.steps.now = gunner_guy_watch;

    /* in this room it waits a quarter of a second first */
    if (room->room == ROOM_GUNNER_GUY_WAITS)
    {
        enemy->ai.waitTimer = 15;
        enemy->ai.steps.now = enemy_wait;
        enemy->ai.steps.afterWait = gunner_guy_watch;
    }
}

/* ==========================================================================
 * Gunner Guys: the cannon, its shots and the bro
 * ========================================================================== */

/* The Gunner Guy and its shot run at the same time. */
static void gunner_guy_run(Room *room, Enemy *enemy)
{
    FieldObj *shot = enemy->body;
    FieldObjAi *ai = &enemy->ai;
    FieldObjAi *shotAi = &shot->ai;

    ai->steps.now(room, enemy, &ai->steps);
    if (shotAi->steps.now == NULL)
        return;

    shotAi->steps.now(room, (Enemy *)shot, &shotAi->steps);

    if (!shot->stop_at_tiles() && !shot->disabled && shot->active &&
        enemy_body_blocked(room, shot, shot->posX, shot->posY, shot->posZ + shot->zOffset, 1, 0) == 0)
    {
        return;
    }

    shotAi->steps.now = NULL;
    shot->stoppedByTiles = 1;
    gunner_shot_hide(shot);
    gunner_guy_rest(enemy, &ai->steps);
}

/* Beside the cannon it would miss the bro, so it moves after them; else it shoots. */
static void gunner_guy_watch(Room *room, Enemy *enemy, EnemySteps *steps)
{
    s16 unusedBox[BOX_SIZE];
    u8 broIndex;

    if (room->find_able_bro(&broIndex))
    {
        Bro *bro = *(room->bros + broIndex);

        if (gunner_guy_bro_beside(enemy, bro))
        {
            steps->now = gunner_guy_start_follow;
            return;
        }

        u8 other = !broIndex;

        broIndex = other;
        bro = *(room->bros + broIndex);
        if (bro->active & bro->meetsEnemies && gunner_guy_bro_beside(enemy, bro))
        {
            steps->now = gunner_guy_start_follow;
            return;
        }

        if (enemy->body->ai.steps.now == 0)
            steps->now = gunner_guy_start_shot;
    }
}

static void gunner_guy_start_shot(Room *room, Enemy *enemy, EnemySteps *steps)
{
    FieldObjAi *ai = &enemy->ai;
    FieldObjWander *wander = &ai->params.wander;

    enemy->sprite->endMode = ANIM_HOLD_LAST;
    enemy->sprite->animSpeed = *(wander->animSpeed + rand_below(4, mt19937_next()));

    switch (ai->hopHeight)
    {
    case GUN_SIDEWAYS:
        sprite_set_anim(enemy->sprite, GUNNER_GUY_ANIM_SHOOT_SIDEWAYS, -1, NULL, 0);
        break;
    case GUN_DOWN:
        sprite_set_anim(enemy->sprite, GUNNER_GUY_ANIM_SHOOT_DOWN, -1, NULL, 0);
        break;
    }

    sprite_step_anim(enemy->sprite);
    ai->index = rand_below(4, mt19937_next());
    steps->now = gunner_guy_shoot;
}

/* A quarter of the shots drop out of the barrel and roll. */
static void gunner_guy_shoot(Room *room, Enemy *enemy, EnemySteps *steps)
{
    EnemyBody *shot = enemy->body;

    if (enemy->sprite->animTime >= 224)
    {
        enemy->state = OBJ_STATE_STILL;
        enemy->allowsActions = 0;
        shot->disabled = 0;

        u32 random = mt19937_next();
        if (rand_below(1000, random) >= 250)
        {
            gunner_shot_launch(shot, 1);
            shot->ai.steps.now = gunner_shot_start_straight;
        }
        else
        {
            gunner_shot_launch(shot, 0);
            shot->ai.steps.now = gunner_shot_start_drop;
        }

        steps->now = gunner_guy_after_shot;
    }
}

static void gunner_guy_after_shot(Room *room, Enemy *enemy, EnemySteps *steps)
{
    if (enemy->body == NULL)
    {
        steps->now = gunner_guy_watch;
    }
    else
    {
        u8 broIndex;

        room->find_able_bro(&broIndex);

        if (!gunner_guy_bro_beside(enemy, *(room->entries + broIndex)))
        {
            broIndex = broIndex == 0;
            if (!gunner_guy_bro_beside(enemy, *(room->entries + broIndex)))
                return;
        }

        steps->now = gunner_guy_start_follow;
    }
}

static void gunner_guy_start_follow(Room *room, Enemy *enemy, EnemySteps *steps)
{
    switch (enemy->ai.hopHeight)
    {
    case GUN_SIDEWAYS:
        sprite_set_anim(enemy->sprite, GUNNER_GUY_ANIM_FOLLOW_SIDEWAYS, -1, NULL, 0);
        break;
    case GUN_DOWN:
        sprite_set_anim(enemy->sprite, GUNNER_GUY_ANIM_FOLLOW_DOWN, -1, NULL, 0);
        break;
    }

    enemy->state = OBJ_STATE_PLAY;
    steps->now = gunner_guy_follow_bro;
}

/* Along the axis on which it does not shoot */
static void gunner_guy_follow_bro(Room *room, Enemy *enemy, EnemySteps *steps)
{
    s16 unusedBox[BOX_SIZE];
    u8 broIndex;
    FieldObjAi *ai = &enemy->ai;
    FieldObjWander *wander = &ai->params.wander;

    /* no able bro: it just watches */
    if (!room->find_able_bro(&broIndex))
    {
        steps->now = gunner_guy_watch;
        return;
    }

    Bro *bro = *(room->bros + broIndex);

    /* a sideways gun: the bro beside it, else the other bro, else it watches */
    switch (ai->hopHeight)
    {
    case GUN_SIDEWAYS:
        /* Follows the other bro when the active one is not beside the Gunner Guy, and gives up when neither
         * is. */
        if (!gunner_guy_bro_beside(enemy, bro))
        {
            broIndex = !broIndex;
            bro = *(room->bros + broIndex);
            if (!(bro->active & bro->meetsEnemies))
            {
                steps->now = gunner_guy_watch;
                return;
            }

            if (!gunner_guy_bro_beside(enemy, bro))
            {
                steps->now = gunner_guy_watch;
                return;
            }
        }

        break;

    case GUN_DOWN:
        if (!gunner_guy_bro_beside(enemy, bro))
        {
            broIndex = !broIndex;
            bro = *(room->bros + broIndex);
            if (!(bro->active & bro->meetsEnemies))
            {
                steps->now = gunner_guy_watch;
                return;
            }

            if (!gunner_guy_bro_beside(enemy, bro))
            {
                steps->now = gunner_guy_watch;
                return;
            }
        }

        break;
    }

    /* then it moves along the other axis, toward the bro, at its speed */
    switch (ai->hopHeight)
    {
    case GUN_SIDEWAYS:
        /* one step toward the bro's height */
        if (enemy->posY <= bro->posY)
            enemy->speedY = wander->speed[ai->index];
        else
            enemy->speedY = -wander->speed[ai->index];

        enemy->posY += enemy->speedY;
        break;

    case GUN_DOWN:
        /* only while the bro is further down, a step toward him along x */
        if (bro->posY > enemy->posY)
        {
            if (enemy->posX <= bro->posX)
                enemy->speedX = wander->speed[ai->index];
            else
                enemy->speedX = -wander->speed[ai->index];

            enemy->posX += enemy->speedX;
        }

        break;
    }
}

static void gunner_shot_start_straight(Room *room, Enemy *shot, EnemySteps *steps)
{
    steps->now = gunner_shot_fly;
}

static void gunner_shot_fly(Room *room, Enemy *shot, EnemySteps *steps)
{
    shot->posX += shot->speedX;
    shot->posY += shot->speedY;
}

static void gunner_shot_start_drop(Room *room, Enemy *shot, EnemySteps *steps)
{
    steps->now = gunner_shot_drop;
}

static void gunner_shot_drop(Room *room, Enemy *shot, EnemySteps *steps)
{
    shot->zOffset -= shot->gravity;

    if (shot->zOffset <= 0)
    {
        shot->zOffset = 0;
        shot->stoppedByTiles = 0;
        steps->now = gunner_shot_roll;
    }
    else
    {
        shot->gravity += Q8(0.125);
    }
}

static void gunner_shot_roll(Room *room, Enemy *shot, EnemySteps *steps)
{
    if (shot->zOffset >= ONE_PIXEL)
    {
        shot->gravity = shot->moveStartOffset;
        steps->now = gunner_shot_drop;
    }
    else
    {
        gunner_shot_fly(room, shot, steps);
    }
}

static void gunner_shot_hide(FieldObj *shot)
{
    shot->set_active(0);
    shot->set_visible(0);
}

/* ==========================================================================
 * Gunner Guy: parameters and launching its shots
 * ========================================================================== */

/* Loads the Gunner Guy's speeds and waits, and the speeds of its shots, from its parameters. */
static void gunner_guy_load_params(Enemy *enemy)
{
    FieldObjAi *ai = &enemy->ai;
    FieldObjWander *wander = &ai->params.wander;
    FieldObjAi *shotAi = &enemy->body->ai;
    FieldObjShot *shotParams = &shotAi->params.shot;
    u16 *params = ai->tables[AI_PARAMS];
    CpuCopy16(params, wander->speed, 8);

    params += 4;
    s8 *bytes = (s8 *)params;
    wander->animSpeed[0] = *bytes++;
    wander->animSpeed[1] = *bytes++;
    wander->animSpeed[2] = *bytes++;
    wander->animSpeed[3] = *bytes++;

    /* the shots' speeds come after the animation speeds */
    params = (u16 *)bytes;
    CpuCopy16(params, shotParams->speed, 8);
    params += 4;
    CpuCopy16(params, shotParams->fallSpeed, 8);
    params += 4;
    CpuCopy16(params, shotParams->fallingSpeed, 8);

    /* the waits of the Gunner Guy come last */
    params += 4;
    bytes = (s8 *)params;
    wander->wait[0] = *bytes++;
    wander->wait[1] = *bytes++;
    wander->wait[2] = *bytes++;
    wander->wait[3] = *bytes++;
}

static void gunner_guy_rest(FieldObj *enemy, EnemySteps *steps)
{
    FieldObjWander *wander = &enemy->ai.params.wander;

    enemy->allowsActions = 1;
    enemy->sprite->endMode = ANIM_LOOP;
    enemy->state = OBJ_STATE_PLAY;
    sprite_set_anim(enemy->sprite, enemy->ai.hopHeight, -1, NULL, 0);
    sprite_step_anim(enemy->sprite);
    enemy->ai.waitTimer = *(wander->wait + rand_below(4, mt19937_next()));

    steps->now = enemy_wait;
    steps->afterWait = gunner_guy_watch;
}

static void gunner_shot_init(FieldObj *shot)
{
    shot->state = OBJ_STATE_TURN_PLAY;
    shot->sprite->animSpeed = 16;
    sprite_set_anim(shot->sprite, GUNNER_GUY_ANIM_SHOT, -1, NULL, 0);
    sprite_step_anim(shot->sprite);

    shot->tileBoxWidth = 8 * ONE_PIXEL;
    shot->boxWidth = 8 * ONE_PIXEL;
    shot->tileBoxHeight = 6 * ONE_PIXEL;
    shot->boxHeight = 6 * ONE_PIXEL;
    shot->tileBoxDepth = 6 * ONE_PIXEL;
    shot->boxDepth = 6 * ONE_PIXEL;

    shot->stoppedByTiles = 1;
    shot->airborne = 0;
    shot->allowsActions = 0;
    shot->activeOffscreen = 0;
    shot->hasShadow = 1;
}

/* `kind`: 0 comes down after a while, 1 flies straight on. `direction` is also used where the number is just
 * 0 or 1. */
static void gunner_shot_launch(EnemyBody *shot, u8 kind)
{
    FieldObjAi *gunnerAi = &shot->enemy->ai;
    FieldObjShot *params = &shot->ai.params.shot;
    u32 speed;
    s32 height;

    /* kind 0: the shot comes down after a while, with a random fall speed */
    if (kind == 0)
    {
        shot->moveStartOffset = shot->gravity = *(params->fallSpeed + rand_below(4, mt19937_next()));
        speed = *(params->fallingSpeed + rand_below(4, mt19937_next()));
    }
    else if (kind == 1)
    {
        speed = *(params->speed + rand_below(4, mt19937_next()));
    }

    /* the way the gun faces decides where the shot starts */
    s32 direction = gunnerAi->hopHeight;
    switch (direction)
    {
    case GUN_SIDEWAYS:
        /* facing left: the shot starts 20 pixels to the left */
        if (shot->enemy->sprite->flipX)
        {
            shot->place(shot->enemy->posX - 20 * ONE_PIXEL, shot->enemy->posY,
                        shot->enemy->posZ + shot->enemy->zOffset + 11 * ONE_PIXEL, 1, direction);
            shot->speedX = -speed;
            shot->speedY = direction;
        }
        else
        {
            height = 11 * ONE_PIXEL;
            shot->place(shot->enemy->posX + 20 * ONE_PIXEL, shot->enemy->posY,
                        shot->enemy->posZ + height + shot->enemy->zOffset, 1, direction);
            shot->speedX = speed;
            shot->speedY = direction;
        }

        break;

    /* facing down: the shot starts just below the gun and moves down */
    case GUN_DOWN:
        height = 11 * ONE_PIXEL;
        shot->place(shot->enemy->posX, shot->enemy->posY + 8 * ONE_PIXEL,
                    shot->enemy->posZ + height + shot->enemy->zOffset, direction, 0);
        shot->speedX = 0;
        shot->speedY = speed;
        break;
    }

    /* the shot's picture runs at a fixed speed */
    shot->sprite->animSpeed = 16;
    shot->state = OBJ_STATE_PLAY;
    shot->set_active(1);
    shot->set_visible(1);
}

/* Whether the bro is within 100 pixels before the barrel. */
bool gunner_guy_bro_ahead_unused(Room *room, FieldObj *enemy, FieldObj *bro)
{
    /* how far the box reaches to each side */
    s32 left, right;
    s32 up;
    s32 down;
    s32 above;
    s32 below;

    DIV(enemy->posX, ONE_PIXEL);
    DIV(enemy->posY, ONE_PIXEL);
    DIV(enemy->posZ + enemy->zOffset, ONE_PIXEL);
    DIV(bro->posX, ONE_PIXEL);
    DIV(bro->posY, ONE_PIXEL);
    DIV(bro->posZ + bro->zOffset, ONE_PIXEL);

    /* the box: how far it reaches to each side, for a sideways or a downward gun */
    switch (enemy->ai.hopHeight)
    {
    case GUN_SIDEWAYS:
        if (enemy->sprite->flipX)
        {
            /* facing left: the reach is 100 pixels to the left */
            left = 100 * ONE_PIXEL;
            right = 0;
            up = 4 * ONE_PIXEL;
            down = 4 * ONE_PIXEL;
            above = 4 * ONE_PIXEL;
            below = 0;
        }
        else
        {
            left = 0;
            right = 100 * ONE_PIXEL;
            up = 4 * ONE_PIXEL;
            down = 4 * ONE_PIXEL;
            above = 4 * ONE_PIXEL;
            below = 0;
        }

        break;

    /* facing down: 100 pixels down */
    case GUN_DOWN:
        left = 4 * ONE_PIXEL;
        right = 4 * ONE_PIXEL;
        up = 0;
        down = 100 * ONE_PIXEL;
        above = 4 * ONE_PIXEL;
        below = 0;
        break;
    }

    /* the bro is in the box on all sides, height included */
    if (enemy->posX + right >= bro->posX && enemy->posX - left <= bro->posX &&
        enemy->posY + down >= bro->posY && enemy->posY - up <= bro->posY &&
        enemy->posZ + enemy->zOffset + above >= bro->posZ + bro->zOffset &&
        enemy->posZ + enemy->zOffset - below <= bro->posZ + bro->zOffset)
    {
        return true;
    }

    return false;
}

/* Whether the bro is beside the cannon, so that it cannot hit them. */
static bool gunner_guy_bro_beside(FieldObj *enemy, FieldObj *bro)
{
    const GunnerGuySensor *sensor = enemy->ai.tables[AI_SENSOR];

    if (enemy->ai.hopHeight == GUN_SIDEWAYS)
    {
        if (sensor->kind == 1)
        {
            u16 half = DIV(enemy->tileBoxWidth, 2);

            if (enemy->posX - half <= bro->posX && enemy->posX + half >= bro->posX)
                return true;
        }
    }
    else if (enemy->ai.hopHeight == GUN_DOWN && sensor->kind == 1)
    {
        if (enemy->posY >= bro->posY && enemy->posY - enemy->tileBoxDepth <= bro->posY)
            return true;
    }

    return false;
}

/* ==========================================================================
 * Boos: chasing the bro, hiding and lurking
 * ========================================================================== */

/* It stops as soon as the bro looks at it; the longer it has chased, the longer it will hide its face. */
static void boo_chase(Room *room, Enemy *enemy, EnemySteps *steps)
{
    FieldObjAi *ai = &enemy->ai;
    const BooSensor *sensor = enemy->ai.tables[AI_SENSOR];
    FieldObj *target;
    s16 box[BOX_SIZE];
    s32 z;
    u16 speed;
    bool relative = MOVE_ABSOLUTE;

    /* the bro it chases: both in the home, one of them, or none */
    switch (enemy_bros_in_home(room, enemy, 0))
    {
    /* no bro in its home: it is shown and stops */
    case ZONE_HIT_NONE:
        boo_change_visibility(enemy, 1);
        return;
    case ZONE_HIT_BOTH:
        target = room->front;
        break;
    case ZONE_HIT_MARIO:
        target = room->entries[0];
        break;
    case ZONE_HIT_LUIGI:
        target = room->entries[1];
        break;
    }

    /* the bro's height must be in the Boo's range; else it is shown and stops */
    if (sensor->minHeight * ONE_PIXEL > target->posZ + target->zOffset ||
        sensor->maxHeight * ONE_PIXEL < target->posZ + target->zOffset)
    {
        boo_change_visibility(enemy, 1);
        return;
    }

    s32 dx = target->posX - enemy->posX;
    s32 dy = target->posY - enemy->posY;

    /* Turns the object to the side on which its target, (dx, dy) away, is farther off */
    s32 absX = abs(dx);
    s32 absY = abs(dy);
    if (absX > absY)
    {
        enemy->sprite->anim = DIR4_RIGHT;
        enemy->sprite->flipX = dx >> 31;
        enemy->dir = dx < 0 ? DIR8_LEFT : DIR8_RIGHT;
    }
    else
    {
        enemy->sprite->anim = dy >= 0 ? DIR4_DOWN : DIR4_UP;
        s32 down = dy >= 0 ? DIR8_DOWN : DIR8_UP;
        enemy->dir = down;
    }

    /* the longer the chase, the longer it hides */
    if (boo_is_seen(enemy, target))
    {
        /* a long enough chase: the mood goes one step on, up to the maximum */
        if (ai->timer >= ((const BooParams *)ai->tables[AI_PARAMS])->chaseTime)
        {
            ai->index += ((const BooParams *)ai->tables[AI_PARAMS])->moodStep;
            if (ai->index > ((const BooParams *)ai->tables[AI_PARAMS])->maxMood)
                ai->index = ((const BooParams *)ai->tables[AI_PARAMS])->maxMood;
        }

        /* the chase counter starts again */
        ai->timer = 0;
        boo_play_pose(enemy, BOO_HIDES_FACE);
        steps->now = boo_hide_face;
        return;
    }

    /* faster when the bro is near; lower as well */
    enemy->heading = ((target->posX - enemy->posX) | (target->posY - enemy->posY)) != 0
                         ? (vector_angle(target->posX - enemy->posX, target->posY - enemy->posY) + 16) >> 8
                         : NO_HEADING;
    enemy_load_box(box, enemy, BOX_IN_SENSOR | BOX_S16, BOO_NEAR_REACH);
    box[BOX_LEFT] = -box[BOX_LEFT];
    box[BOX_TOP] = -box[BOX_TOP];

    if (obj_reaches(box, enemy, target, BOX_ANY_HEIGHT, BOX_ANY_HEIGHT))
        speed = enemy->arcStep;
    else
        speed = enemy->moveSpeed;

    /* close to the bro: it flies low, far away it flies higher */
    if (enemy_distance_xy(target, enemy) <= 2 * ONE_CELL)
        z = target->posZ + target->zOffset + 8 * ONE_PIXEL;
    else
        z = target->posZ + target->zOffset + 41 * ONE_PIXEL;

    /* the move to the bro's place, and its first frame */
    enemy_start_move_xyz(enemy, target->posX, target->posY, z, speed, relative);
    enemy_move_step_xyz(enemy);
    ai->timer++;
}

/* A Boo waits unseen at home; when a bro comes near at a suitable height, it turns to face him. */
static void boo_lurk(Room *room, Enemy *enemy, EnemySteps *steps)
{
    FieldObjWander *wander = &enemy->ai.params.wander;
    const BooSensor *sensor = enemy->ai.tables[AI_SENSOR];

    /* no bro in its home: it keeps lurking */
    if (enemy_bros_in_home(room, enemy, 0) == ZONE_HIT_NONE)
        return;

    FieldObj *bro = room->target_bro();
    if (sensor->minHeight * ONE_PIXEL > bro->posZ + bro->zOffset ||
        sensor->maxHeight * ONE_PIXEL < bro->posZ + bro->zOffset)
        return;

    /* one of the four moves, at random */
    u8 pick = rand_below(4, mt19937_next());
    enemy->moveStartX = enemy->moveSpeed = wander->speed[pick];
    enemy->arcStep = *(wander->jumpSpeed + pick);
    enemy->gravity = *(wander->jumpGravity + pick);
    s32 dx = bro->posX - enemy->posX;
    s32 dy = bro->posY - enemy->posY;

    /* Turns the object to the side on which its target, (dx, dy) away, is farther off */
    s32 absX = abs(dx);
    s32 absY = abs(dy);
    if (absX > absY)
    {
        enemy->sprite->anim = DIR4_RIGHT;
        enemy->sprite->flipX = dx >> 31;
        enemy->dir = dx < 0 ? DIR8_LEFT : DIR8_RIGHT;
    }
    else
    {
        enemy->sprite->anim = dy >= 0 ? DIR4_DOWN : DIR4_UP;
        s32 down = dy >= 0 ? DIR8_DOWN : DIR8_UP;
        enemy->dir = down;
    }

    /* the picture is set to the way it turned */
    sprite_set_anim(enemy->sprite, enemy->sprite->anim, -1, NULL, 0);
    enemy->set_dir_anim(enemy->dir >> 1, 0);
    boo_change_visibility(enemy, 0);
}

/* It grows from a line to its full width. */
static void boo_appear(Room *room, Enemy *enemy, EnemySteps *steps)
{
    FieldObjAi *ai = &enemy->ai;
    FieldObjWander *wander = &ai->params.wander;

    if (!BOO_SCALING(ai))
    {
        enemy->set_visible(1);
        enemy->tween_scale_x(TWEEN_TIMED, 0, Q8(1.0), *(wander->wait + rand_below(4, mt19937_next())));
        enemy->step_tweens();
        BOO_SCALING(ai) = 1;
    }

    if (enemy->scale_x_tween_running() == 0)
    {
        enemy->stop_scale_x_tween();
        enemy->touchable = 1;
        enemy->stoppedByBros = 1;
        enemy->solidToBros = 1;
        BOO_SCALING(ai) = 0;
        steps->now = boo_chase;
    }
}

/* Shrinks the Boo to nothing, then puts it back at its home, where it lurks again. */
static void boo_vanish(Room *room, Enemy *enemy, EnemySteps *steps)
{
    FieldObjWander *wander = &enemy->ai.params.wander;

    /* the first frame: the scale tween starts, over a random wait */
    if (!BOO_SCALING(&enemy->ai))
    {
        enemy->tween_scale_x(TWEEN_TIMED, 0, 16, *(wander->wait + rand_below(4, mt19937_next())));
        enemy->step_tweens();
        BOO_SCALING(&enemy->ai) = 1;
    }

    /* the shrinking is over: the Boo goes home, unseen and untouchable */
    if (enemy->scale_x_tween_running() == 0)
    {
        enemy->stop_scale_x_tween();
        enemy->set_visible(0);
        enemy->posX = enemy->ai.homeX;
        enemy->posY = enemy->ai.homeY;
        enemy->posZ = enemy->ai.homeZ;
        enemy->zOffset = enemy->ai.homeZOffset;

        const BooParams *params = enemy->ai.tables[AI_PARAMS];

        /* the mood starts again from the beginning */
        enemy->ai.index = params->startMood;
        enemy->touchable = 0;
        enemy->stoppedByBros = 0;
        enemy->solidToBros = 0;
        BOO_SCALING(&enemy->ai) = 0;
        steps->now = boo_lurk;
    }
}

static void boo_load_params(FieldObj *enemy)
{
    FieldObjWander *wander = &enemy->ai.params.wander;
    u16 *params = enemy->ai.tables[AI_PARAMS];

    CpuCopy16(params, wander->speed, 8);
    params += 4;
    s8 *bytes = (s8 *)params;
    wander->animSpeed[0] = *bytes++;
    wander->animSpeed[1] = *bytes++;
    wander->animSpeed[2] = *bytes++;
    wander->animSpeed[3] = *bytes++;

    params = (u16 *)bytes;
    CpuCopy16(params, wander->jumpSpeed, 8);
    params += 4;
    bytes = (s8 *)params;
    wander->wait[0] = *bytes++;
    wander->wait[1] = *bytes++;
    wander->wait[2] = *bytes++;
    wander->wait[3] = *bytes++;
}

/* Whether the bro is near and looks at the Boo. Beyond 48 pixels what counts is whether it lies in the bro's
 * quadrant. */
static bool boo_is_seen(FieldObj *boo, FieldObj *bro)
{
    s16 reach[BOX_SIZE];
    s32 broX = bro->posX;
    s32 broY = bro->posY;
    s32 booX = boo->posX;
    s32 booY = boo->posY;
    s32 dist;
    s32 pastFirst; /* how far the Boo is inside what the bro sees, from its two edges */

    enemy_load_box(reach, boo, BOX_IN_SENSOR | BOX_S16, BOO_REACH);
    reach[BOX_LEFT] = -reach[BOX_LEFT];
    reach[BOX_TOP] = -reach[BOX_TOP];

    /* the bro does not reach it: the Boo is not seen */
    if (obj_reaches(reach, boo, bro, BOX_ANY_HEIGHT, BOX_ANY_HEIGHT) == 0)
        return false;

    /* which way the bro is, and how far off along each axis */
    s32 dx = broX - booX;

    s32 absDx = abs(dx);
    s32 dy = broY - booY;

    /* mostly to the side of the Boo: the sideways case */
    if (absDx >= (dy < 0 ? -dy : dy))
    {
        dist = dx;

        /* near enough: the bro looks at it when he faces it */
        if (abs(dist) <= 3 * ONE_CELL)
        {
            if (dist < 0)
            {
                if (boo->dir != DIR8_RIGHT && bro->dir == DIR8_RIGHT)
                    return 1;

                /* facing the Boo, or diagonally toward it, counts as looking */
                if (broY >= booY)
                {
                    if (bro->dir == DIR8_UP_RIGHT)
                        return 1;
                }
                else if (bro->dir == DIR8_DOWN_RIGHT)
                {
                    return 1;
                }
            }
            else
            {
                if (boo->dir != DIR8_LEFT && bro->dir == DIR8_LEFT)
                    return 1;

                if (broY >= booY)
                {
                    if (bro->dir == DIR8_UP_LEFT)
                        return 1;
                }
                else if (bro->dir == DIR8_DOWN_LEFT)
                {
                    return 1;
                }
            }
        }
        else
        {
            dist = bro->posX - boo->posX;
            dist = abs(dist);
            pastFirst = broY - bro->boxDepth - dist;
            pastFirst = booY - pastFirst;
            s32 beforeLast = bro->posY + dist;
            beforeLast -= booY;

            if (dx < 0)
            {
                return boo_bro_faces_quadrant(bro, pastFirst, beforeLast, DIR8_RIGHT, DIR8_UP_RIGHT,
                                              DIR8_DOWN_RIGHT);
            }

            return boo_bro_faces_quadrant(bro, pastFirst, beforeLast, DIR8_LEFT, DIR8_UP_LEFT,
                                          DIR8_DOWN_LEFT);
        }
    }
    else
    {
        dist = dy;
        if (abs(dist) <= 3 * ONE_CELL)
        {
            if (dy < 0)
            {
                if (boo->dir != DIR8_DOWN && bro->dir == DIR8_DOWN)
                    return 1;

                if (broX >= booX)
                {
                    if (bro->dir == DIR8_DOWN_LEFT)
                        return 1;
                }
                else if (bro->dir == DIR8_DOWN_RIGHT)
                {
                    return 1;
                }
            }
            else
            {
                if (boo->dir != DIR8_UP && bro->dir == DIR8_UP)
                    return 1;

                if (broX >= booX)
                {
                    if (bro->dir == DIR8_UP_LEFT)
                        return 1;
                }
                else if (bro->dir == DIR8_UP_RIGHT)
                {
                    return 1;
                }
            }
        }
        else
        {
            if (dy < 0)
                dist = -dy;

            pastFirst = broX - DIV(bro->boxWidth, 2) - dist;
            pastFirst = booX - pastFirst;
            s32 beforeLast = DIV(bro->boxWidth, 2) + broX + dist;
            beforeLast -= booX;

            if (dy < 0)
            {
                return boo_bro_faces_quadrant(bro, pastFirst, beforeLast, DIR8_DOWN, DIR8_DOWN_LEFT,
                                              DIR8_DOWN_RIGHT);
            }

            return boo_bro_faces_quadrant(bro, pastFirst, beforeLast, DIR8_UP, DIR8_UP_LEFT, DIR8_UP_RIGHT);
        }
    }

    return false;
}

void boo_start(Room *room, Enemy *enemy)
{
    enemy->startsWithBody = 0;
    boo_load_params(enemy);
    enemy->tween_scale_x(TWEEN_TIMED, 0, 16, 1);
    enemy->step_tweens();
    enemy->stop_scale_x_tween();
    enemy->set_visible(0);

    enemy->ai.homeX = enemy->posX;
    enemy->ai.homeY = enemy->posY;
    enemy->ai.homeZ = enemy->posZ;
    enemy->ai.homeZOffset = enemy->zOffset;

    const BooParams *params = enemy->ai.tables[AI_PARAMS];
    enemy->ai.index = params->startMood;
    enemy->ai.state = enemy_run;
    enemy->ai.steps.now = boo_lurk;
}

static void boo_hide_face(Room *room, Enemy *enemy, EnemySteps *steps)
{
    if (enemy_bros_in_home(room, enemy, 0) == ZONE_HIT_NONE)
    {
        boo_change_visibility(enemy, 1);
    }
    else if (!boo_is_seen(enemy, room->front))
    {
        enemy->ai.waitTimer = enemy->ai.index;
        steps->now = boo_hide_face_wait;
        steps->afterWait = boo_start_chase;
    }
}

static void boo_hide_face_wait(Room *room, Enemy *enemy, EnemySteps *steps)
{
    if (enemy_bros_in_home(room, enemy, 0) == ZONE_HIT_NONE)
    {
        boo_change_visibility(enemy, 1);
    }
    else
    {
        enemy->ai.waitTimer--;
        if (enemy->ai.waitTimer == 0)
            steps->now = steps->afterWait;
    }
}

static void boo_start_chase(Room *room, Enemy *enemy, EnemySteps *steps)
{
    boo_play_pose(enemy, BOO_FLOATS);
    steps->afterWait = boo_chase;
    boo_chase(room, enemy, steps);
}

static void boo_play_pose(FieldObj *enemy, u8 pose)
{
    FieldObjWander *wander = &enemy->ai.params.wander;

    enemy->sprite->animSpeed = *(wander->animSpeed + rand_below(4, mt19937_next()));
    enemy->state = OBJ_STATE_PLAY;
    enemy->set_dir_anim(pose + gFrameAttrTable[enemy->dirMode * 16 + enemy->dir + 8], 0);
}

/* Whether a bro who is not close looks at the Boo: straight ahead when it is well inside what he sees there,
 * else also diagonally past the edge it is near to. */
static bool boo_bro_faces_quadrant(FieldObj *bro, s32 pastFirst, s32 beforeLast, u8 ahead, u8 first, u8 last)
{
    s32 edge = bro->spriteHeight * ONE_PIXEL;

    if (pastFirst <= edge)
    {
        if (beforeLast <= edge)
        {
            if (bro->dir == ahead || bro->dir == first || bro->dir == last)
                return true;
        }
        else if (bro->dir == first)
        {
            return true;
        }
    }
    else if (beforeLast <= edge)
    {
        if (bro->dir == last)
            return true;
    }
    else if (bro->dir == ahead)
    {
        return true;
    }

    return false;
}

static void boo_change_visibility(FieldObj *enemy, u8 vanishes)
{
    enemy->blinkMode = 0;
    enemy->blinkTimer = 0;

    if (!vanishes)
        enemy->ai.steps.now = boo_appear;
    else
        enemy->ai.steps.now = boo_vanish;
}

/* ==========================================================================
 * Magikoopas: walking, casting and the spells
 * ========================================================================== */

/* Walks around the room. When it sees a bro and the spot for the spell is free, it raises its wand to
 * cast. */
static void magikoopa_wander(Room *room, Enemy *enemy, EnemySteps *steps)
{
    FieldObjAi *ai = &enemy->ai;
    FieldObjWander *wander = &ai->params.wander;
    u8 broIndex;

    /* an able bro it sees: it may raise its wand at him */
    if (room->find_able_bro(&broIndex))
    {
        FieldObj *target = *(room->entries + broIndex);

        if (magikoopa_sees(enemy, target))
        {
            s32 aimX, aimY;

            /* one of two sets of aim points, chosen by chance */
            if ((rand_below(100, mt19937_next()) & 1) != 0)
            {
                switch (DIV(
                    ((target->posX - enemy->posX) | (target->posY - enemy->posY)) != 0
                        ? ((vector_angle(target->posX - enemy->posX, target->posY - enemy->posY) + 0x1000) >>
                           13) &
                              7
                        : -1,
                    2))
                {
                case DIR4_UP:
                    aimX = enemy->posX - 6 * ONE_PIXEL;
                    aimY = enemy->posY - 21 * ONE_PIXEL;
                    break;

                case DIR4_RIGHT:
                    aimX = enemy->posX + 18 * ONE_PIXEL;
                    aimY = enemy->posY - 6 * ONE_PIXEL;
                    break;

                case DIR4_DOWN:
                    aimX = enemy->posX + 5 * ONE_PIXEL;
                    aimY = enemy->posY + 0;
                    break;

                case DIR4_LEFT:
                    aimX = enemy->posX - 18 * ONE_PIXEL;
                    aimY = enemy->posY;
                    break;
                }
            }
            else
            {
                /* not halved: for most directions the place stays unset */
                switch (
                    ((target->posX - enemy->posX) | (target->posY - enemy->posY)) != 0
                        ? ((vector_angle(target->posX - enemy->posX, target->posY - enemy->posY) + 0x1000) >>
                           13) &
                              7
                        : -1)
                {
                case DIR4_UP:
                    aimX = enemy->posX - 6 * ONE_PIXEL;
                    aimY = enemy->posY - 21 * ONE_PIXEL;
                    break;

                case DIR4_RIGHT:
                    aimX = enemy->posX + 18 * ONE_PIXEL;
                    aimY = enemy->posY + 0;
                    break;

                case DIR4_DOWN:
                    aimX = enemy->posX + 5 * ONE_PIXEL;
                    aimY = enemy->posY + 10 * ONE_PIXEL;
                    break;

                case DIR4_LEFT:
                    aimX = enemy->posX - 18 * ONE_PIXEL;
                    aimY = enemy->posY;
                    break;
                }
            }

            /* the spot is checked at 3 pixels above the floor */
            s32 z = enemy->posZ + enemy->zOffset + 3 * ONE_PIXEL;
            if (!enemy_body_blocked(room, enemy->body, aimX, aimY, z, 1, NULL))
            {
                /* the spot is free: it raises the wand */
                magikoopa_play_cast(room, enemy, CAST_RAISES_WAND, 1);
                ai->timer = CAST_RAISES_WAND;
                steps->now = magikoopa_wave_wand;
                return;
            }
        }
    }

    /* nothing to cast: it walks on, or starts a random move */
    if (enemy_move_step_4(enemy) == 0)
    {
        u16 length = *(wander->length + rand_below(2, mt19937_next()));
        s16 speed = wander->speed[rand_below(4, mt19937_next())];

        enemy_wander_straight(enemy, length, speed);
    }
}

/* Waves the wand in three poses, then holds it until the spell runs. */
static void magikoopa_wave_wand(Room *room, Enemy *enemy, EnemySteps *steps)
{
    switch (enemy->ai.timer)
    {
    case CAST_RAISES_WAND:
        /* the raise is over: the wand swings next */
        if (enemy->sprite->animDone)
        {
            magikoopa_play_cast(room, enemy, CAST_SWINGS_WAND, 1);
            enemy->ai.timer++;
        }

        break;

    case CAST_SWINGS_WAND:
        if (enemy->sprite->animDone)
        {
            magikoopa_play_cast(room, enemy, CAST_HOLDS_WAND, 1);
            enemy->ai.timer++;
        }

        break;

    case CAST_HOLDS_WAND:
        /* the wand is held long enough: the spell runs */
        if (enemy->sprite->animTime >= 96)
        {
            enemy->allowsActions = 0;
            enemy->body->allowsActions = 0;
            enemy->state = OBJ_STATE_STILL;
            steps->now = magikoopa_run_spell;
        }

        break;
    }
}

/* Six in ten spells fail. The others rise, then follow the bro and shrink. Once the bro was away from the
 * Magikoopa and comes near it again, the spell flies straight on. It ends when it has shrunk. */
static void magikoopa_run_spell(Room *room, Enemy *enemy, EnemySteps *steps)
{
    s32 dx, dy;
    FieldObjAi *ai = &enemy->ai;
    FieldObjWander *wander = &enemy->body->ai.params.wander;
    FieldObj *target = room->front;

    switch (ai->timer)
    {
    case CAST_HOLDS_WAND:
        if (rand_below(100, mt19937_next()) < 60)
        {
            magikoopa_place_spell(enemy, 0);
            enemy->body->tween_scale_x(TWEEN_TIMED, 0, Q8(1.0), 1);
            enemy->body->tween_scale_y(TWEEN_TIMED, 0, Q8(1.0), 1);
            enemy->body->step_tweens();
            enemy->body->stop_scale_x_tween();
            enemy->body->stop_scale_y_tween();
            enemy->body->state = OBJ_STATE_TURN_PLAY;
            enemy->body->sprite->animSpeed = *(wander->animSpeed + rand_below(4, mt19937_next()));

            /* a failed spell touches nothing and has no shadow */
            FieldObj *failed = enemy->body;
            failed->solidToBros = 0;
            failed->touchable = 0;
            failed->stoppedByBros = 0;
            enemy->body->hasShadow = 0;
            ai->timer = SPELL_FAILS;
        }
        else
        {
            /* a working spell is solid and touchable, and it flies */
            FieldObj *failed = enemy->body;

            failed->solidToBros = 1;
            failed->touchable = 1;
            failed->stoppedByBros = 1;
            magikoopa_place_spell(enemy, 1);
            enemy->body->hasShadow = 1;

            /* the spell grows and gets a jump from the parameters */
            s16 scale = spell_scale(3);
            enemy->body->tween_scale_x(TWEEN_TIMED, 0, scale, 1);
            enemy->body->tween_scale_y(TWEEN_TIMED, 0, scale, 1);
            enemy->body->step_tweens();
            enemy->body->stop_scale_x_tween();
            enemy->body->stop_scale_y_tween();
            enemy->body->moveStepZ = *(wander->jumpSpeed + rand_below(4, mt19937_next()));
            enemy->body->gravity = *(wander->jumpGravity + rand_below(4, mt19937_next()));
            enemy->body->state = OBJ_STATE_STILL;

            /* the spell's speed points at the front bro */
            dx = target->posX - enemy->posX;
            dy = target->posY - enemy->posY;
            s32 dist = gSqrt(dx * dx + dy * dy) / 256;
            enemy->body->speedX = DIV(dx, dist);
            enemy->body->speedY = DIV(dy, dist);
            ai->timer++;
        }

        break;

    case SPELL_RISES:
        /* the spell rises, and gravity slows its climb */
        enemy->body->posX += enemy->body->speedX;
        enemy->body->posY += enemy->body->speedY;
        enemy->body->zOffset += enemy->body->moveStepZ;
        enemy->body->moveStepZ -= enemy->body->gravity;

        if (enemy->body->moveStepZ <= 0)
        {
            /* at the top it starts to shrink and hangs in the air for a while */
            enemy->body->tween_scale_x(TWEEN_TIMED, 0, 5, spell_scale(3) / 2);
            enemy->body->tween_scale_y(TWEEN_TIMED, 0, 5, spell_scale(3) / 2);

            ai->index = 30;
            enemy->body->state = OBJ_STATE_TURN_PLAY;
            enemy->body->sprite->animSpeed = *(wander->animSpeed + rand_below(4, mt19937_next()));

            ai->waitTimer = *(wander->wait + rand_below(4, mt19937_next()));
            steps->now = enemy_wait;
            steps->afterWait = magikoopa_run_spell;

            /* the place of the front bro is kept: the spell aims at it later */
            enemy->body->moveDestX = room->front->posX;
            enemy->body->moveDestY = room->front->posY;
            ai->timer++;
        }

        break;

    case SPELL_AIMS:
    {
        s32 z;
        s16 box[BOX_SIZE];
        u16 speed;

        /* at the place where the bro was at first, a twentieth of the way on to where he is now */
        dx = enemy->body->moveDestX + (target->posX - enemy->body->moveDestX) / 20;
        dy = enemy->body->moveDestY + (target->posY - enemy->body->moveDestY) / 20;
        z = target->posZ + target->zOffset + 15 * ONE_PIXEL;
        speed = *(wander->speed + rand_below(4, mt19937_next()));
        enemy_start_move_xyz(enemy->body, dx, dy, z, speed, MOVE_ABSOLUTE);

        if (enemy->body->speedX == 0 || enemy->body->speedY == 0)
        {
            dx = target->posX - enemy->body->posX;
            dy = target->posY - enemy->body->posY;
            s32 dist = gSqrt(dx * dx + dy * dy) / 256;

            if (enemy->body->speedX == 0)
                (enemy->body)->speedX = DIV(dx, dist);
            if (enemy->body->speedY == 0)
                (enemy->body)->speedY = DIV(dy, dist);
        }
        else
        {
            enemy->body->speedX -= DIV(enemy->body->speedY, 2); /* probably meant to be speedX */
            enemy->body->speedY -= DIV(enemy->body->speedY, 2);
        }

        ai->timer++;
    case SPELL_FOLLOWS:
        enemy_load_box(box, enemy, BOX_IN_SENSOR | BOX_S16, BOO_NEAR_REACH);
        box[BOX_LEFT] = -box[BOX_LEFT];
        box[BOX_TOP] = -box[BOX_TOP];

        /* once the bro has been out of reach, the spell aims at him again when he is back */
        if (!SPELL_MAY_REAIM(ai))
        {
            if (!obj_reaches(box, enemy, target, BOX_ANY_HEIGHT, BOX_ANY_HEIGHT))
                SPELL_MAY_REAIM(ai) = 1;
        }
        else if (obj_reaches(box, enemy, target, BOX_ANY_HEIGHT, BOX_ANY_HEIGHT) && ai->index == 0)
        {
            dx = target->posX - enemy->body->posX;
            dy = target->posY - enemy->body->posY;
            s32 dist = gSqrt(dx * dx + dy * dy) / 256;
            enemy->body->speedX = DIV(dx, dist);
            enemy->body->speedY = DIV(dy, dist);

            SPELL_MAY_REAIM(ai) = 0;
            ai->timer++;
            return;
        }

        /* the spell moves one step on its way */
        enemy->body->posX += enemy->body->speedX;
        enemy->body->posY += enemy->body->speedY;
        enemy->body->zOffset += enemy->body->moveStepZ;
        enemy->body->step_tweens();

        /* bit2, bit3: the spell is as narrow and as low as it gets */
        if (enemy->body->sprite->scaleX <= SPELL_LAST_SCALE)
        {
            enemy->body->stop_scale_x_tween();
            SPELL_NARROWEST(ai) = 1;
        }

        if (enemy->body->sprite->scaleY <= SPELL_LAST_SCALE)
        {
            enemy->body->stop_scale_y_tween();
            SPELL_LOWEST(ai) = 1;
        }

        if (!enemy->body->active || enemy->body->disabled || (SPELL_NARROWEST(ai) && SPELL_LOWEST(ai)))
        {
            /* The spell is over: the Magikoopa waits, then strolls on */
            SPELL_LOWEST(ai) = 0;
            SPELL_NARROWEST(ai) = 0;
            enemy->body->place(enemy->posX, enemy->posY, enemy->posZ + enemy->zOffset, 1, 0);
            enemy->body->set_active(0);
            enemy->body->set_visible(0);
            ai->waitTimer = *(wander->wait + rand_below(4, mt19937_next()));

            steps->now = enemy_wait;
            steps->afterWait = enemy_start_stroll;
            ai->steps.next = magikoopa_wander;
            return;
        }

        /* the wait for the re-aim counts down */
        if (ai->index != 0)
            ai->index--;

        ai->timer--;
        break;
    }

    case SPELL_FLIES_STRAIGHT:
        /* a spell that flies on straight: it moves and shrinks, then it is gone */
        enemy->body->posX += enemy->body->speedX;
        enemy->body->posY += enemy->body->speedY;
        enemy->body->step_tweens();

        /* bit2, bit3: the spell is as narrow and as low as it gets */
        if (enemy->body->sprite->scaleX <= SPELL_LAST_SCALE)
        {
            enemy->body->stop_scale_x_tween();
            SPELL_NARROWEST(ai) = 1;
        }

        if (enemy->body->sprite->scaleY <= SPELL_LAST_SCALE)
        {
            enemy->body->stop_scale_y_tween();
            SPELL_LOWEST(ai) = 1;
        }

        if (!enemy->body->active || enemy->body->disabled || (SPELL_NARROWEST(ai) && SPELL_LOWEST(ai)))
        {
            enemy->allowsActions = 1;

            /* The spell is over: the Magikoopa waits, then strolls on */
            SPELL_LOWEST(ai) = 0;
            SPELL_NARROWEST(ai) = 0;
            enemy->body->place(enemy->posX, enemy->posY, enemy->posZ + enemy->zOffset, 1, 0);
            enemy->body->set_active(0);
            enemy->body->set_visible(0);
            ai->waitTimer = *(wander->wait + rand_below(4, mt19937_next()));

            steps->now = enemy_wait;
            steps->afterWait = enemy_start_stroll;
            ai->steps.next = magikoopa_wander;
            return;
        }

        break;

    case SPELL_FAILS:
        /* the failed spell's picture ends: it is hidden, then the wait */
        if (enemy->body->sprite->animDone)
        {
            enemy->body->set_visible(0);
            enemy->body->set_active(0);
            ai->waitTimer = 15;

            steps->afterWait = steps->now;
            steps->now = enemy_wait;
            ai->timer++;
        }

        break;

    case SPELL_FAILED:
        /* the failed cast: the Magikoopa holds the wand again, then strolls */
        magikoopa_play_cast(room, enemy, CAST_HOLDS_WAND, 0);
        enemy->state = OBJ_STATE_PLAY;
        enemy->sprite->endMode = ANIM_LOOP;
        ai->waitTimer = 60;

        steps->now = enemy_wait;
        steps->afterWait = enemy_start_stroll;
        ai->steps.next = magikoopa_wander;
        break;
    }

    /* the scale is the Magikoopa's, not the spell's */
    enemy->body->boxWidth = spell_box_width(enemy->sprite->scaleY);
    enemy->body->boxHeight = spell_box_height(enemy->sprite->scaleY);
    enemy->body->boxDepth = spell_box_depth(enemy->sprite->scaleY);
}

/* Sets up the spell object: its place, picture, and the jump, animation and wait values. */
static void magikoopa_spell_init(EnemyBody *spell)
{
    FieldObjWander *wander = &spell->ai.params.wander;

    /* the spell starts where the Magikoopa stands */
    spell->place(spell->enemy->posX, spell->enemy->posY, spell->enemy->posZ + spell->enemy->zOffset, 1, 0);
    spell->state = OBJ_STATE_TURN_PLAY;
    sprite_set_anim(spell->sprite, SPELL_ANIM_FLIES, -1, NULL, 0);
    spell->stoppedByTiles = 1;
    spell->airborne = 0;
    spell->followsFloor = 0;
    spell->activeOffscreen = 0;
    spell->shadowKind = SHADOW_SMALL;
    spell->hasShadow = 1;

    MagikoopaParams *params = spell->ai.tables[AI_PARAMS];

    /* the jump, animation, wait and speeds come from the parameters */
    CpuCopy16(params->bodyJumpSpeed, wander->jumpSpeed, 8);
    wander->jumpGravity[0] = params->bodyJumpGravity[0];
    wander->jumpGravity[1] = params->bodyJumpGravity[1];
    wander->jumpGravity[2] = params->bodyJumpGravity[2];
    wander->jumpGravity[3] = params->bodyJumpGravity[3];

    wander->animSpeed[0] = params->bodyAnimSpeed[0];
    wander->animSpeed[1] = params->bodyAnimSpeed[1];
    wander->animSpeed[2] = params->bodyAnimSpeed[2];
    wander->animSpeed[3] = params->bodyAnimSpeed[3];

    wander->wait[0] = params->bodyWait[0];
    wander->wait[1] = params->bodyWait[1];
    wander->wait[2] = params->bodyWait[2];
    wander->wait[3] = params->bodyWait[3];
    CpuCopy16(params->bodySpeed, wander->speed, 8);
}

/* Turns the Magikoopa to the bro if asked, and shows the pose of the cast phase. */
static void magikoopa_play_cast(Room *room, FieldObj *enemy, u16 phase, u8 turns)
{
    FieldObjWander *wander = &enemy->ai.params.wander;
    u32 pose;

    enemy->sprite->animSpeed = *(wander->animSpeed + rand_below(4, mt19937_next()));
    enemy->state = OBJ_STATE_PLAY;

    /* if asked, the Magikoopa turns to face the bro */
    if (turns)
    {
        FieldObj *target = room->target_bro();
        s32 dx = target->posX - enemy->posX;
        s32 dy = target->posY - enemy->posY;

        /* Turns the object to the side on which its target, (dx, dy) away, is farther off */
        s32 absDx = abs(dx);
        s32 absDy = abs(dy);
        if (absDx > absDy)
        {
            enemy->sprite->anim = DIR4_RIGHT;
            enemy->sprite->flipX = dx >> 31;
            enemy->dir = dx < 0 ? DIR8_LEFT : DIR8_RIGHT;
        }
        else
        {
            enemy->sprite->anim = dy >= 0 ? DIR4_DOWN : DIR4_UP;
            s32 down = dy >= 0 ? DIR8_DOWN : DIR8_UP;
            enemy->dir = down;
        }
    }

    /* the pose of the phase, in the direction it faces */
    switch (phase)
    {
    case CAST_RAISES_WAND:
        pose = gFrameAttrTable[enemy->dirMode * 16 + enemy->dir + 8];
        pose += MAGIKOOPA_RAISES_WAND;
        break;

    case CAST_SWINGS_WAND:
        pose = gFrameAttrTable[enemy->dirMode * 16 + enemy->dir + 8];
        pose += MAGIKOOPA_SWINGS_WAND;
        break;

    case CAST_HOLDS_WAND:
        pose = gFrameAttrTable[enemy->dirMode * 16 + enemy->dir + 8];
        pose += MAGIKOOPA_HOLDS_WAND;
        break;

    default:
        return;
    }

    enemy->set_dir_anim(pose, 0);
    enemy->sprite->endMode = ANIM_HOLD_LAST;
}

/* Puts the spell in front of the wand and shows it. */
static void magikoopa_place_spell(Enemy *enemy, u8 flies)
{
    FieldObj *spell = enemy->body;
    s32 x, y;

    if (flies)
    {
        switch (gFrameAttrTable[enemy->dirMode * 16 + enemy->dir + 8])
        {
        case DIR4_UP:
            x = enemy->posX - 6 * ONE_PIXEL;
            y = enemy->posY - 21 * ONE_PIXEL;
            break;

        case DIR4_RIGHT:
            x = enemy->posX + 18 * ONE_PIXEL;
            y = enemy->posY - 6 * ONE_PIXEL;
            break;

        case DIR4_DOWN:
            x = enemy->posX + 5 * ONE_PIXEL;
            y = enemy->posY + 0;
            break;

        case DIR4_LEFT:
            x = enemy->posX - 18 * ONE_PIXEL;
            y = enemy->posY;
            break;
        }
    }
    else
    {
        switch (gFrameAttrTable[enemy->dirMode * 16 + enemy->dir + 8])
        {
        case DIR4_UP:
            x = enemy->posX - 6 * ONE_PIXEL;
            y = enemy->posY - 21 * ONE_PIXEL;
            break;

        case DIR4_RIGHT:
            x = enemy->posX + 18 * ONE_PIXEL;
            y = enemy->posY + 0;
            break;

        case DIR4_DOWN:
            x = enemy->posX + 5 * ONE_PIXEL;
            y = enemy->posY + 10 * ONE_PIXEL;
            break;

        case DIR4_LEFT:
            x = enemy->posX - 18 * ONE_PIXEL;
            y = enemy->posY;
            break;
        }
    }

    /* the spell hangs 6 pixels above the floor */
    spell->place(x, y, enemy->posZ + enemy->zOffset + 6 * ONE_PIXEL, 1, 0);

    /* the picture is the flying one or the failing one */
    if (flies)
        sprite_set_anim(spell->sprite, SPELL_ANIM_FLIES, -1, NULL, 0);
    else
        sprite_set_anim(spell->sprite, SPELL_ANIM_FAILS, -1, NULL, 0);

    sprite_step_anim(spell->sprite);
    spell->set_active(1);
    spell->set_visible(1);
}

/* ==========================================================================
 * The boxes of the spells, and the Magikoopa's start
 * ========================================================================== */

static u32 spell_box_depth(s16 scale)
{
    /* The larger the spell is drawn, the larger its box */
    if (scale <= 208)
        return 4 * ONE_PIXEL;
    if (scale <= 256)
        return 6 * ONE_PIXEL;
    if (scale <= 304)
        return 6 * ONE_PIXEL;
    if (scale <= 352)
        return 7 * ONE_PIXEL;

    if (scale <= 400)
        return 8 * ONE_PIXEL;
    if (scale <= 448)
        return 8 * ONE_PIXEL;
    if (scale <= 512)
        return 10 * ONE_PIXEL;

    return 0;
}

static u32 spell_box_height(s16 scale)
{
    /* The larger the spell is drawn, the larger its box */
    if (scale <= 208)
        return 5 * ONE_PIXEL;
    if (scale <= 256)
        return 7 * ONE_PIXEL;
    if (scale <= 304)
        return 9 * ONE_PIXEL;
    if (scale <= 352)
        return 11 * ONE_PIXEL;

    if (scale <= 400)
        return 12 * ONE_PIXEL;
    if (scale <= 448)
        return 13 * ONE_PIXEL;
    if (scale <= 512)
        return 15 * ONE_PIXEL;

    return 0;
}

static u32 spell_box_width(s16 scale)
{
    /* The larger the spell is drawn, the larger its box */
    if (scale <= 208)
        return 8 * ONE_PIXEL;
    if (scale <= 256)
        return 10 * ONE_PIXEL;
    if (scale <= 304)
        return 10 * ONE_PIXEL;
    if (scale <= 352)
        return 12 * ONE_PIXEL;
    if (scale <= 400)
        return 12 * ONE_PIXEL;

    if (scale <= 448)
        return 18 * ONE_PIXEL;
    if (scale <= 512)
        return 20 * ONE_PIXEL;

    return 0;
}

void magikoopa_start(Room *room, Enemy *enemy)
{
    enemy->startsWithBody = 1;
    enemy->body->allowsActions = 0;
    enemy_load_wander_raw(enemy);
    magikoopa_spell_init(enemy->body);
    enemy->hidesBodyForBattle = 1;

    enemy->ai.index = 0;
    enemy->ai.ready = 0;
    enemy->ai.state = enemy_run;
    enemy->ai.steps.now = enemy_start_stroll;
    enemy->ai.steps.next = magikoopa_wander;
}

/* Its sensor box lies in front of it. */
static bool magikoopa_sees(FieldObj *enemy, FieldObj *bro)
{
    s16 box[BOX_SIZE];

    enemy_load_box_mirrored(box, enemy, BOX_IN_SENSOR | BOX_S16, BOO_REACH);
    return obj_reaches(box, enemy, bro, 48, 48) != 0;
}

static s16 spell_scale(s8 kind)
{
    if (kind == 0)
        return 0x100;
    if (kind == 1)
        return 0x180;
    if (kind > 1)
        return 352;

    return 16;
}
