/* How a battle begins: the steps of its setup and the openings. */

#include "global.h"
#include "battle/actor.h"
#include "battle/battle_draw.h"
#include "battle/battle_engine.h"
#include "battle/battle_map.h"
#include "battle/battle_screen.h"
#include "battle/battle_setup.h"
#include "battle/battle_sprites.h"
#include "battle/battle_task.h"
#include "battle/battle_vram.h"
#include "battle/status.h"
#include "battle/tile_window.h"
#include "battle/turn.h"
#include "effect/battle_effects.h"
#include "gba/oam.h"
#include "gfx/archive.h"
#include "gfx/sprite.h"
#include "gfx/sprite_alloc.h"
#include "math/mt19937.h"
#include "script/battle_script.h"
#include "script/battle_threads.h"
#include "struct/actor.h"
#include "struct/actor_part.h"
#include "struct/battle_params.h"
#include "struct/battle_work.h"
#include "struct/bros_attack.h"
#include "struct/emote.h"
#include "struct/items.h"
#include "struct/map_units.h"
#include "struct/obj_list_head.h"
#include "struct/palette_fader.h"
#include "struct/part_template.h"
#include "struct/party.h"
#include "struct/script.h"
#include "struct/sprite.h"
#include "struct/sprite_node.h"
#include "struct/sys.h"
#include "struct/task.h"
#include "struct/tile_window.h"
#include "struct/unpack_job.h"
#include "struct/world.h"
#include "system/dma_queue.h"
#include "system/hardware.h"
#include "system/heap.h"
#include "system/interwork_glue.h"
#include "system/ram_routines.h"
#include "system/task.h"
#include "system/unpack.h"

extern const BattleGfxSizes gBattleGfxSizes[];
extern u16 gItemSpriteList[];
struct SpriteNode;

/* Ends the single ids of a preload list. */
#define PRELOAD_LIST_END 0

static void battle_setup_load_map(TaskNode *task);
static void battle_setup_pick_battle(TaskNode *task);
static void battle_setup_place_parts(TaskNode *task);
static void battle_setup_init_parts(TaskNode *task);
static void battle_setup_make_shadows(TaskNode *task);
static void battle_setup_load_sprites(TaskNode *task);
static void battle_setup_wait_part(TaskNode *task);

static void battle_setup_make_sprites(TaskNode *task);
static void battle_setup_start_script(TaskNode *task);
static void battle_setup_wait_script(TaskNode *task);
static void battle_opening_start(TaskNode *task);
static void battle_opening_end(TaskNode *task);
static void opening_stun_start(TaskNode *task);
static void opening_hurt_start(TaskNode *task);
static void opening_hurt_arrive(TaskNode *task);

static void load_template_sprites(s32 index);
static void opening_jump_start(TaskNode *task);
static void opening_jump_fade_in(TaskNode *task);
static void opening_jump_rise(TaskNode *task);
static void opening_jump_fall(TaskNode *task);
static void opening_jump_land(TaskNode *task);
static void opening_jump_wait_numbers(TaskNode *task);

static void opening_stun_fade_in(TaskNode *task);
static void opening_stun_wait(TaskNode *task);
static void opening_hurt_fade_in(TaskNode *task);
static void opening_hurt_wait_ko(TaskNode *task);
static void opening_trip_start(TaskNode *task);
static void opening_trip_fade_in(TaskNode *task);
static void opening_trip_wait(TaskNode *task);
static void opening_hit_enemies(Actor *obj);

/* ==========================================================================
 * Setting up a battle
 * ========================================================================== */

/* First step of a battle's setup: the fader, the pools of nodes, the VBlank callback, the tile window and
 * the sprites. Each step is a state of World.stateTask and hands on to the next one. */
void battle_setup_start(TaskNode *task)
{
    s32 i;

    gSys.palMask = 0;
    gWorld->fader = new (0, "yBPA", 0) PaletteFader(8, "yBPA", 8);
    gWorld->tally = 0;
    gWorld->uploadState = 16;
    gWorld->taskFree = gWorkBuf->tasks;

    for (i = 0; i < 71; i++)
    {
        TaskNode *pool = gWorkBuf->tasks;
        TaskNode *node = pool + i;

        node->next = &gWorkBuf->tasks[i] + 1;
    }

    gWorkBuf->tasks[i].next = NULL;
    gWorld->nodeFree = gWorkBuf->drawNodes;
    for (i = 0; i < 15; i++)
        gWorkBuf->drawNodes[i].next = &gWorkBuf->drawNodes[i] + 1;

    gWorkBuf->drawNodes[i].next = NULL;
    gWorld->nodePool = gWorkBuf->spriteNodes;

    for (i = 0; i < 127; i++)
    {
        SpriteNode *pool = gWorkBuf->spriteNodes;
        SpriteNode *node = pool + i;

        node->next = &gWorkBuf->spriteNodes[i] + 1;
    }

    gWorkBuf->spriteNodes[i].next = NULL;
    gWorld->frameHook = gSys.irqCallback;

    set_irq_callback(IRQ_SLOT_VBLANK, battle_vblank);
    gWorld->tileWindow = new (0, "yBBG", 0) TileWindow();
    battle_create_sprites();
    battle_fill_palettes();
    task->fn = battle_setup_load_map;
}

/* Makes the map of the battle's background. */
static void battle_setup_load_map(TaskNode *task)
{
    if (!battle_setup_busy())
    {
        gWorld->tileWindow->show();
        battle_clear_bg_vram();
        delete gWorld->battleMap;

        gWorld->battleMap =
            new (0, "yMap", 0) BattleMap(9, "yMap", gWorld->background, 16, 80, gWorld->fader);
        task->fn = battle_setup_pick_battle;
    }
}

/* ==========================================================================
 * Picking the battle and loading the tiles of its enemies
 * ========================================================================== */

/* Picks one of the battles that follow World.battle in gBattles by their chances, starts the script task
 * and loads the tiles of the enemies and of the bros. */
