/* Battle commands: attacks, defeat, hit points, scrolls, menus, turns, speech boxes and emotes. */

#include "global.h"
#include "battle/actor.h"
#include "battle/battle_draw.h"
#include "battle/battle_engine.h"
#include "battle/battle_hud.h"
#include "battle/battle_map.h"
#include "battle/battle_setup.h"
#include "battle/battle_sprites.h"
#include "battle/battle_steps.h"
#include "battle/game_over.h"
#include "battle/turn.h"
#include "gfx/palette_fader.h"
#include "gfx/sprite.h"
#include "gfx/sprite_alloc.h"
#include "math/mt19937.h"
#include "script/battle_event_cmds.h"
#include "script/battle_script.h"
#include "script/battle_slots.h"
#include "script/battle_values.h"
#include "struct/actor.h"
#include "struct/actor_part.h"
#include "struct/battle_work.h"
#include "struct/dir.h"
#include "struct/emote.h"
#include "struct/map_units.h"
#include "struct/palette_fader.h"
#include "struct/part_template.h"
#include "struct/script.h"
#include "struct/sprite.h"
#include "struct/sys.h"
#include "struct/text_obj.h"
#include "struct/world.h"
#include "system/interwork_glue.h"
#include "system/ram_routines.h"
#include "text/speech_box.h"

/* ==========================================================================
 * Attacks and HP
 * ========================================================================== */

/* The same as battle_script_set_events */
static inline void script_raise_event(struct BattleScript *script, u32 mask)
{
    script->state->vars[SCRIPT_VAR(BATTLE_VAR_FLAGS)] |= mask;
}

static inline void thread_set_flags(struct ScriptThread *thread, u32 flags)
{
    thread->flags = flags;
}

/* A random slot of a side; `target` when the side is empty */
static inline void pick_side_slot(u32 *target, s32 side)
{
    s16 i = 0;
    s16 matches = 0;

    for (; i < 8; i++)
    {
        struct ActorPart *other = gWorld->slots[i];

        if (other != NULL && other->body.mode.side == side)
        {
            matches++;
            if (rand_below(matches, mt19937_next()) == 0)
                *target = i;
        }
    }
}

/* An argument this low leaves the actor's variable as it is */
#define KEEP_VAR -0x10000

/* The actor attacks slot args[0] with attack args[1]. args[2]: bit 0 lets the thread wait for its end, with
 * bit 1 it is enemy_start_attack_alone. args[3..5] are the first three words of the attack's own values
 * unless they are KEEP_VAR or less. */
static inline void attack_from_script(struct BattleScript *script, struct ScriptThread *thread,
                                      struct ActorPart *part, u32 *args)
{
    gWorld->ko.acted = 1;

    if (args[2] & 2)
        enemy_start_attack_alone(&part->body, &gWorld->slots[args[0]]->body, args[1]);
    else
        enemy_start_attack(&part->body, &gWorld->slots[args[0]]->body, args[1]);

    if (args[2] & 1)
        thread->flags |= BATTLE_SCRIPT_WAIT_ATTACK;
    if ((s32)args[3] > KEEP_VAR)
        part->body.work.vars[0] = args[3];
    if ((s32)args[4] > KEEP_VAR)
        part->body.work.vars[1] = args[4];
    if ((s32)args[5] > KEEP_VAR)
        part->body.work.vars[2] = args[5];

    if (gWorld->stateTask.fn != turn_run_action)
    {
        script_raise_event(script, BATTLE_EVENT_ENEMY_ATTACK);
        gWorld->stateTask.timer = 10;
        gWorld->stateTask.fn = turn_resume_action;
    }
}

/* The slot of the thread attacks slot args[0]; above 8 it is a random one, 15 of the bros, else of the
 * enemies. Waits while the slot is busy (unless args[2] bit 2 is set) and, with args[6], until a bro who is
 * down has been picked up. */