static void battle_setup_pick_battle(TaskNode *task)
{
    u16 objSlotOut;

    if (gWorld->battleMap->phase != 0)
        return;

    /* the battle's script is made now, paused */
    delete gWorld->cur;
    gWorld->cur = new (0, "yBAI", 0) BattleScript(7, "yBAI");
    gWorld->cur->pause();
    gWorld->pickedBattle = &gBattles[gWorld->battle];

    /* a roll from the chances left picks the first battle whose chance covers it */
    u32 pickWeight = gWorld->pickedBattle->flags & BATTLE_CHANCE;
    s32 pickLeft = 100;
    while (pickWeight < rand_below(pickLeft, mt19937_next()))
    {
        gWorld->battle++;
        gWorld->pickedBattle++;
        pickLeft -= pickWeight;
        if (pickLeft < 0)
            pickLeft = 0;

        pickWeight = gWorld->pickedBattle->flags & BATTLE_CHANCE;
    }

    /* the enemies and the tile sizes of the picked battle */
    const BattleEntry *entry = gWorld->pickedBattle;
    const BattleGfxSizes *sizes = &gBattleGfxSizes[entry->gfxSizes];
    UnpackJob **partTiles = gWorld->partGfx;
    const BattleEnemy *enemies = entry->enemies;
    gWorld->gfxSizes = *sizes;

    s32 i;
    i = 0;

    /* the first tile block: the tiles of an enemy, or an empty block if no enemy has one */
    while (1)
    {
        if (enemies[i].gfx == 0)
        {
            partTiles[0] =
                sprite_load_tiles(0, gPartTemplates[enemies[i].id].setup->spriteId, sizes->size0, 1);
            break;
        }

        if (i == 5)
        {
            partTiles[0] = sprite_block_alloc(BLOCK_TILES, sizes->size0 * 32 + 16, 0, 0);
            break;
        }

        i++;
    }

    i = 0;

    /* the second tile block, the same way */
    while (1)
    {
        if (enemies[i].gfx == 1)
        {
            partTiles[1] =
                sprite_load_tiles(0, gPartTemplates[enemies[i].id].setup->spriteId, sizes->size1, 1);
            break;
        }

        if (i == 5)
        {
            partTiles[1] = sprite_block_alloc(BLOCK_TILES, sizes->size1 * 32 + 16, 0, 0);
            break;
        }

        i++;
    }

    i = 0;

    /* the third tile block, the same way */
    while (1)
    {
        if (enemies[i].gfx == 2)
        {
            partTiles[2] =
                sprite_load_tiles(0, gPartTemplates[enemies[i].id].setup->spriteId, sizes->size2, 1);
            break;
        }

        if (i == 5)
        {
            partTiles[2] = sprite_block_alloc(BLOCK_TILES, sizes->size2 * 32 + 16, 0, 0);
            break;
        }

        i++;
    }

    /* the bros' tiles: Mario, then Luigi, if they are in the party */
    if (gWorld->party != PARTY_LUIGI_ALONE)
        load_sprite_tiles(gMarioSetup.spriteId);
    if (gWorld->party != PARTY_MARIO_ALONE)
        load_sprite_tiles(gLuigiSetup.spriteId);

    /* the palette of the battle marks */
    obj_palettes_load(0, PALETTES_BATTLE_MARKS, 0, 0, 0, &objSlotOut, 11);
    task->fn = battle_setup_place_parts;
}

/* ==========================================================================
 * Placing the enemies and the bros in their slots
 * ========================================================================== */

/* Puts the enemies and the bros in their slots and joins the parts of one enemy to rings. */
static void battle_setup_place_parts(TaskNode *task)
{
    s32 i;

    /* waits while the tiles are still being unpacked */
    if (is_unpacking())
        return;

    const BattleEnemy *slots = gWorld->pickedBattle->enemies;

    /* the enemies that are not marked later go into their slots */
    for (i = 0; i < 6; i++)
    {
        if (!slots[i].later)
            place_part_by_layout(i, slots[i].id, 1);
    }

    /* enemies with the same ring are joined to the main part of that ring */
    for (i = 0; i < 6; i++)
    {
        ActorPart **parts = gWorld->slots;

        if (slots[i].ring != 0 && (parts[i]->tmpl->status & IS_MAIN_PART))
        {
            for (s32 j = 0; j < 6; j++)
            {
                if (i != j && slots[j].ring == slots[i].ring)
                    part_rings_join(parts[i], parts[j]);
            }
        }
    }

    /* the bros take their places: the party decides who is there */
    switch (gWorld->party)
    {
    case PARTY_MARIO_LEADS:
        place_part_in_slot(SLOT_MARIO, PART_ID_MARIO, 54, 92, 0, 0, 0);
        place_part_in_slot(SLOT_LUIGI, PART_ID_LUIGI, 40, 124, 0, 0, 0);
        gWorld->heroes[0] = gWorld->slots[SLOT_MARIO];
        gWorld->heroes[1] = gWorld->slots[SLOT_LUIGI];
        break;

    case PARTY_LUIGI_LEADS:
        place_part_in_slot(SLOT_MARIO, PART_ID_MARIO, 54, 92, 0, 0, 0);
        place_part_in_slot(SLOT_LUIGI, PART_ID_LUIGI, 40, 124, 0, 0, 0);
        gWorld->heroes[0] = gWorld->slots[SLOT_MARIO];
        gWorld->heroes[1] = gWorld->slots[SLOT_LUIGI];
        break;

    case PARTY_MARIO_ALONE:
        place_part_in_slot(SLOT_MARIO, PART_ID_MARIO, 47, 115, 0, 0, 0);
        gWorld->heroes[0] = gWorld->slots[SLOT_MARIO];
        gWorld->heroes[1] = NULL;
        break;

    case PARTY_LUIGI_ALONE:
        place_part_in_slot(SLOT_LUIGI, PART_ID_LUIGI, 47, 115, 0, 0, 0);
        gWorld->heroes[0] = gWorld->slots[SLOT_LUIGI];
        gWorld->heroes[1] = NULL;
        break;
    }

    /* the init functions of the parts run next, one part after the other */
    task->timer = 0;
    task->fn = battle_setup_init_parts;
}

/* Runs the init function of each part, one after the other (battle_setup_wait_part waits for it), then
 * loads the tiles of the shadows. */
static void battle_setup_init_parts(TaskNode *task)
{
    for (s32 index = task->timer; index < 6; index++)
    {
        ActorPart *part = gWorld->slots[index];

        if (part->tmpl != NULL && part->tmpl->init != NULL)
        {
            part->tmpl->init(part);
            task->timer = index + 1;
            task->data = &part->body;
            task->fn = battle_setup_wait_part;
            return;
        }
    }

    gWorld->firstTiles = sprite_load_tiles(0, SPRITE_SHADOW, -1, 1);
    task->fn = battle_setup_make_shadows;
    task->timer = 0;
    queue_tile_upload(2, ARCHIVE_ENTRY(gPictureArchiveData, gPictureOffsets[54]), OBJ_TILES(832),
                      16 * TILE_SIZE_4BPP, NULL, 0);

    MEM_COPY(ARCHIVE_ENTRY(gPictureArchiveData, gPictureOffsets[55 + (gSys.gbPlayer != 0)]), OBJ_PALETTE(10),
             PALETTE_SIZE);
    gSys.objPalDirty |= 1 << 10;
    task->fn = battle_setup_make_shadows;
}

/* ==========================================================================
 * Shadows and the sprites of the battle
 * ========================================================================== */

/* Makes the pictures of the eight sizes of shadows from sprites 0x700A to 0x7011, and lets the battlers
 * start at a random frame. */
static void battle_setup_make_shadows(TaskNode *task)
{
    if (is_unpacking() == 0)
    {
        s32 i;
        u32 span;
        u16 *out = gWorkBuf->frameLists;

        /* a shadow picture for each of the eight sizes */
        for (i = 0; i < 8; i++)
        {
            Sprite *obj = sprite_new(0, i + SPRITE_SHADOW, 0, -1, -1, -1, -1);

            sprite_set_anim(obj, 0, -1, NULL, 0);
            sprite_turn_on(obj);
            obj->x = 120;
            obj->y = 80;

            /* the shadow is drawn once, to find out how many pieces it has */
            u8 frameCount = 0;
            sprite_draw(obj, gActiveObjList->oamNodes, &frameCount);
            span = obj->vramSize;
            obj->ownsTiles = 0;
            sprite_delete(obj);

            /* the list of one shadow starts with its number of pieces */
            gWorld->shadows[i] = out;
            *out = frameCount;
            out++;
            OamNode *node = gActiveObjList->oamNodes;

            frameCount--;
            if (frameCount != 0xFF)
            {
                /* each piece, as an offset from the middle of the shadow */
                do
                {
                    u16 attr = node->attr0;

                    *out = OAM_Y(attr) - 80;
                    out++;
                    *out = OAM_WITHOUT_Y(attr) | OAM_BLEND;
                    out++;

                    u16 pos = node->attr1;
                    *out = OAM_X(pos) - 120;
                    out++;
                    *out = OAM_WITHOUT_X(pos);
                    out++;
                    *out = (node->attr2 & ~(0xF << 12)) | OAM_PALETTE(11) | OAM_PRIORITY(2);
                    out++;
                    node = node->next;
                    frameCount--;
                } while (frameCount != 0xFF);
            }
        }

        /* the tiles of the shadows keep their room */
        gActiveObjList->vramEnd += span;
        sprite_block_free(gWorld->firstTiles);

        /* the enemies and the bros start their stance at a random frame */
        for (i = 0; i < 8; i++)
        {
            ActorPart *part = gWorld->slots[i];

            if (part->body.side == SIDE_ENEMY || part->body.side == SIDE_HERO)
            {
                Actor *pose = &part->body;
                s32 poseFrames = part->body.sprite->frameCount;
                s32 randomPose = rand_below(poseFrames, mt19937_next());

                sprite_set_action(pose, ENEMY_STANDS, SAME_SPRITE, randomPose);
            }
        }

        task->fn = battle_setup_load_sprites;
    }
}