u32 cmd_own_attack(struct BattleScript *script, struct BattleThread *thread, u32 *args)
{
    struct ActorPart *slot;
    s32 target;
    s32 side;

    gWorld->active = gWorld->slots[thread->slot];
    slot = gWorld->active;
    if ((args[2] & 4) == 0 && slot->body.state != NULL)
    {
        thread->thread.pc = thread->thread.cmdStart;
        return 0;
    }

    if (args[6] != 0 && !gWorld->ko.acted && gWorld->ko.state != KO_NONE && !gWorld->brosFlags.carrying &&
        ((gWorld->heroes[0]->status | gWorld->heroes[1]->status) & STATUS_NO_TURN) == 0)
    {
        if (gWorld->ko.state != KO_PICKING_UP)
        {
            late_task_add(ko_pick_up_start, NULL);
            gWorld->ko.state = KO_PICKING_UP;
        }

        thread->thread.pc = thread->thread.cmdStart;
        return 0;
    }

    target = args[0];
    if (target > 8)
    {
        side = SIDE_ENEMY;
        if (target == 15)
            side = SIDE_HERO;
        pick_side_slot(&args[0], side);
    }

    attack_from_script(script, &thread->thread, slot, args);
    return 0;
}

/* The same for slot args[0]; the other arguments follow. */
u32 cmd_slot_attack(struct BattleScript *script, struct ScriptThread *thread, u32 *args)
{
    struct ActorPart *slot = gWorld->active = gWorld->slots[*args++];
    s32 target;
    s32 side;

    if ((args[2] & 4) == 0 && slot->body.state != NULL)
    {
        thread->pc = thread->cmdStart;
        return 0;
    }

    if (args[6] != 0 && !gWorld->ko.acted && gWorld->ko.state != KO_NONE && !gWorld->brosFlags.carrying &&
        ((gWorld->heroes[0]->status | gWorld->heroes[1]->status) & STATUS_NO_TURN) == 0)
    {
        if (gWorld->ko.state != KO_PICKING_UP)
        {
            late_task_add(ko_pick_up_start, NULL);
            gWorld->ko.state = KO_PICKING_UP;
        }

        thread->pc = thread->cmdStart;
        return 0;
    }

    target = args[0];
    if (target > 8)
    {
        side = SIDE_ENEMY;
        if (target == 15)
            side = SIDE_HERO;
        pick_side_slot(&args[0], side);
    }

    attack_from_script(script, thread, slot, args);
    return 0;
}

enum SlotRemove
{
    SLOT_STARTS_AGAIN, /* at its place */
    SLOT_DEFEATED,
    SLOT_LEAVES_GROUP,  /* it is taken away */
    SLOT_REMOVED,       /* part_remove */
    SLOT_RELEASED,      /* part_release */
    SLOT_GROUP_DEFEATED /* it and its group */
};

/* args[0] picks what happens to slot args[1] (enum SlotRemove). Waits while it must not fall. */
u32 cmd_slot_remove(void *unused0, struct ScriptThread *thread, u32 *args)
{
    struct ActorPart *slot;
    struct ActorPart *home;

    switch (*args++)
    {
    case SLOT_STARTS_AGAIN:
        home = gWorld->slots[args[0]];
        place_part_in_slot(args[0], home->id, HOME_PX(home), home->attackFlags.flip, 0);
        load_slot_effects(args[0]);
        sprite_show(home->body.sprite);
        break;

    case SLOT_DEFEATED:
        slot = gWorld->slots[args[0]];
        if (slot->battleFlags.staysUp)
        {
            thread->pc = thread->cmdStart;
            return 0;
        }

        enemy_defeat(&slot->body);
        slot->status = 0;
        break;

    case SLOT_REMOVED:
        part_remove(gWorld->slots[args[0]]);
        break;

    case SLOT_LEAVES_GROUP:
        slot = gWorld->slots[args[0]];
        part_release(slot);
        part_leave_ring(slot);
        break;

    case SLOT_RELEASED:
        part_release(gWorld->slots[args[0]]);
        break;

    case SLOT_GROUP_DEFEATED:
        slot = gWorld->slots[args[0]];
        if (slot->battleFlags.staysUp)
        {
            thread->pc = thread->cmdStart;
            return 0;
        }

        enemy_defeat_all_parts(&slot->body);
        slot->status = 0;
        break;
    }

    return 1;
}