/* Loads the sprites the enemies' templates name and those of the bros in this battle. */
static void battle_setup_load_sprites(TaskNode *task)
{
    if (is_unpacking() == 0)
    {
        /* the enemies load the sprites their templates name */
        for (s32 i = 0; i < 6; i++)
        {
            ActorPart *part = gWorld->slots[i];

            if (part->body.side == SIDE_ENEMY)
                load_template_sprites(part->id);
        }

        /* icons and buttons of the battle */
        load_sprite_tiles(SPRITE_BATTLE_ICONS);
        load_sprite_tiles(SPRITE_BUTTONS);

        /* Mario's sprites, when he is in the battle */
        if (gWorld->party != PARTY_LUIGI_ALONE)
        {
            /* his poses: KO, dodging, carrying, lying on his back, and the poison */
            load_sprite_tiles(SPRITE_MARIO_KO);
            load_sprite_tiles(SPRITE_MARIO_DODGE_HAMMER);
            load_sprite_tiles(SPRITE_MARIO_CARRIES);
            load_sprite_tiles(SPRITE_MARIO_ON_BACK);
            load_sprite_tiles(SPRITE_MARIO_CARRIES_HAMMER);
            load_sprite_tiles(SPRITE_MARIO_ON_BACK_HAMMER);

            load_sprite_tiles(SPRITE_MARIO_WALK);
            load_sprite_tiles(SPRITE_MARIO_TRIPPED);
            load_sprite_tiles(SPRITE_MARIO_ON_BACK_TRIPPED);
            load_sprite_tiles(SPRITE_MARIO_DOWN);
            load_sprite_tiles(SPRITE_MARIO_ON_BACK_DOWN);
            load_sprite_tiles(SPRITE_MARIO_POISONED_SHORT);
            load_sprite_tiles(SPRITE_MARIO_POISONED);
            load_sprite_tiles(SPRITE_MARIO_POISON_HURTS);

            /* the hurt poses: backwards, forwards and upwards */
            for (s32 j = 0; j < 6; j++)
            {
                load_sprite_tiles(gHeroPoseSprites[0][j][HURT_BACKWARDS]);
                load_sprite_tiles(gHeroPoseSprites[0][j][HURT_FORWARDS]);
                load_sprite_tiles(gHeroPoseSprites[0][j][HURT_UPWARDS]);
                load_sprite_tiles(gHeroPoseSprites[1][j][HURT_BACKWARDS]);
                load_sprite_tiles(gHeroPoseSprites[1][j][HURT_FORWARDS]);
                load_sprite_tiles(gHeroPoseSprites[1][j][HURT_UPWARDS]);
            }
        }

        /* Luigi's sprites, when he is in the battle */
        if (gWorld->party != PARTY_MARIO_ALONE)
        {
            /* the same list for Luigi */
            load_sprite_tiles(SPRITE_LUIGI_KO);
            load_sprite_tiles(SPRITE_LUIGI_DODGE_HAMMER);
            load_sprite_tiles(SPRITE_LUIGI_CARRIES);
            load_sprite_tiles(SPRITE_LUIGI_ON_BACK);
            load_sprite_tiles(SPRITE_LUIGI_CARRIES_HAMMER);
            load_sprite_tiles(SPRITE_LUIGI_ON_BACK_HAMMER);

            load_sprite_tiles(SPRITE_LUIGI_WALK);
            load_sprite_tiles(SPRITE_LUIGI_TRIPPED);
            load_sprite_tiles(SPRITE_LUIGI_ON_BACK_TRIPPED);
            load_sprite_tiles(SPRITE_LUIGI_DOWN);
            load_sprite_tiles(SPRITE_LUIGI_ON_BACK_DOWN);
            load_sprite_tiles(SPRITE_LUIGI_POISONED_SHORT);
            load_sprite_tiles(SPRITE_LUIGI_POISONED);
            load_sprite_tiles(SPRITE_LUIGI_POISON_HURTS);

            /* the same hurt poses for Luigi */
            for (s32 k = 0; k < 6; k++)
            {
                load_sprite_tiles(gHeroPoseSprites[0][k][HURT_BACKWARDS] + 1);
                load_sprite_tiles(gHeroPoseSprites[0][k][HURT_FORWARDS] + 1);
                load_sprite_tiles(gHeroPoseSprites[0][k][HURT_UPWARDS] + 1);
                load_sprite_tiles(gHeroPoseSprites[1][k][HURT_BACKWARDS] + 1);
                load_sprite_tiles(gHeroPoseSprites[1][k][HURT_FORWARDS] + 1);
                load_sprite_tiles(gHeroPoseSprites[1][k][HURT_UPWARDS] + 1);
            }
        }

        /* the effects of a hit at the start, and the emotes */
        load_effect_sprites(EFFECT_OPENING_HIT);
        load_effect_sprites(EFFECT_OPENING_HIT_STARS);
        sprite_load_tile_map(0, SPRITE_EMOTES, -1, 1);
        task->fn = battle_setup_make_sprites;
    }
}

/* Sets the text layer up and starts the script of the battle. */
static void battle_setup_start_script(TaskNode *task)
{
    if (!is_unpacking())
    {
        sprite_block_free(gWorld->screenSprite->tileJob->dst);
        gWorld->cur->resume();
        gWorld->tileWindow->tileHeaps[0] =
            gWorld->cur->create_text(0, VRAM + BG_CHAR_SIZE + TILE_SIZE_4BPP, 511 * TILE_SIZE_4BPP, 12);
        gWorld->tileWindow->tileHeaps[1] = gWorld->cur->create_text(
            1, VRAM + 2 * BG_CHAR_SIZE + 22 * TILE_SIZE_4BPP, 490 * TILE_SIZE_4BPP, 12);
        gWorld->cur->init_text_layer(0, 2, 15, gWorld->tileWindow->tilemap, 0, 896 * TILE_SIZE_4BPP, 15);

        gWorld->menuOpen = 0;
        gWorld->cur->start_main(gBattles[gWorld->battle].script);
        task->fn = battle_setup_wait_script;
    }
}

/* ==========================================================================
 * The openings: how the battle begins
 * ========================================================================== */

/* Starts the opening World.opening names: how the bros ran into the enemies on the field. */
static void battle_opening_start(TaskNode *task)
{
    if (!is_unpacking())
    {
        /* the battle is now in its opening */
        gWorld->phase = BATTLE_PHASE_OPENING;
        task->obj = NULL;

        /* the bro who leads the party shows the opening */
        ActorPart *part = !gWorld->luigiLeads ? gWorld->slots[SLOT_MARIO] : gWorld->slots[SLOT_LUIGI];
        Actor *partObj = &part->body;
        if (partObj->side == SIDE_HERO)
            task->obj = partObj;

        Actor *obj = task->obj;

        /* no bro on the field: the battle starts at once, with the fade-in and the music */
        if (obj == NULL)
        {
            task->fn = battle_opening_end;
            battle_fade_in();
            late_task_add(battle_start_music, NULL);
        }
        else
        {
            /* how the bros met the enemies decides the opening */
            switch (gWorld->opening)
            {
            case BATTLE_START_TOUCH:
                task->fn = battle_opening_end;
                battle_fade_in();
                late_task_add(battle_start_music, NULL);
                break;

            case BATTLE_START_STOMP:
                obj->work[0] = 0;
                task->fn = opening_jump_start;
                break;

            case BATTLE_START_HAMMER:
                task->fn = opening_stun_start;
                break;

            /* the enemies hurt the bro first */
            case BATTLE_START_SPIKED:
                obj->work[0] = 0;
                task->fn = opening_hurt_start;
                break;

            /* the bro jumps on spikes: with the gear the first strike is doubled */
            case BATTLE_START_SPIKE_GEAR:
                obj->work[0] = 1;
                task->fn = opening_jump_start;
                break;

            /* the bro has tripped: the opening for it */
            case BATTLE_START_CAUGHT:
                task->fn = opening_trip_start;
                break;

            default:
                task->fn = battle_opening_end;
                battle_fade_in();
                late_task_add(battle_start_music, NULL);
                break;
            }
        }
    }
}

/* Waits until the enemies' numbers are gone. */
static void opening_jump_wait_numbers(TaskNode *task)
{
    Actor *obj = task->obj;

    if (task->timer > 0)
    {
        if (--task->timer == 0)
            opening_hit_enemies(obj);
    }
    else if (gWorld->popupBusy)
    {
        gWorld->popupBusy = 0;
    }
    else
    {
        task->fn = battle_opening_end;
    }
}

/* Until he stands. */
static void opening_jump_land(TaskNode *task)
{
    Actor *obj = task->obj;

    /* Counts the timer down; the enemies are hit when it runs out. */
    if (task->timer > 0)
    {
        if (--task->timer == 0)
            opening_hit_enemies(obj);
    }

    if (obj->sprite->animDone)
    {
        sprite_set_action(obj, HERO_STAND, SAME_SPRITE, 0);
        obj->sprite->endMode = ANIM_LOOP;
        task->fn = opening_jump_wait_numbers;
    }
}

/* Until he lands. */
static void opening_jump_fall(TaskNode *task)
{
    Actor *obj = task->obj;

    /* Counts the timer down; the enemies are hit when it runs out. */
    if (task->timer > 0)
    {
        if (--task->timer == 0)
            opening_hit_enemies(obj);
    }

    if (!path_step(obj))
    {
        sprite_set_action(obj, HERO_LAND, SAME_SPRITE, 0);
        task->fn = opening_jump_land;
    }
}

/* Until the bro is at the top of his jump. */
static void opening_jump_rise(TaskNode *task)
{
    Actor *obj = task->obj;

    path_step(obj);

    /* Counts the timer down; the enemies are hit when it runs out. */
    if (task->timer > 0)
    {
        if (--task->timer == 0)
            opening_hit_enemies(obj);
    }

    if (obj->baseZ >= obj->pos.z)
    {
        sprite_set_action(obj, HERO_FALL, SAME_SPRITE, 0);
        obj->sprite->endMode = ANIM_HOLD_LAST;
        task->fn = opening_jump_fall;
    }
}

static void opening_trip_wait(TaskNode *task)
{
    if (task->timer > 0)
        task->timer--;
    else
        task->fn = battle_opening_end;
}

/* The timer stops at 1, so the enemies are hit in the first frame after the fade began. */
static void opening_jump_fade_in(TaskNode *task)
{
    if (task->timer > 1)
        task->timer--;
    else
        task->timer = 1;

    battle_fade_in();
    late_task_add(battle_start_music, NULL);
    gWorld->holdTimer = 4;
    gSys.oamHold = 1;
    task->fn = opening_jump_rise;
}

/* Then the bro stands again and the battle starts. */
static void opening_stun_wait(TaskNode *task)
{
    Actor *obj = task->obj;

    if (task->timer > 0)
    {
        task->timer--;
    }
    else
    {
        sprite_set_action(obj, HERO_STAND, OWN_SPRITE, 0);
        obj->sprite->endMode = ANIM_LOOP;
        task->fn = battle_opening_end;
    }
}

static void opening_trip_fade_in(TaskNode *task)
{
    battle_fade_in();
    late_task_add(battle_start_music, NULL);
    gWorld->holdTimer = 4;
    gSys.oamHold = 1;
    task->fn = opening_trip_wait;
}

/* ==========================================================================
 * Waiting for the parts and the script
 * ========================================================================== */

/* Lets the actor's state function run until it is done, then the next part is set up. */
static void battle_setup_wait_part(TaskNode *task)
{
    Actor *actor = task->data;

    if (actor->state != NULL)
    {
        actor->state(actor);
        if (actor->state != NULL)
            return;
    }

    task->fn = battle_setup_init_parts;
}

/* Makes the eight sprites for the words (battle_word_show). */
static void battle_setup_make_sprites(TaskNode *task)
{
    if (!is_unpacking())
    {
        for (s32 i = 0; i < 8; i++)
            gWorld->sprites[i] = sprite_create(SPRITE_WORDS, 0, 2, 1);

        Sprite *sceneObj = sprite_new(0, SPRITE_STAT_MARKS, 0, -1, -1, -1, -1);
        sprite_set_anim(sceneObj, 0, -1, NULL, 0);
        gWorld->screenSprite = sceneObj;
        task->fn = battle_setup_swap_sprite;
    }
}

/* Puts SPRITE_WEIGHT_MARKS in the place of the one that held World.screen. */
void battle_setup_swap_sprite(TaskNode *task)
{
    if (!is_unpacking())
    {
        Sprite *node = gWorld->screenSprite;

        sprite_block_free(node->tileJob->dst);
        node = sprite_new(0, SPRITE_WEIGHT_MARKS, 0, -1, -1, -1, -1);
        sprite_set_anim(node, 0, -1, NULL, 0);
        gWorld->screenSprite = node;
        task->fn = battle_setup_start_script;
    }
}

/* Waits until the battle's script lets the battle start. */
static void battle_setup_wait_script(TaskNode *task)
{
    if (gWorld->menuOpen)
    {
        gWorld->menuOpen = 0;
        gWorld->cur->pause();
        task->fn = battle_setup_load_effects;
        task->fn(task);
    }
}