/* Takes args[2] HP from slot args[0] (args[1] is 0) or gives them back (1) and shows the number. A slot
 * without HP is defeated; waits while it must not fall. */
u32 cmd_slot_change_hp(void *unused0, struct ScriptThread *thread, u32 *args)
{
    struct ActorPart *slot;
    s32 op;
    s32 amount;
    s32 kind;
    s32 hp;
    s32 maxHp;

    slot = gWorld->slots[*args++];
    op = *args++;
    switch (op)
    {
    case 0:
        amount = *args;
        kind = 0;

        if (slot->hp <= amount)
        {
            if (slot->battleFlags.staysUp)
            {
                thread->pc = thread->cmdStart;
                return 0;
            }

            enemy_defeat(&slot->body);
            slot->hp = 0;
            slot->status = 0;
        }
        else
        {
            slot->hp -= amount;
        }
        break;

    case 1:
        amount = *args;
        kind = 3;
        if (slot->hp + amount > slot->maxHp)
            amount = slot->maxHp - slot->hp;
        slot->hp += amount;
        break;
    }

    actor_show_number(&slot->body, amount, kind, 0, 0, 0);
    return 1;
}

/* ==========================================================================
 * Pausing, parts and damage
 * ========================================================================== */

/* args[0] even: stops the actor whose turn it is and the object it uses, odd: they go on. */
u32 cmd_pause_active(void *unused0, void *unused1, u32 *args)
{
    struct ActorPart *actor = gWorld->active;
    struct Actor *child = actor->body.child;

    switch ((s32)args[0])
    {
    case 0:
    case 2:
        actor->body.showFlags.paused = 1;
        if (actor->body.sprite != NULL)
            actor->body.sprite->flags.hold = 1;

        if (child != NULL)
        {
            child->showFlags.paused = 1;
            if (child->sprite != NULL)
                child->sprite->flags.hold = 1;
        }
        break;

    case 1:
    case 3:
        actor->body.showFlags.paused = 0;
        if (actor->body.sprite != NULL)
            actor->body.sprite->flags.hold = 0;

        if (child != NULL)
        {
            child->showFlags.paused = 0;
            if (child->sprite != NULL)
                child->sprite->flags.hold = 0;
        }
        break;
    }

    return 1;
}

/* args[1] bit 0 is what to set for slot args[0] (SCRIPT_OWN_OBJECT: that of the thread): with bit 1 whether
 * hits leave its pose alone, else whether it takes no damage and shows none. */
u32 cmd_slot_set_hit_flags(void *unused0, struct BattleThread *thread, u32 *args)
{
    struct ActorPart *slot;
    s32 arg;
    s32 mode;
    s32 on;

    if (args[0] == SCRIPT_OWN_OBJECT)
        args[0] = thread->slot;
    slot = gWorld->slots[*args++];
    arg = *args;

    mode = arg >> 1;
    switch (mode)
    {
    case 0:
        on = arg & 1;
        slot->body.touchFlags.noDamage = on;
        slot->body.showFlags.noPopup = on;
        slot->body.showFlags.noPopupNext = on;
        break;

    case 1:
        /* mode is 1 here, so this is the same bit */
        slot->body.showFlags.noPose = arg & mode;
        slot->body.showFlags.noPoseNext = arg & mode;
        break;
    }

    return 1;
}

enum PlacePart
{
    PART_LOAD_GRAPHICS, /* of part args[2] into one of three places (args[1]) */
    PART_DO_NOTHING,
    PART_PUT_IN_SLOT /* part args[1] into slot args[2] */
};