/* Loads the hit effects. What was loaded before stays for the whole battle (mark_loaded_tiles). */
void battle_setup_load_effects(TaskNode *task)
{
    if (!is_unpacking())
    {
        mark_loaded_tiles();
        load_all_slot_effects();
        task->fn = battle_opening_start;
    }
}

/* The scripts go on, and so does the battle. */
static void battle_opening_end(TaskNode *task)
{
    gWorld->cur->resume();
    task->fn = battle_begin_rounds;
    task->fn(task);
}

/* Loads the hit effects of the enemy in a slot. */
void load_slot_effects(s32 slot)
{
    if (gWorld->loadedBlocks == NULL)
        return;
    if (slot < 0)
        return;
    if (slot > 5)
        return;

    ActorPart *part = gWorld->slots[slot];
    if ((part->body.side == SIDE_ENEMY || part->body.side == SIDE_HERO) && part->setup != NULL)
        load_effect_sprites(part->setup->defeatEffect);
}

/* Loads the hit effects of all battlers. */
void load_all_slot_effects(void)
{
    load_effect_sprites(EFFECT_OPENING_HIT);

    for (s32 partIndex = 0; partIndex < 8; partIndex++)
    {
        load_slot_effects(partIndex);
    }
}

/* ==========================================================================
 * Loading the sprites of items, flight and attacks
 * ========================================================================== */

/* Loads the picture and the effects of the item in use. index is not used. */
void load_item_sprites(u32 index)
{
    u32 effectIndex = gWorld->usedItem->icon;

    load_sprite_tiles(effectIndex + SPRITE_ITEM);
    effectIndex = gWorld->item;
    load_effect_sprites(gItemEffects[effectIndex]);
    load_effect_sprites(gItemEffects[effectIndex]);

    u16 *preload = gItemSpriteList;
    if (preload == NULL)
        return;

    u16 resId = *preload;
    preload++;

    if (resId == PRELOAD_LIST_END)
    {
        return;
    }

    while (resId != PRELOAD_GROUPS_END)
    {
        load_effect_sprites(resId);
        resId = *preload;
        preload++;

        if (resId == PRELOAD_LIST_END)
        {
            return;
        }
    }

    for (;;)
    {
        resId = *preload;
        preload++;

        if (resId == PRELOAD_LIST_END)
        {
            return;
        }

        load_sprite_tiles(resId);
    }
}

/* Loads the sprites of the bros running away. */
void load_flee_sprites(void)
{
    load_sprite_tiles(SPRITE_MARIO_FLEE);
    load_sprite_tiles(SPRITE_MARIO_ON_BACK_FLEE);
    load_sprite_tiles(SPRITE_LUIGI_FLEE);
    load_sprite_tiles(SPRITE_LUIGI_ON_BACK_FLEE);
    load_sprite_tiles(SPRITE_COIN);
}

/* Does nothing. */
void load_attack_nop(void) {}

/* The same for a list without that word. */
void load_actor_sprites(Actor *obj)
{
    const u16 *cursor = obj->attack->codes;

    if (cursor == NULL)
        return;

    u16 id = *cursor++;
    if (id == PRELOAD_LIST_END)
    {
        return;
    }

    while (id != PRELOAD_GROUPS_END)
    {
        load_effect_sprites(id);
        id = *cursor;
        cursor++;

        if (id == PRELOAD_LIST_END)
        {
            return;
        }
    }

    for (;;)
    {
        id = *cursor;
        cursor++;

        if (id == PRELOAD_LIST_END)
        {
            return;
        }

        load_sprite_tiles(id);
    }
}

/* Loads the effects and sprites of the actor's attack, whose list starts after its first word. */
void load_attack_sprites(Actor *obj)
{
    const u16 *cursor = obj->attack->codes + 1;

    if (cursor == NULL)
        return;

    u16 item = *cursor++;
    if (item == PRELOAD_LIST_END)
    {
        return;
    }

    while (item != PRELOAD_GROUPS_END)
    {
        load_effect_sprites(item);
        item = *cursor;
        cursor++;

        if (item == PRELOAD_LIST_END)
        {
            return;
        }
    }

    for (;;)
    {
        item = *cursor;
        cursor++;

        if (item == PRELOAD_LIST_END)
        {
            return;
        }

        load_sprite_tiles(item);
    }
}

/* Puts the actor above the middle of the enemies, at the height of the tallest one. */
static void actor_move_above_enemies(Actor *obj)
{
    s32 sumX = 0;
    s32 sumY = 0;
    s32 top = 0;
    s32 count = 0;

    for (s32 i = 0; i < 6; i++)
    {
        Actor *part = &gWorld->slots[i]->body;

        if (part->side == SIDE_ENEMY)
        {
            sumX += part->baseX;
            sumY += part->baseY;
            s32 partTop = part->baseZ + part->ofsZ * ONE_PIXEL;
            if (top < partTop)
                top = partTop;

            count++;
        }
    }

    sumX = DIV(sumX, count);
    sumY = DIV(sumY, count);

    obj->pos.x = sumX;
    obj->baseX = sumX;
    obj->pos.y = sumY;
    obj->baseY = sumY;
    obj->pos.z = top;
    obj->baseZ = top;
}

/* Damage of an attack: (attack * 0.4 - defense * 0.2) / 2, at least 2. */
static s32 hit_damage(s32 attack, s32 defense)
{
    s32 damage = attack * 0x66;

    damage -= defense * 0x33;
    damage /= 2 * 0x100;
    if (damage < 2)
        damage = 2;
    return damage;
}

/* ==========================================================================
 * The first strike and its damage
 * ========================================================================== */

/* The first strike hits all enemies, twice as hard after a jump on spikes with the gear for it
 * (obj->work[0]). */
static void opening_hit_enemies(Actor *obj)
{
    /* each enemy takes the hit */
    for (s32 slot = 0; slot < 6; slot++)
    {
        Actor *target = &gWorld->slots[slot]->body;

        if (target->side == SIDE_ENEMY)
        {
            /* the damage from the bro's power and the enemy's defense */
            s32 damage = hit_damage(obj->part->pow, target->part->def);

            if (obj->work[0] != 0)
                damage *= 2;

            /* 0.2, 0.2, 0.25 and 0.3 more for each of the four kinds of Mushrooms carried */
            if (obj->part->gearEffect[WORN_BADGE] == GEAR_EFFECT_MUSHROOM_POW)
            {
                damage = damage > 0 ? damage + ((gParty->items[ITEM_MUSHROOM] != ITEM_NEVER_HAD
                                                     ? gParty->items[ITEM_MUSHROOM] * 0x33
                                                     : 0) +
                                                (gParty->items[ITEM_SUPER_MUSHROOM] != ITEM_NEVER_HAD
                                                     ? gParty->items[ITEM_SUPER_MUSHROOM] * 0x33
                                                     : 0) +
                                                (gParty->items[ITEM_ULTRA_MUSHROOM] != ITEM_NEVER_HAD
                                                     ? gParty->items[ITEM_ULTRA_MUSHROOM] * 0x40
                                                     : 0) +
                                                (gParty->items[ITEM_MAX_MUSHROOM] != ITEM_NEVER_HAD
                                                     ? gParty->items[ITEM_MAX_MUSHROOM] * 0x4C
                                                     : 0)) /
                                                   256
                                    : damage - ((gParty->items[ITEM_MUSHROOM] != ITEM_NEVER_HAD
                                                     ? gParty->items[ITEM_MUSHROOM] * 0x33
                                                     : 0) +
                                                (gParty->items[ITEM_SUPER_MUSHROOM] != ITEM_NEVER_HAD
                                                     ? gParty->items[ITEM_SUPER_MUSHROOM] * 0x33
                                                     : 0) +
                                                (gParty->items[ITEM_ULTRA_MUSHROOM] != ITEM_NEVER_HAD
                                                     ? gParty->items[ITEM_ULTRA_MUSHROOM] * 0x40
                                                     : 0) +
                                                (gParty->items[ITEM_MAX_MUSHROOM] != ITEM_NEVER_HAD
                                                     ? gParty->items[ITEM_MAX_MUSHROOM] * 0x4C
                                                     : 0)) /
                                                   256;
            }

            /* the double damage setting doubles the hit once more */
            if (gWorld->doubleDamage)
                damage *= 2;

            /* the enemy is defeated when the hit is too strong for its HP */
            if (target->part->hp <= damage)
            {
                target->part->hp = 0;
                enemy_defeat(target);
            }
            else
            {
                target->part->hp -= damage;
            }

            /* the damage shows as a number over the enemy */
            number_popup(damage, target->baseX / ONE_PIXEL, target->baseY / ONE_PIXEL,
                         target->baseZ / ONE_PIXEL + target->ofsZ, 0, 11, NULL);
            effect_spawn_at(EFFECT_OPENING_HIT, target->baseX / ONE_PIXEL, target->baseY / ONE_PIXEL,
                            target->baseZ / ONE_PIXEL, target);

            /* the enemy shows its hurt pose, unless its template has none */
            s8 hitAction = target->part->setup->hurtAction;
            if (hitAction != REST_ACTION)
                hitAction = ENEMY_HURT;
            sprite_set_action(target, hitAction, SAME_SPRITE, 0);
        }
    }
}

static void show_part_scaled(Actor *obj, s32 index)
{
    ActorPart *part = gWorld->slots[index];
    Actor *slotObj = &part->body;

    if (slotObj->side == SIDE_ENEMY)
    {
        s32 objSize = obj->part->stache;
        s32 slotSize = slotObj->part->stache;
        s32 scale = (obj->part->id == -1) ? 120 : 140;
        s32 ratio = (scale * objSize) / slotSize;

        status_try_down(slotObj->part, ratio);
        sprite_set_action(slotObj, ENEMY_STANDS, OWN_SPRITE, 0);
    }
}

/* ==========================================================================
 * The openings: stunned, hurt and tripped bros
 * ========================================================================== */

/* BATTLE_START_HAMMER: the bro has stunned the enemies. How likely each one stays down depends on his stache
 * and theirs. */
static void opening_stun_start(TaskNode *task)
{
    Actor *obj = task->obj;
    s32 anim = !gWorld->luigiLeads ? SPRITE_MARIO_DODGE_HAMMER : SPRITE_LUIGI_DODGE_HAMMER;

    sprite_set_action(obj, HAMMER_POSE_REST, anim, 0);
    obj->sprite->endMode = ANIM_LOOP;
    effect_spawn_at(EFFECT_SHAKE, obj->baseX / ONE_PIXEL, obj->baseY / ONE_PIXEL, obj->baseZ / ONE_PIXEL,
                    obj);

    for (s32 part = 0; part < 6; part++)
        show_part_scaled(obj, part);

    task->timer = 30;
    task->fn = opening_stun_fade_in;
}

/* BATTLE_START_SPIKED: the enemies have hit the bro. It costs him 1 to 3 HP, and he bounces home from the
 * enemies in four hops. */
static void opening_hurt_start(TaskNode *task)
{
    Actor *obj = task->obj;

    actor_move_above_enemies(obj);
    s32 damage = rand_below(3, mt19937_next()) + 1;
    if (gWorld->doubleDamage)
        damage <<= 1;

    if (obj->part->hp <= damage)
        obj->part->hp = 0;
    else
        obj->part->hp -= damage;

    number_popup(damage, obj->baseX / ONE_PIXEL, obj->baseY / ONE_PIXEL, obj->baseZ / ONE_PIXEL + obj->ofsZ,
                 1, 11, NULL);
    s32 anim = gHeroPoseSprites[0][1][HURT_UPWARDS];
    if (gWorld->luigiLeads)
        anim++;

    sprite_set_action(obj, ONLY_ACTION, anim, 0);
    obj->sprite->endMode = ANIM_LOOP;
    task->timer = 4;
    s32 hopsLeft = task->timer;

    /* (home + position * (n - 1)) / n, in whole pixels */
    path_set_end(obj, DIV((obj->part->homeX + obj->baseX * (hopsLeft - 1)) / ONE_PIXEL, hopsLeft),
                 DIV((obj->part->homeY + obj->baseY * (hopsLeft - 1)) / ONE_PIXEL, hopsLeft), 0, 0x100);
    path_set_jump(obj, 7 * ONE_PIXEL, obj->baseZ / ONE_PIXEL + 24);
    task->timer--;
    task->fn = opening_hurt_fade_in;
}