/* args[0]: enum PlacePart */
u32 cmd_place_part(void *unused0, void *unused1, u32 *args)
{
    s32 value;
    struct ActorPart *home;

    switch ((s32)*args++)
    {
    case PART_LOAD_GRAPHICS:
        if (args[0] == 0)
            value = gWorld->gfxSizes.size0;
        else if (args[0] == 1)
            value = gWorld->gfxSizes.size1;
        else
            value = gWorld->gfxSizes.size2;

        if (gWorld->partGfx[args[0]] != 0)
            sprite_block_free((void *)gWorld->partGfx[args[0]]);
        gWorld->partGfx[args[0]] =
            (u32)sprite_load_tiles(gPartTemplates[args[1]].setup->spriteId, value, -1, 1);
        break;

    case PART_DO_NOTHING:
        if ((s32)args[0] >= 0)
            world_slot_cmd_nop();
        break;

    case PART_PUT_IN_SLOT:
        home = gWorld->slots[args[1]];

        /* value: the place flag */
        place_part_in_slot(args[1], args[0], HOME_PX(home), 1, value = args[2] == 0);
        load_slot_effects(args[1]);
        break;
    }

    return 1;
}

/* Swaps two values by way of `old`, a word */
#define SWAP(old, a, b)           \
    {                             \
        old = (s32)(a);           \
        a = b;                    \
        b = (__typeof__(b))(old); \
    }

enum LoadOrSwap
{
    LOAD_SPRITE, /* the graphics of sprite args[1] */
    LOAD_EFFECT, /* those of effect args[1] */
    SWAP_SLOTS,  /* args[1] and args[2] change places */
    CHANGE_SETUP /* slot args[1] gets the setup of part args[2] */
};

/* args[0]: enum LoadOrSwap */
u32 cmd_load_or_swap_parts(void *unused0, void *unused1, u32 *args)
{
    struct ActorPart *a;
    struct ActorPart *b;
    struct ActorPart *obj;
    struct Sprite *spriteA;
    struct Sprite *spriteB;
    u32 activeA;
    u32 activeB;
    s32 old;
    s32 pos;

    switch ((s32)*args++)
    {
    case LOAD_SPRITE:
        load_sprite_tiles(args[0]);
        load_sprite_tile_map(args[0]);
        break;

    case LOAD_EFFECT:
        load_effect_sprites(args[0]);
        load_effect_tile_maps(args[0]);
        break;

    case SWAP_SLOTS:
        a = gWorld->slots[args[0]];
        b = gWorld->slots[args[1]];
        SWAP(old, a->setup, b->setup)
        SWAP(old, a->id, b->id)
        SWAP(old, a->body.ofsX, b->body.ofsX)
        SWAP(old, a->body.ofsY, b->body.ofsY)
        SWAP(old, a->body.ofsZ, b->body.ofsZ)
        SWAP(old, a->template, b->template)

        spriteA = a->body.sprite;
        spriteB = b->body.sprite;
        a->body.sprite = spriteB;
        b->body.sprite = spriteA;

        activeA = spriteA->flags.hidden;
        activeB = spriteB->flags.hidden;

        if (activeA)
        {
            if (!activeB)
                PLAY_SPRITE(&b->body, REST_ACTION, OWN_SPRITE);
        }
        else if (activeB)
        {
            sprite_hide(spriteA);
        }

        if (activeB)
        {
            if (!activeA)
                PLAY_SPRITE(&a->body, REST_ACTION, OWN_SPRITE);
        }
        else if (activeA)
        {
            sprite_hide(spriteB);
        }

        SWAP(pos, a->body.posX, b->body.posX)
        SWAP(pos, a->body.posY, b->body.posY)
        SWAP(pos, a->body.posZ, b->body.posZ)
        break;

    case CHANGE_SETUP:
        obj = gWorld->slots[args[0]];
        obj->setup = gPartTemplates[args[1]].setup;
        obj->body.ofsX = obj->setup->ofsX;
        obj->body.ofsY = obj->setup->ofsY;
        obj->body.ofsZ = obj->setup->ofsZ;
        break;
    }

    return 1;
}

/* Slot args[0] gets the damage the thread's slot has got, shown as far from it as here. */
u32 cmd_own_pass_damage(struct BattleScript *script, struct BattleThread *thread, u32 *args)
{
    u8 srcIdx;
    struct ActorPart *dst;
    struct ActorPart *src;
    struct Actor *dstSprite;
    struct Actor *srcSprite;
    u16 v;
    s16 *field;

    if (script->state->curThread <= 6)
        srcIdx = thread->slot;
    else
        srcIdx = script->state->curThread - 7;

    dst = gWorld->slots[*args];
    dstSprite = &dst->body;

    src = gWorld->slots[srcIdx];
    srcSprite = &src->body;

    dst->body.attacker = src->body.attacker;
    v = src->body.hitEffect;
    dst->body.hitEffect = v;
    dst->body.damage = src->body.damage;

    field = &src->body.popupX;
    v = TO_PIXELS(dstSprite->baseX - srcSprite->baseX) + *field;
    dst->body.popupX = v;
    field = &src->body.popupY.start;
    v = TO_PIXELS(dstSprite->baseY - srcSprite->baseY) + *field;
    field = &dst->body.popupY.start;
    *field = v;
    field = &src->body.popupZ;
    v = TO_PIXELS(dstSprite->baseZ - srcSprite->baseZ) + *field;
    dst->body.popupZ = v;
    dst->body.attacker = NULL;

    return 1;
}

/* ==========================================================================
 * The camera
 * ========================================================================== */

/* Arguments: 1 for up and down, the frames of the shake (its sign is dropped), how far it goes, the number
 * of swings. */
u32 cmd_battle_start_shake(struct BattleScript *script, void *unused, s32 *args)
{
    script->state->shakeCtrl.vertical = *args++;
    if (*args < 0)
        *args = -*args;
    script->state->shake.timer = script->state->shake.period = args[0] / args[1];
    args++;
    script->state->shake.amplitude = *args++;
    script->state->shakeCtrl.swings = *args;
    script->state->shakeCtrl.stop = 2;

    return 1;
}

/* Scrolls the camera args[1] pixels in a direction (args[0]: enum Dir8) at speed args[2]. With args[3]
 * nothing else happens in the thread meanwhile. */
u32 cmd_battle_scroll_in_direction(void *unused0, struct ScriptThread *thread, u32 *args)
{
    s32 scaled;
    s32 diagonal;

    scaled = SQRT(2 * 16 * 16) * args[1];
    diagonal = scaled / 32;
    gWorld->scrollDY = 0;
    gWorld->scrollDX = 0;

    switch (args[0])
    {
    case DIR8_UP:
        gWorld->scrollDY = -args[1];
        break;

    case DIR8_UP_RIGHT:
        gWorld->scrollDX = diagonal;
        gWorld->scrollDY = -diagonal;
        break;

    case DIR8_RIGHT:
        gWorld->scrollDX = args[1];
        break;

    case DIR8_DOWN_RIGHT:
        gWorld->scrollDX = diagonal;
        gWorld->scrollDY = diagonal;
        break;

    case DIR8_DOWN:
        gWorld->scrollDY = args[1];
        break;

    case DIR8_DOWN_LEFT:
        gWorld->scrollDX = -diagonal;
        gWorld->scrollDY = diagonal;
        break;

    case DIR8_LEFT:
        gWorld->scrollDX = -args[1];
        break;

    case DIR8_UP_LEFT:
        gWorld->scrollDX = -diagonal;
        gWorld->scrollDY = -diagonal;
        break;
    }

    gWorld->scrollStartX = battle_map_camera_x(gWorld->battleMap);
    gWorld->scrollStartY = battle_map_camera_y(gWorld->battleMap);
    gWorld->scrollSpeed = SPEED_BYTE_16THS(args[2]);
    gWorld->scrollProgress = 0;
    thread_set_flags(thread, thread->flags |
                                 (args[3] ? (SCRIPT_WAIT_SCROLL | BATTLE_SCRIPT_HOLD) : SCRIPT_WAIT_SCROLL));

    return 0;
}