/* Each hop takes the bro 1/n of the way that is left, n being the hops left (task->timer). */
static void opening_hurt_hop_home(TaskNode *task)
{
    Actor *obj = task->obj;

    if (path_step(obj) != 0)
        return;

    if (task->timer != 0)
    {
        s32 hopsLeft = task->timer;

        /* (home + position * (n - 1)) / n, in whole pixels */
        s32 hopX = DIV((obj->part->homeX + obj->baseX * (hopsLeft - 1)) / ONE_PIXEL, hopsLeft);
        s32 hopY = DIV((obj->part->homeY + obj->baseY * (hopsLeft - 1)) / ONE_PIXEL, hopsLeft);

        path_set_end(obj, hopX, hopY, 0, 0x100);
        path_set_jump(obj, 7 * ONE_PIXEL, obj->baseZ / ONE_PIXEL + 20);
        task->timer--;
    }
    else
    {
        task->timer = 20;
        task->fn = opening_hurt_arrive;
    }
}

/* The bro is home: the battle starts, unless he had no HP left. */
static void opening_hurt_arrive(TaskNode *task)
{
    Actor *obj = task->obj;

    if (obj->part->hp == 0)
    {
        obj->part->goingDown = 1;
        late_task_add(hero_ko_start, obj);
        task->fn = opening_hurt_wait_ko;
        task->timer = 0;
        gWorld->koState = KO_DOWN;
        gWorld->koHero = ~obj->part->id;
    }
    else if (task->timer > 0)
    {
        task->timer--;
    }
    else
    {
        sprite_set_action(obj, HERO_STAND, OWN_SPRITE, 0);
        obj->sprite->endMode = ANIM_LOOP;
        task->fn = battle_opening_end;
    }
}

/* Does nothing. */
void world_slot_cmd_nop(void) {}

/* ==========================================================================
 * Loading the sprites a part template names
 * ========================================================================== */

/* Loads the effects and sprites a part template needs. Its first list, up to 0xFFFF, is skipped. */
static void load_template_sprites(s32 index)
{
    const PartTemplate *tpl = &gPartTemplates[index];
    u16 *list = tpl->sequence;
    u16 entry;

    /* a template without a list loads nothing */
    if (list == NULL)
        return;

    do
    {
        entry = *list;
        list++;
        if (entry == PRELOAD_LIST_END)
            return;
    } while (entry != PRELOAD_GROUPS_END);

    /* next come the effects to load, up to PRELOAD_GROUPS_END */
    entry = *list;
    list++;

    if (entry == PRELOAD_LIST_END)
    {
        return;
    }

    while (entry != PRELOAD_GROUPS_END)
    {
        load_effect_sprites(entry);
        entry = *list;
        list++;

        if (entry == PRELOAD_LIST_END)
        {
            return;
        }
    }

    /* the rest of the list: sprites to load, up to PRELOAD_LIST_END */
    for (;;)
    {
        entry = *list;
        list++;

        if (entry == PRELOAD_LIST_END)
        {
            return;
        }

        load_sprite_tiles(entry);
    }
}

/* ==========================================================================
 * The jump at the start of a battle
 * ========================================================================== */

/* Openings 1 and 5: the bro jumps from above the enemies to his place, and the enemies are hit after 20
 * frames. */
static void opening_jump_start(TaskNode *task)
{
    Actor *obj = task->obj;

    actor_move_above_enemies(obj);
    ActorPart *head = obj->part;
    s32 x = head->homeX / ONE_PIXEL;
    s32 y = head->homeY / ONE_PIXEL;
    path_set_end(obj, x, y, 0, 0x100);
    path_set_jump(obj, 6 * ONE_PIXEL, obj->baseZ / ONE_PIXEL + 32);

    sprite_set_action(obj, HERO_JUMP, SAME_SPRITE, 0);
    obj->sprite->endMode = ANIM_HOLD_LAST;
    task->timer = 20;
    task->fn = opening_jump_fade_in;
}

static void opening_stun_fade_in(TaskNode *task)
{
    battle_fade_in();
    late_task_add(battle_start_music, NULL);
    gWorld->holdTimer = 4;
    gSys.oamHold = 1;
    task->fn = opening_stun_wait;
}

static void opening_hurt_fade_in(TaskNode *task)
{
    battle_fade_in();
    late_task_add(battle_start_music, NULL);
    gWorld->holdTimer = 4;
    gSys.oamHold = 1;
    task->fn = opening_hurt_hop_home;
}

/* Waits until the bro is out. */
static void opening_hurt_wait_ko(TaskNode *task)
{
    Actor *obj = task->obj;

    if (!obj->part->goingDown)
        task->fn = battle_opening_end;
}

/* BATTLE_START_CAUGHT: the bro has tripped. */
static void opening_trip_start(TaskNode *task)
{
    Actor *obj = task->obj;

    status_try_tripped(obj->part, 200);
    s32 effectType = !gWorld->luigiLeads ? EFFECT_MARIO_TRIPS : EFFECT_LUIGI_TRIPS;
    effect_spawn_at(effectType, obj->baseX / ONE_PIXEL, obj->baseY / ONE_PIXEL, obj->baseZ / ONE_PIXEL, obj);
    task->timer = 60;
    task->fn = opening_trip_fade_in;
}