/* Scrolls the camera by (args[0], -args[1]) pixels at speed args[2]. With args[3] nothing else happens in the
 * thread meanwhile. */
u32 cmd_battle_scroll(void *unused0, struct ScriptThread *thread, u32 *args)
{
    gWorld->scrollStartX = battle_map_camera_x(gWorld->battleMap);
    gWorld->scrollStartY = battle_map_camera_y(gWorld->battleMap);
    gWorld->scrollDX = *args++;
    gWorld->scrollDY = *args++;
    gWorld->scrollSpeed = SPEED_BYTE_16THS(*args);
    gWorld->scrollProgress = 0;
    thread_set_flags(thread, thread->flags |
                                 (args[1] ? (SCRIPT_WAIT_SCROLL | BATTLE_SCRIPT_HOLD) : SCRIPT_WAIT_SCROLL));

    return 0;
}

/* ==========================================================================
 * Menus, fades and turns
 * ========================================================================== */

/* args[0] bit 0 clear: the menu opens. Set: the screen fades to black (bit 1: white) and its palettes are
 * kept, or, when no bro is left and bit 2 is clear, the game is over. */
u32 cmd_open_menu_or_fade(void *unused0, void *unused1, u32 *args)
{
    u32 flags;
    s32 colour;
    struct PaletteFader *fader;

    flags = *args;
    if ((flags & 1) != 0)
    {
        if ((flags & 4) != 0 || gWorld->heroesLeft != 0)
        {
            MEM_COPY(BG_PALETTE(0), gWorkBuf->savedPalettes, PLTT_SIZE);
            gWorld->turnFlags.fadedOut = 1;
            fader = gWorld->fader;

            if ((*args & 2) != 0)
                colour = RGB_WHITE;
            else
                colour = 0;

            palette_fade_start(fader, PALETTE_FADE_OUT, colour, 16, ALL_PALETTES, ALL_PALETTES, NULL, NULL);
        }
        else
        {
            game_over_start();
        }
    }
    else
    {
        gWorld->turnFlags.menuOpen = 1;
    }

    return 1;
}

enum TurnCmd
{
    TURN_FORGET_TARGETS, /* whom the bros attacked last */
    TURN_START_ACTION,   /* the choice of a command ends */
    TURN_FREE_KEYS
};

/* args[0]: enum TurnCmd */
u32 cmd_battle_turn(void *unused0, void *unused1, s32 *args)
{
    s32 i;
    struct ActorPart *fig;

    switch (*args)
    {
    case TURN_FORGET_TARGETS:
        gWorld->lastTarget[0] = gWorld->lastTarget[1] = NO_LAST_TARGET;
        break;

    case TURN_START_ACTION:
        command_ring_close(gWorld->commandRing);
        cursor_release();
        info_line_start_slide_out();
        hint_window_start_slide_out();
        PLAY(&gWorld->active->body, HERO_STAND);
        gWorld->command = NOT_PICKED;

        for (i = 0; i < 2; i++)
        {
            fig = gWorld->heroes[i];
            if (fig != NULL && fig->hp != 0)
                actor_walk_home(&fig->body);
        }

        gWorld->stateTask.fn = turn_run_action;
        break;

    case TURN_FREE_KEYS:
        gWorld->blockedKeys = 0;
        gWorld->hitFlags.blocksKeys = 0;
        break;
    }

    return 1;
}

/* ==========================================================================
 * Speech boxes and emotes
 * ========================================================================== */

/* Shows a text in a speech box beside slot args[1]. */
u32 cmd_slot_speech_box(struct BattleScript *script, struct TextLayer *unused1, void *unused2, u32 *args)
{
    s32 left;
    s32 top;
    s16 height;
    s16 tailX;
    u8 rows;
    u32 flags;

    slot_screen_pos(script, args[1], &left, &top, NULL);
    height = slot_actor(args[1])->ofsZ;
    tailX = left;
    rows = gTextBoxHeights[(u8)args[2]];

    flags = SPEECH_BOX_FLAGS(args[3]);
    SPEECH_BOX_FIT_ROWS(rows, flags);
    if ((flags & SPEECH_BOX_SIDE) == 0)
    {
        SPEECH_BOX_PICK_SIDE(top, rows, height, flags);
    }
    else if (flags & SPEECH_BOX_TAIL_SLANTED)
    {
        SPEECH_BOX_SLANT_TAIL(tailX, flags);
    }

    SPEECH_BOX_SHOW(script->bgText, args, left, top, tailX, rows, height, flags, 216);
    return 1;
}

/* Shows emote args[1] at (args[3], args[4]) for args[5] frames (EMOTE_USUAL_TIME: as long as usual), with
 * args[2] above slot args[0]. */
u32 cmd_battle_show_emote(struct BattleScript *script, void *unused, s32 *args)
{
    s32 offsetX;
    s32 offsetY;
    u8 slot;

    offsetY = 0;
    offsetX = 0;

    if (args[2] != 0)
    {
        slot_screen_pos(script, *args, &offsetX, &offsetY, NULL);
        offsetY -= slot_actor(args[0])->ofsZ;
    }

    if (args[5] == EMOTE_USUAL_TIME)
        args[5] = gEmoteDurations[args[1]];
    slot = battle_emote_show(script->emotes, args[0], args[1], args[2], args[3], args[4], args[5]);

    /* always: without a free slot it is NO_EMOTE */
    if (slot != 0x3F)
    {
        struct Emote *entry = &script->emotes->entries[slot];

        entry->offsetX = offsetX;
        entry->offsetY = offsetY;
        emote_place_inline(script->emotes, slot);
    }

    return 1;
}

/* ==========================================================================
 * Keeping an animation
 * ========================================================================== */

/* Keeps the sprite, the action and the flip of a slot for slot_restore_anim. */
void slot_save_anim(void *unused0, s16 idx)
{
    struct Actor *obj;
    struct Sprite *sprite;

    obj = slot_actor(idx);
    sprite = obj->sprite;
    if (sprite != NULL)
    {
        obj->returnSprite = SPRITE_ID(sprite);
        obj->returnAction = obj->sprite->anim;
        if (idx <= 7)
            obj->mode.savedFlip = gWorld->slots[idx]->attackFlags.flip;
    }
}

void slot_restore_anim(void *unused0, s16 idx)
{
    struct Actor *obj;

    obj = slot_actor(idx);
    if (idx <= 7)
        gWorld->slots[idx]->attackFlags.flip = obj->mode.savedFlip;

    if (obj->sprite != NULL)
    {
        obj->sprite->oam.flipX = obj->mode.savedFlip;
        PLAY_SPRITE(obj, obj->returnAction, obj->returnSprite);
        obj->returnAction = 0;
        obj->returnSprite = 0;
    }
}

/* Goes to a frame of the slot's animation without losing its flip, depth and callback. */
void slot_set_frame(void *unused0, s16 idx, s32 frameArg)
{
    s16 frame = frameArg;
    struct Actor *obj;
    struct Sprite *sprite;

    obj = slot_actor(idx);
    sprite = obj->sprite;
    if (sprite != NULL)
    {
        u8 flip = sprite->oam.flipX;
        u16 depth = sprite->depth;
        SpriteCallback callback = sprite->callback;
        s32 callbackArg = sprite->callbackArg;
        u8 callAlways = sprite->gfx.callAlways;

        sprite_set_anim(sprite, sprite->anim, frame, NULL, 0);
        sprite->oam.flipX = flip;
        sprite->depth = depth;
        sprite->callback = callback;
        sprite->callbackArg = callbackArg;
        sprite->gfx.callAlways = callAlways;
    }
}
