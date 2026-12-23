/* agbcc: -fno-builtin */
/* Popple's battle AI, then the engine of the battle effects: effect scripts (gEffectScriptTable), particles, a
 * shape of light, pictures on BG2, models of triangles drawn as affine sprites, and the shaped windows and wavy
 * lines made with an HBlank DMA. */

#include <string.h>
#include "global.h"
#include "struct/palette_fader.h"
#include "struct/battle_work.h"
#include "struct/vec.h"
#include "struct/party.h"
#include "struct/battle_params.h"
#include "struct/world.h"
#include "struct/sprite.h"
#include "struct/actor.h"
#include "struct/items.h"
#include "struct/actor_part.h"
#include "struct/frame_rec.h"
#include "struct/sys.h"
#include "struct/sprite_node.h"
#include "struct/script.h"
#include "gfx/archive.h"
#include "system/ram_routines.h"
#include "actor/actor_motion.h"
#include "battle/battle_display.h"
#include "effect/particle_points.h"
#include "gfx/model_parts.h"
#include "gfx/sprite_objects.h"
#include "menu/char_menu.h"
#include "script/slot_values.h"
#include "system/agb_main.h"
#include "actor/actor_candidates.h"
#include "gfx/sprite_list.h"
#include "battle/partner_contact.h"
#include "actor/actor_inline.h"
#include "menu/menu_objects.h"
#include "gfx/tile_slots.h"
#include "system/mt19937.h"
#include "text/text_printer.h"
#include "system/umull_high.h"
#include "system/interwork_glue.h"
#include "agb/libagbsyscall.h"
#include "struct/point_model.h"
#include "system/driver_params.h"
#include "struct/obj_list_head.h"
#include "struct/task.h"

/* The shading state of the 3D point models (gLightShadeCtx, 0x60 bytes): the light and the OBJ
 * palettes start..end-1 that light_obj_palette_for_shade hands out, with the source palette (0 when free) and
 * the shade each was loaded with. */
struct LightCtx
{
    u8 start;
    u8 end;
    s8 min; /* shade for a face turned away from the light */
    s8 max; /* shade for a face turned toward it */
    s32 x; /* light position */
    s32 y;
    s32 z;
    const u16 *src[16];
    s8 shade[16];
};

/* A link of a chain moved by chain_links_step: each link is pulled back to within len of its neighbours.
 * 24.8 fixed point. */
struct ChainLink
{
    s16 len;
    u8 moves; /* bit 0 */
    u8 filler3;
    s32 vx;
    s32 vy;
    s32 vz;
    s32 x;
    s32 y;
    s32 z;
    u8 filler1C[0x28 - 0x1C];
};

/* What follows the header of an effect in gEffectScriptTable */
enum FxKind
{
    FX_KIND_NOTHING = 0,
    FX_KIND_NOTHING_2 = 1,
    FX_KIND_SCRIPT = 2, /* commands (enum FxOp) and waits */
    FX_KIND_SEQUENCE = 3, /* effects one after the other at one place */
    FX_KIND_SPAWN_LIST = 4, /* effects with places and times */
    FX_KIND_SINGLE = 5, /* one effect with its place */
    FX_KIND_SPRITE = 6, /* a sprite that plays its animation once */
    FX_KIND_KEYFRAMES = 7, /* moves, resizes and animates the owner */
    FX_KIND_ACTION = 8, /* an action of the owner: sprite and action for Mario, then for Luigi */
    FX_KIND_PARTICLES = 9,
    FX_KIND_MOVE_MAP = 10, /* shakes the battle map */
    FX_KIND_TILES = 11 /* changes some tiles of the owner's sprite */
};

/* EffectTask.timer values below 0: what to wait for before the next command */
enum FxWait
{
    FX_WAIT_END = -1, /* the script is over */
    FX_WAIT_OWNER_IDLE = -2, /* until the owner has no state left to run */
    FX_WAIT_NOT_BUSY = -3, /* until is_unpacking() is false */
    FX_WAIT_OWNER_LANDED = -4, /* until the owner is at its target height */
};

/* Effect script commands; any other value spawns that effect at base + (x, y, h). */
enum FxOp
{
    FX_OP_OWNER_REMOVE = 0xFFFF, /* the owner's part leaves the battle */
    FX_OP_OWNER_DETACH = 0xFFFE, /* the owner's sprite is let go */
    FX_OP_DIM = 0xFFFD, /* tile, value, frames */
    FX_OP_DIM_END = 0xFFFC,
    FX_OP_LIGHT_START = 0xFFFB, /* colour */
    FX_OP_LIGHT_CIRCLE = 0xFFFA, /* x, y, h, radius */
    FX_OP_LIGHT_STOP = 0xFFF9,
    FX_OP_LIGHT_POINTS = 0xFFF8, /* index into gLightShapePoints */
    FX_OP_LIGHT_SCALE = 0xFFF7, /* x, y, z */
    FX_OP_LIGHT_ROTATE_X = 0xFFF6, /* angle */
    FX_OP_LIGHT_ROTATE_Y = 0xFFF5, /* angle */
    FX_OP_LIGHT_ROTATE_Z = 0xFFF4, /* angle */
    FX_OP_LIGHT_MOVE = 0xFFF3, /* x, y, z */
    FX_OP_LIGHT_POLYGON = 0xFFF2, /* x, y, h */
    FX_OP_PICTURE_SHOW = 0xFFF1, /* picture */
    FX_OP_PICTURE_REMOVE = 0xFFF0,
    FX_OP_PICTURE_SCROLL = 0xFFEF, /* x, y: speed */
    FX_OP_PICTURE_TILES = 0xFFEE, /* a struct TileStrip */
    FX_OP_OWNER_TILES = 0xFFED, /* a struct TileStrip */
    FX_OP_SOUND = 0xFFEC, /* sound id */
    FX_OP_SLOTS_REFRESH_TASK = 0xFFEB, /* mask */
    FX_OP_SLOTS_REFRESH = 0xFFEA, /* mask */
    FX_OP_OWNER_ACTION = 0xFFE9, /* arg, action */
};

struct TileStrip
{
    s16 count;
    s16 first;
    s16 second;
};

/* The task that closes the screen with a grid of turning squares (cell_grid_step) */
struct CellGrid
{
    struct Task task;
    u32 *flag; /* cleared when it is over */
    u16 frame;
    u16 tile;
    u32 palette : 4;
    u8 cols : 4;
    u32 rows : 4;
    u8 unk25_4 : 4;
    s16 speed; /* of the turn */
    s16 stagger; /* by how much a diagonal lags behind the one before */
};

/* A vertex of a model: its position as drawn, worked out from the one of the source triangles */
struct ModelVertex
{
    struct Vec3 pos;
    const struct Vec3 *src;
};

/* A triangle of a model: its corners (in the source triangles the positions, in the built model the pos of
 * its vertices) and the tile or colour it is drawn with */
struct ModelFace
{
    const struct Vec3 *v[3];
    u16 tile;
    u16 filler;
};

/* A model turned and drawn as affine sprites, one for each triangle (spin_model_build) */
struct SpinModel
{
    u16 vertexCount;
    u16 faceCount;
    struct ModelVertex *vertices;
    u8 palette;
    u8 affine; /* its first OAM matrix */
    u8 fillerA[2];
    struct ModelFace *faces;
    s32 angleX;
    s32 angleY;
    s32 angleZ;
    s32 scale;
    s32 scaleZ;
    s32 x;
    s32 y;
    s32 z;
};

/* The same with every face in a colour of its own, shaded by a light (view_model_build) */
struct ViewModel
{
    u16 vertexCount;
    u16 faceCount;
    struct ModelVertex *vertices;
    struct ModelFace *faces;
    u16 tile;
    u8 palette;
    u8 affine;
    s32 angleX;
    s32 angleY;
    s32 angleZ;
    s32 scale;
    s32 scaleZ;
    s32 x;
    s32 y;
    s32 z;
    s32 lightX;
    s32 lightY;
    s32 lightZ;
    s8 shadeLit; /* shade of a face turned toward the light */
    s8 shadeDark; /* and of one turned away */
};

/* A halfword of an OAM entry copied as a whole (e.g. attr1). */
struct OamHalf
{
    u16 v;
} __attribute__((packed, aligned(2)));

/* What a mesh triangle is drawn with */
struct MeshFaceDef
{
    u32 tile;
    const u16 *palette;
    u8 unk8;
    u8 size : 2;
    u8 unk9_2 : 6;
};

/* A triangle as spin_mesh_build gets it */
struct MeshTri
{
    const struct Vec3 *v[3];
    struct MeshFaceDef *def;
};

/* A vertex of a mesh: its position in the source triangles and as drawn */
struct MeshVertex
{
    const struct Vec3 *src;
    struct Vec3 pos;
};

/* A triangle of a SpinMesh */
struct MeshFace
{
    u8 half; /* half the sprite's width in pixels (gLowBitMasks4) */
    u8 size; /* OBJ size */
    u16 tile;
    const u16 *palette;
    struct Vec3 *v[3];
};

/* A model built by spin_mesh_build, a node of a list: the header, then its vertices, then its faces */
struct SpinMesh
{
    s8 faceCount; /* -1: marked for removal */
    u32 vertexCount : 10;
    u8 shaded : 1; /* the light shades its faces */
    struct SpinMesh *next;
    struct SpinMesh *parent; /* the mesh it moves and turns with */
    s32 x;
    s32 y;
    s32 z;
    s32 angleX;
    s32 angleY;
    s32 angleZ;
    struct MeshVertex verts[0];
};

extern struct LightCtx *gLightShadeCtx;
extern const s16 gFxKeyframes[];
extern const u8 gPairFxTag[];
extern void (*const gEffectRoutineTable[])();
extern const s16 gEffectScriptTable[];
extern s32 (*gParticleInitFns[])(struct SpriteNode *node, u16 *data, struct EffectTask *task);
extern void (*gParticleStepFns[])(struct SpriteNode *node, u16 *data, struct EffectTask *task);
extern const u8 gTagYbtb[];
extern const u8 gCellVtable[];
extern u8 gPaletteGrayPink[];
extern const u32 gTileBlock5x2Table[];
extern const u8 gTagObj3A[];
extern const u8 gTagObj3B[];
extern u8 gShadowShapeTiles[];
// RAM copies of REG_BG0HOFS..REG_BG3VOFS (HOFS, VOFS per BG)
extern u8 rect_fill_routine[];
/* RAM copy of rect_fill_routine, copied by var_block_routines_load */
extern void *gRectFillRoutinePtr;
/* RAM copy of the var-block routines (base of the block starting at var_block_routines) */
extern void *gVarBlockRoutineBase;
extern s8 gObjPaletteOwners[];
extern const u8 gSpriteHalfSizes[];
extern const u8 gTagObj3C[];
extern const u8 gLowBitMasks4[];
extern const u8 gTagOb3l[];
extern const u8 gTagYwav[];
extern u8 *gLineScrollBuf;
extern void *gWindowLinePrevVBlank; /* the VBlank callback line_window_vblank replaced (and calls first) */
/* window line table: 2 banks of 160 lines x WIN0H/WIN1H (0x280 bytes each) */
extern u32 (*gWindowLineTable)[160];
/* DMA channel (0-3) that streams the line table to the window registers */
extern s32 gWindowLineDmaChannel;
extern const u8 gWindowBufTag[];
/* bank of gWindowLineTable being drawn into (0 or 1); the other one is shown */
extern u32 gWindowLineBank;
extern const u8 gEngineBlockTag[];
extern s32 gLineScrollFirstCol;
extern s32 gLineScrollColCount;
extern u32 gLineScrollBank;

/* The index of v in a model's list of distinct vertices (it is in it). */
static inline s32 model_find_vertex(const struct Vec3 **verts, const struct Vec3 *v)
{
    s32 i;

    for (i = 0;; i++)
    {
        if (verts[i] == v)
            return i;
    }
}

#define ITEM_COUNT_UNUSABLE 0xFF /* the count of an item that can't be used */
#define SPRITE_ITEM 0x4188 /* the first of the item pictures (ItemEntry.icon) */

/* What Popple stole, in his enemyState */
#define STOLEN_ITEM 0x80 /* | the item */
#define STOLEN_NOTHING 0xFF

/* Loads the picture of the item Popple holds; its id goes to args.spawnId. */
#define LOAD_STOLEN_ITEM_SPRITE(obj)                                                              \
    {                                                                                             \
        u32 indexMask = 0x7F;                                                                     \
        s32 *spawnId = &obj->work.args.spawnId;                                                   \
        s32 id = (gItemTable[indexMask & *(vu8 *)&obj->part->enemyState].icon & 7) + SPRITE_ITEM; \
                                                                                                  \
        *spawnId = id;                                                                            \
        load_sprite_tiles(id);                                                                    \
    }

/* Aims 0x40 px in front of the bros: past the point between them, or past the one that is still up. */
static inline void aim_past_bros(struct Actor *obj)
{
    struct ActorPart *part = obj->target->part;
    struct ActorPart *mario;
    struct ActorPart *luigi;
    register s32 *targetX asm("r3");
    s32 *last;
    s32 *targetZ;

    if (part->id == PART_ID_MARIO)
    {
        mario = part;
        luigi = part + 1;
    }
    else
    {
        mario = part - 1;
        luigi = part;
    }
    if (mario->id != 0)
    {
        if (luigi->id != 0)
        {
            targetX = &obj->targetX;
            *targetX = (mario->homeX + luigi->homeX) / 2;
            last = &obj->targetY;
            *last = (mario->homeY + luigi->homeY) / 2;
        }
        else
        {
            last = &obj->targetX;
            *last = mario->homeX;
            obj->targetY = mario->homeY;
            targetX = last;
        }
    }
    else
    {
        last = &obj->targetX;
        *last = luigi->homeX;
        obj->targetY = luigi->homeY;
        targetX = last;
    }
    targetZ = &obj->targetZ;
    *targetZ = obj->target->part->homeZ;
    *targetX += 0x4000;
    if (targetZ == last)
        targetZ = NULL;
}

/* Popple walks up to the bros. */
void popple_steal_walk_up(struct Actor *obj)
{
    aim_past_bros(obj);
    obj->flags.bits.absTarget = 1;
    obj->motionSpeed = obj->work.args.speed << 8;
    obj->motionStart = 0;
    start_motion(obj);
    play_sound(0x11C, -1);
    sprite_set_action(obj, 2, 0, 0);
    obj->state = popple_steal_wind_up;
}

/* Runs through that hero. */
void popple_steal_dash(struct Actor *obj)
{
    if (--obj->timer < 0)
    {
        contact_list_add_enemy(obj);
        obj->handlers[0] = popple_steal_touch;
        obj->handlers[2] = popple_steal_hit_by_hammer;
        obj->targetX = obj->target->part->homeX;
        obj->targetY = obj->target->part->homeY;
        obj->targetZ = obj->target->part->homeZ;
        obj->flags.bits.absTarget = 1;
        obj->motionSpeed = 0x199;
        obj->motionStart = 0;
        start_motion(obj);
        sprite_set_action(obj, 7, 0, 0);
        play_sound(0x11C, -1);
        obj->state = popple_steal_dash_end;
    }
}

/* Goes back a few steps. The picture of what he stole is loaded meanwhile. */
void popple_steal_step_back(struct Actor *obj)
{
    u32 code;

    if (--obj->timer < 0)
    {
        sound_stop_song(0x126);
        obj->target->state = NULL;
        aim_past_bros(obj);
        obj->flags.bits.absTarget = 1;
        obj->motionSpeed = 0x200;
        obj->motionStart = 0;
        start_motion(obj);
        sprite_set_action(obj, 2, 0, 0);
        obj->sprite->oam.flip.x ^= 1;
        obj->state = popple_steal_show_loot;
        code = obj->part->enemyState;
        if ((code & STOLEN_ITEM) && code != STOLEN_NOTHING)
        {
            LOAD_STOLEN_ITEM_SPRITE(obj);
        }
    }
}

/* Holds up the item he stole, if he got one. */
void popple_steal_show_loot(struct Actor *obj)
{
    struct Actor *itemSprite;

    if (is_unpacking())
    {
        return;
    }
    if (obj->motionLeft != 0)
    {
        return;
    }
    if (obj->part->enemyState == STOLEN_NOTHING)
    {
        /* index is 0 here: nothing held any more */
        obj->part->enemyState = obj->motionLeft;
        sprite_set_action(obj, 0x13, 0, 0);
    }
    else
    {
        sprite_set_action(obj, 9, 0, 0);
        play_sound(0xA3, -1);
        itemSprite =
            actor_spawn(obj->part, (u16)obj->work.args.spawnId, obj->baseX / 0x100 + 2,
                        obj->baseY / 0x100 + 1, obj->baseZ / 0x100 + 0x27, obj->sprite->oam.bits.flipX, 1);
        obj->child = itemSprite;
        itemSprite->flags.bits.noShadow = 1;
        itemSprite->target = obj->target;
        itemSprite->drawGroup = 0xFF;
        sprite_set_action(itemSprite, 0, 0, 0);
    }
    obj->timer = 0x30;
    obj->state = popple_steal_walk_home;
}

/* Puts the item away and walks home. */
void popple_steal_walk_home(struct Actor *obj)
{
    if (--obj->timer < 0)
    {
        if (obj->child != NULL)
        {
            actor_release(obj->child);
            obj->child = NULL;
        }
        obj->targetX = obj->part->homeX;
        obj->targetY = obj->part->homeY;
        obj->targetZ = obj->part->homeZ;
        obj->flags.bits.absTarget = 1;
        obj->motionSpeed = 0x200;
        obj->motionStart = 0;
        start_motion(obj);
        sprite_set_action(obj, 2, 0, 0);
        obj->state = popple_steal_end;
    }
}

/* Steals a mushroom, super mushroom or ultra mushroom from the bros, whichever they have, with the odds
 * 70 : 25 : 5. He keeps it in enemyState: 0x80 | item, or 0xFF when they have none. */
s32 popple_steal_touch(struct Actor *obj, struct Actor *hit, s32 kind)
{
    s32 item = -1;
    u32 totalWeight = 0;
    u8 count;

    count = gParty->items[0];
    if (count != 0 && count != ITEM_COUNT_UNUSABLE)
    {
        totalWeight = 70;
        if ((u32)rand_below(totalWeight, mt19937_next()) < 70)
        {
            item = 0;
        }
    }
    count = gParty->items[1];
    if (count != 0 && count != ITEM_COUNT_UNUSABLE)
    {
        totalWeight += 25;
        if ((u32)rand_below(totalWeight, mt19937_next()) < 25)
        {
            item = 1;
        }
    }
    count = gParty->items[2];
    if (count != 0 && count != ITEM_COUNT_UNUSABLE)
    {
        totalWeight += 5;
        if ((u32)rand_below(totalWeight, mt19937_next()) < 5)
        {
            item = 2;
        }
    }
    if (item != -1)
    {
        battle_change_item_count(item, -1);
        obj->part->enemyState = item | STOLEN_ITEM;
    }
    else
    {
        obj->part->enemyState = STOLEN_NOTHING;
    }
    if (obj->target->onEnd != NULL)
    {
        obj->target->onEnd(obj->target);
    }
    hit->state = hero_robbed_sink;
    return 1;
}

/* Tosses the item in use to the actor it is meant for. */
void actor_toss_used_item(struct Actor *obj)
{
    struct World *world = gWorld;
    struct Actor *receiver = obj->target;
    struct Actor *itemObj;
    s32 height;
    s32 heightSq;

    itemObj = actor_spawn_child(obj, SPRITE_ITEM + world->usedItem->icon, NULL);
    itemObj->baseZ += obj->ofsZ << 8;
    itemObj->posX = itemObj->baseX;
    itemObj->posY = itemObj->baseY;
    itemObj->posZ = itemObj->baseZ;
    itemObj->showFlags.bits.shadow = 1;
    itemObj->target = obj->target;
    itemObj->motionSpeed = obj->motionSpeed;
    if (itemObj->mode.bits.side == SIDE_HERO || itemObj->mode.bits.side == SIDE_ENEMY)
    {
        path_set_end(itemObj, receiver->baseX / 0x100 + receiver->ofsX,
                     receiver->baseY / 0x100 + receiver->ofsY, receiver->baseZ / 0x100 + receiver->ofsZ, -1);
        /* a hero's own body (embedded at its data + 8) uses its Z offset */
        if (receiver == &receiver->part->body)
        {
            height = receiver->ofsZ;
        }
        else
        {
            actor_load_touch_box(receiver, 0);
            height = receiver->boxMaxZ;
        }
        height += receiver->baseZ / 0x100;
        heightSq = height * height;
        height += DIV(0x640, heightSq / 0x40 + 0x28);
        itemObj->arcHeight = height;
        path_set_jump_speed(itemObj, 0x480);
    }
    itemObj->state = used_item_fly;
}

/* The item in use lands on its target and does its work. */
void used_item_fly(struct Actor *item)
{
    struct World **pw = &gWorld;
    struct Actor *target = item->target;
    s32 cursor;

    path_step(item);
    if (item->flags.bits.absTarget)
    {
        effect_spawn_at(gItemEffects[(*pw)->item], target->posX / 0x100, target->posY / 0x100 + 2,
                        target->posZ / 0x100 - 2, target);
        switch ((*pw)->usedItem->kind - 1)
        {
        case 0: /* HP */
            cursor = points_restored(target->part->hp, target->part->maxHp, gWorld->usedItem->amount);
            heal_popup_spawn(cursor - target->part->hp, target->baseX / 0x100, target->baseY / 0x100,
                             target->ofsZ, 1);
            target->part->hp = cursor;
            break;
        case 1: /* cure: clear the status ailments */
            status_end_poison(target->part);
            status_end_down(target->part);
            status_end_weight(target->part);
            status_end_pow_down(target->part);
            status_end_def_down(target->part);
            status_end_speed_down(target->part);
            status_end_sealed(target->part);
            break;
        case 10: /* SP */
            cursor = points_restored(target->part->bp, target->part->maxBp, gWorld->usedItem->amount);
            heal_popup_spawn(cursor - target->part->bp, target->baseX / 0x100, target->baseY / 0x100,
                             target->ofsZ, 1);
            target->part->bp = cursor;
            break;
        case 11: /* HP and SP */
            cursor = points_restored(target->part->bp, target->part->maxBp, gWorld->usedItem->amount);
            heal_popup_spawn(cursor - target->part->bp, target->baseX / 0x100 - 0xC,
                             target->baseY / 0x100 - 4, target->ofsZ, 1);
            target->part->bp = cursor;
            cursor = points_restored(target->part->hp, target->part->maxHp, gWorld->usedItem->amount);
            heal_popup_spawn(cursor - target->part->hp, target->baseX / 0x100 + 0xC,
                             target->baseY / 0x100 + 4, target->ofsZ, 1);
            target->part->hp = cursor;
            break;
        case 12: /* stat boost A */
            effect_spawn_at(0xCB, target->posX / 0x100, target->posY / 0x100 + 2, target->posZ / 0x100 - 2,
                            target);
            status_change_pow(target->part, gWorld->usedItem->amount + 0x100, 0xC8);
            status_try_heavy(target->part, 0xC8);
            break;
        case 13: /* stat boost B */
            effect_spawn_at(0xCB, target->posX / 0x100, target->posY / 0x100 + 2, target->posZ / 0x100 - 2,
                            target);
            status_change_def(target->part, gWorld->usedItem->amount + 0x100, 0xC8);
            status_try_light(target->part, 0xC8);
            break;
        default:
            actor_release(item);
            break;
        }
        actor_release(item);
    }
}

/* The item flies from behind his head. If a hero catches it, the bros have it back. */
void popple_throw_item_release(struct Actor *obj)
{
    struct Sprite *pose = obj->sprite;

    if (pose->flags.bits.animDone)
    {
        struct ActorPart *data = obj->part;

        if (data->enemyState & STOLEN_ITEM)
        {
            struct Actor *item;

            item = actor_spawn(data, (u16)obj->work.args.spawnId, obj->baseX / 0x100 - 0x14,
                               obj->baseY / 0x100 - 1, obj->baseZ / 0x100 + 0x14, pose->oam.bits.flipX,
                               1); /* bit 6: flipped */
            obj->child = item;
            item->showFlags.bits.shadow = 0;
            pass_hit_flags(item, obj);
            item->state = thrown_item_start;
            item->onEnd = actor_end_attack;
            item->attack = obj->attack;
            item->target = obj->target;
            contact_list_add_enemy(item);
            item->handlers[0] = thrown_item_caught;
            item->work.args.delay = obj->work.args.delay;
            item->work.args.speed = obj->work.args.speed;
            item->work.args.x = obj->work.args.x;
            item->work.args.spawnId = obj->work.args.spawnId;
            item->drawGroup = 0xFF;
            sprite_set_action(item, 0, 0, 0);
        }
        obj->attack = NULL;
        sprite_set_action(obj, 0xC, 0, 0);
        obj->sprite->flags.bits.mode = ANIM_HOLD_LAST;
        obj->state = popple_throw_item_end;
    }
}

/* The item flies on in an arc, slowed down by the air, until it hits the ground. */
void thrown_item_fly(struct Actor *obj)
{
    s32 height;

    obj->u.dx = (obj->u.dx * 253) / 0x100;

    obj->dy = (obj->dy * 253) / 0x100;

    obj->dh += obj->dhStep;
    obj->posX = obj->baseX + obj->u.dx;
    obj->posY = obj->baseY + obj->dy;
    height = obj->baseZ + obj->dh;
    obj->posZ = height;
    if (obj->dh <= 0 && height <= obj->ground)
    {
        obj->posZ = obj->ground;
        actor_release(obj);
    }
}

/* Walks up to the bros. */
void popple_rush_walk_up(struct Actor *obj)
{
    aim_past_bros(obj);
    obj->flags.bits.absTarget = 1;
    obj->motionSpeed = obj->work.args.speed << 8;
    obj->motionStart = 0;
    start_motion(obj);
    play_sound(0x11C, -1);
    sprite_set_action(obj, 0xD, 0, 0);
    obj->state = popple_rush_wind_up;
}

void popple_rush_dash(struct Actor *obj)
{
    if (--obj->timer < 0)
    {
        play_sound(0x11A, -1);
        contact_list_add_enemy(obj);
        obj->handlers[0] = popple_rush_touch;
        obj->handlers[1] = popple_rush_hit_by_jump;
        obj->targetX = obj->target->part->homeX;
        obj->targetY = obj->target->part->homeY;
        obj->targetZ = obj->target->part->homeZ;
        obj->flags.bits.absTarget = 1;
        obj->motionSpeed = 0x200;
        obj->motionStart = 0;
        start_motion(obj);
        sprite_set_action(obj, 0x12, 0, 0);
        obj->timer = 0x30;
        obj->state = popple_rush_step_back;
    }
}

/* Goes back a few steps after he hit or missed. */
void popple_rush_step_back(struct Actor *obj)
{
    if (obj->motionLeft == 0)
    {
        if (--obj->timer < 0)
        {
            sound_stop_song(0x11A);
            contact_list_remove(obj);
            aim_past_bros(obj);
            obj->flags.bits.absTarget = 1;
            obj->motionSpeed = 0x200;
            obj->motionStart = 0;
            start_motion(obj);
            sprite_set_action(obj, 0xD, 0, 0);
            obj->state = popple_rush_end;
        }
    }
}

void popple_rush_end(struct Actor *obj)
{
    if (obj->motionLeft == 0)
    {
        obj->state = enemy_go_home_when_there;
    }
}

s32 popple_rush_hit_by_jump(struct Actor *obj, struct Actor *partner, s32 kind)
{
    sound_stop_song(0x11A);
    return enemy_hit_by_jump(obj, partner, kind);
}

s32 popple_rush_touch(struct Actor *obj, struct Actor *partner, s32 kind)
{
    sound_stop_song(0x11A);
    return enemy_attack_hit(obj, partner, kind);
}

/* Turns to the hero he has chosen. */
void popple_rush_wind_up(struct Actor *obj)
{
    if (obj->motionLeft == 0)
    {
        sound_stop_song(0x11C);
        sprite_set_action(obj, obj->target->part->id != PART_ID_MARIO ? 0x11 : 0xF, 0, 0);
        obj->timer = obj->work.args.delay;
        obj->state = popple_rush_dash;
    }
}

/* A hero got hold of the item: back into the bros' bag. */
s32 thrown_item_caught(struct Actor *obj, struct Actor *partner, s32 kind)
{
    obj->state = thrown_item_remove;
    if (obj->part->enemyState & STOLEN_ITEM)
    {
        battle_change_item_count(obj->part->enemyState & 0x7F, 1);
        obj->part->enemyState = 0;
    }
    return 1;
}

void thrown_item_start(struct Actor *obj)
{
    obj->ground = obj->target->part->homeZ;
    obj->dhStep = jump_velocity(&obj->u.dx, &obj->dy, &obj->dh, obj->target->part->homeX - obj->baseX,
                                obj->target->part->homeY - obj->baseY, obj->ground - obj->baseZ, 0x2800,
                                0x7CC, 0xFD, NULL);
    obj->state = thrown_item_fly;
}

void popple_throw_item_end(struct Actor *obj)
{
    if (obj->sprite->flags.bits.animDone)
    {
        sprite_set_action(obj, 0, 0, 0);
        actor_end_attack(obj);
    }
}

/* The robbed hero sinks back to the ground. */
void hero_robbed_sink(struct Actor *obj)
{
    if (obj->posZ > 0x200)
    {
        obj->posZ -= 0x200;
    }
    else
    {
        obj->posZ = 0;
    }
}

void popple_steal_end(struct Actor *obj)
{
    if (obj->motionLeft == 0)
    {
        sprite_set_action(obj, 0, 0, 0);
        obj->sprite->oam.flip.x ^= 1;
        actor_end_attack(obj);
    }
}

void popple_steal_dash_end(struct Actor *obj)
{
    if (obj->motionLeft == 0)
    {
        sprite_set_action(obj, 8, 0, 0);
        play_sound(0x126, -1);
        obj->timer = 0x30;
        obj->state = popple_steal_step_back;
    }
}

s32 popple_steal_hit_by_hammer(struct Actor *obj, struct Actor *partner, s32 kind)
{
    sound_stop_song(0x11C);
    return enemy_hit_by_hammer(obj, partner, kind);
}

/* Turns to the hero he has chosen and waits. */
void popple_steal_wind_up(struct Actor *obj)
{
    if (obj->motionLeft == 0)
    {
        sprite_set_action(obj, obj->target->part->id != PART_ID_MARIO ? 6 : 4, 0, 0);
        sound_stop_song(0x11C);
        obj->timer = obj->work.args.delay;
        obj->state = popple_steal_dash;
    }
}

/* Popple runs into a hero. */
s32 popple_rush(struct Actor *obj)
{
    obj->state = popple_rush_wait;
    return 1;
}

/* Popple throws the item he stole at a hero. */
s32 popple_throw_item(struct Actor *obj)
{
    obj->state = popple_throw_item_take;
    return 1;
}

/* Popple uses the item he stole on himself or his partner. */
s32 popple_use_item(struct Actor *obj)
{
    obj->state = popple_use_item_take;
    return 1;
}

/* Popple steals an item. */
s32 popple_steal(struct Actor *obj)
{
    obj->state = popple_steal_wait;
    return 1;
}

/* One of his four attacks at random. */
s32 popple_random_attack(struct Actor *obj)
{
    u32 pick = rand_below(4, mt19937_next());

    switch (pick)
    {
    case 0:
        obj->state = popple_steal_wait;
        break;
    case 1:
        obj->state = popple_use_item_take;
        break;
    case 2:
        obj->state = popple_throw_item_take;
        break;
    case 3:
        obj->state = popple_rush_wait;
        break;
    }
    return 1;
}

void popple_rush_wait(struct Actor *obj)
{
    if (is_unpacking() == 0)
    {
        obj->state = popple_rush_walk_up;
    }
}

void thrown_item_remove(struct Actor *obj)
{
    actor_release(obj);
}

/* Without an item he does nothing. */
void popple_throw_item_take(struct Actor *obj)
{
    u32 held = obj->part->enemyState;

    if (!(held & STOLEN_ITEM) || held == STOLEN_NOTHING)
    {
        obj->state = NULL;
    }
    else
    {
        LOAD_STOLEN_ITEM_SPRITE(obj);
        obj->state = popple_throw_item_wind_up;
    }
}

/* Without an item he does nothing. */
void popple_use_item_take(struct Actor *obj)
{
    u32 held = obj->part->enemyState;

    if (!(held & STOLEN_ITEM) || held == STOLEN_NOTHING)
    {
        obj->state = NULL;
    }
    else
    {
        held &= 0x7F;
        gWorld->item = held;
        gWorld->usedItem = &gItemTable[held];
        load_item_sprites(held);
        obj->motionSpeed = 0x100;
        obj->state = popple_use_item_wind_up;
    }
}

/* Waits until nothing else is going on in the battle. */
void popple_steal_wait(struct Actor *obj)
{
    if (is_unpacking() == 0)
    {
        obj->state = popple_steal_walk_up;
    }
}

void popple_throw_item_wind_up(struct Actor *obj)
{
    if (is_unpacking() == 0)
    {
        sprite_set_action(obj, 0xA, 0, 0);
        obj->sprite->flags.bits.mode = ANIM_HOLD_LAST;
        obj->state = popple_throw_item_swing;
    }
}

void popple_use_item_wind_up(struct Actor *obj)
{
    sprite_set_action(obj, 0xA, 0, 0);
    obj->sprite->flags.bits.mode = ANIM_HOLD_LAST;
    obj->state = popple_use_item_swing;
}

void popple_throw_item_swing(struct Actor *obj)
{
    if (obj->sprite->flags.bits.animDone)
    {
        sprite_set_action(obj, 0xB, 0, 0);
        obj->sprite->flags.bits.mode = ANIM_HOLD_LAST;
        obj->state = popple_throw_item_release;
    }
}

void popple_use_item_swing(struct Actor *obj)
{
    if (obj->sprite->flags.bits.animDone)
    {
        sprite_set_action(obj, 0xB, 0, 0);
        obj->sprite->flags.bits.mode = ANIM_HOLD_LAST;
        play_sound(0x128, -1);
        obj->state = popple_use_item_toss;
    }
}

void popple_use_item_toss(struct Actor *obj)
{
    if (obj->sprite->flags.bits.animDone && is_unpacking() == 0)
    {
        actor_toss_used_item(obj);
        obj->attack = NULL;
        sprite_set_action(obj, 0xC, 0, 0);
        obj->sprite->flags.bits.mode = ANIM_HOLD_LAST;
        obj->state = popple_use_item_end;
    }
}

void popple_use_item_end(struct Actor *obj)
{
    if (obj->sprite->flags.bits.animDone)
    {
        sprite_set_action(obj, 0, 0, 0);
        actor_end_attack(obj);
    }
}

/* Starts a point model: `step` draws it at (x, y, z) each frame for `frames` frames, as `count` sprites of
 * spriteId. Its data starts with the state, `stateWords` words. Behind it come the points: `count` of them on a unit
 * circle, unless noPoints is set (then they are part of the state). */
void point_model_spawn(u32 x, u32 y, u32 z, u32 frames, void (*step)(struct PointModel *), u32 spriteId,
                       u32 anim, u32 noPoints, u32 count, u32 mirrored, u32 flipX, const u32 *state,
                       u32 stateWords)
{
    struct PointModel *model;
    struct Sprite *sprite;
    u32 *out;
    u32 total;
    u32 *p;
    u32 *q;
    s32 angle;
    s32 value;

    model = model_task_add(step);
    model->x = x;
    model->y = y;
    model->z = z;
    model->timer = frames;
    model->mirrored = mirrored;
    sprite = sprite_create(spriteId, anim, 2, 1);
    sprite->oam.flip.x = flipX;
    model->sprite = sprite;
    total = count;
    out = heap_alloc_block(1, (count * 3 + stateWords) << 2, gPairFxTag);
    model->data = out;
    while (stateWords-- != 0)
        *out++ = *state++;
    if (!noPoints)
    {
        while (count-- != 0)
        {
            *(q = out++) = gCosineTable[DIV(count << 8, total) & 0xFF] / 0x40;
            *(q = out++) = 0;
            angle = DIV(count << 8, total);
            p = out;
            value = gSineTable[angle & 0xFF];
            out = p + 1;
            if (value < 0)
                value += 0x3F;
            *p = value >> 6;
        }
    }
}

/* Starts the effect `type` at (x, y, h) for `owner`, which may be NULL. Types of 0xFFE9 and up are single
 * commands (enum FxOp), other types above 0xF000 an entry of gEffectRoutineTable, lower ones the place of
 * the effect in gEffectScriptTable. Returns the task that runs the effect, if it needs one. */
void *effect_spawn_at(s32 type, s32 x, s32 y, s32 h, struct Actor *owner)
{
    struct TaskNode *countdown;
    struct ActorPart *data;
    void (*routine)();
    s16 *cursor;
    s32 skipWords;
    u32 mirror;
    u32 tile;
    u32 attr;

    if (type == 0)
        return NULL;
    if (owner != NULL)
        mirror = owner->sprite->oam.bits.flipX;
    else
        mirror = 0;
    switch (type)
    {
    case FX_OP_OWNER_DETACH:
        if (owner == NULL)
            return NULL;
        if (owner->part == NULL)
            return NULL;
        if (owner->sprite == NULL)
            return NULL;
        sprite_hide(owner->sprite);
        break;
    case FX_OP_OWNER_REMOVE:
        if (owner == NULL)
            return NULL;
        data = owner->part;
        if (data == NULL)
            return NULL;
        data->battleFlags.bits.goingDown = 0;
        part_leave_ring(data);
        battle_raise_events_and_pause(BATTLE_EVENT_ENEMY_GONE);
        break;
    case FX_OP_DIM:
        battle_fade_start_background(4, (u16)x, y);
        countdown = blocking_task_add(fx_dim_countdown);
        countdown->timer = h;
        return countdown;
    case FX_OP_DIM_END:
        battle_fade_resume(1, -1);
        break;
    default:
        if ((type & 0xF000) == 0xF000)
        {
            gEffectRoutineTable[type & 0xFFF](x, y - h, -y, mirror);
            break;
        }
        cursor = (s16 *)&gEffectScriptTable[type];
        skipWords = *cursor++;
        cursor += skipWords;
        switch (*cursor++)
        {
        case FX_KIND_NOTHING:
        case FX_KIND_NOTHING_2:
            return NULL;
        case FX_KIND_SINGLE:
            return effect_spawn_at(cursor[0], mirror ? x - cursor[1] : x + cursor[1], y + cursor[2],
                                   h + cursor[3], owner);
        case FX_KIND_SCRIPT:
            routine = fx_script_start;
            break;
        case FX_KIND_SEQUENCE:
            routine = fx_sequence_start;
            break;
        case FX_KIND_SPAWN_LIST:
            routine = fx_spawn_list_start;
            break;
        case FX_KIND_SPRITE:
            routine = fx_sprite_start;
            break;
        case FX_KIND_KEYFRAMES:
            routine = fx_keyframes_step;
            break;
        case FX_KIND_ACTION:
            if (owner->part->id == PART_ID_LUIGI)
                cursor += 2;
            tile = SPRITE_ID(owner->sprite);
            attr = owner->sprite->anim;
            owner->returnSprite = 0;
            owner->returnAction = 0;
            sprite_set_action(owner, cursor[1], cursor[0], 0);
            owner->returnSprite = tile;
            owner->returnAction = attr;
            owner->sprite->callback = (SpriteCallback)actor_end_fx_action;
            owner->sprite->gfx.bits.callAlways = 0;
            owner->sprite->callbackArg = (s32)owner->part;
            return NULL;
        case FX_KIND_PARTICLES:
            routine = fx_particles_start;
            break;
        case FX_KIND_MOVE_MAP:
            routine = fx_move_map_start;
            break;
        case FX_KIND_TILES:
            if (owner != NULL)
                sprite_copy_tile_strip(owner->sprite, (struct TileStrip *)cursor);
            return NULL;
        default:
            for (;;)
                ;
        }
        {
            struct EffectTask local;
            struct EffectTask *task;
            struct EffectTask *next;

            local.x = x;
            local.y = y;
            local.z = h;
            local.script = cursor;
            local.u.owner = owner;
            local.timer = 0;
            local.fn = routine;
            routine(&local);
            if (local.fn != NULL)
            {
                task = blocking_task_add(local.fn);
                next = task->next;
                *task = local;
                task->next = next;
                return task;
            }
        }
        break;
    }
    return NULL;
}

/* Runs commands of an effect script (enum FxOp) until one asks for a wait. */
void fx_script_step(struct EffectTask *fx)
{
    s16 *args;
    u16 op;

    for (;;)
    {
        if (fx->timer > 0)
        {
            fx->timer--;
            return;
        }
        switch (fx->timer)
        {
        case FX_WAIT_END:
            fx->fn = NULL;
            return;
        case FX_WAIT_OWNER_IDLE:
            if (fx->u.owner != NULL && fx->u.owner->state != NULL && fx->u.owner->mode.bits.side != SIDE_OUT)
                return;
            break;
        case FX_WAIT_NOT_BUSY:
            if ((u8)is_unpacking())
                return;
            break;
        case FX_WAIT_OWNER_LANDED:
            if (fx->u.owner != NULL && fx->u.owner->mode.bits.side != SIDE_OUT &&
                fx->u.owner->posZ != fx->u.owner->part->homeZ)
                return;
            break;
        }
        args = fx->script;
        op = *args++;
        switch (op)
        {
        case FX_OP_OWNER_REMOVE:
            if (fx->u.owner != NULL)
            {
                struct ActorPart *data = fx->u.owner->part;

                if (data != NULL)
                {
                    data->battleFlags.bits.goingDown = 0;
                    part_leave_ring(data);
                    battle_raise_events_and_pause(BATTLE_EVENT_ENEMY_GONE);
                }
            }
            break;
        case FX_OP_OWNER_DETACH:
            if (fx->u.owner != NULL && fx->u.owner->part != NULL)
                sprite_hide(fx->u.owner->sprite);
            break;
        case FX_OP_DIM:
            /* only one at a time: gWorld[0xC] bit 1 is cleared by FX_OP_DIM_END */
            if (!gWorld->brosFlags.bits.dimmed)
            {
                battle_fade_start_background(4, (u16)args[0], args[1]);
                ((struct TaskNode *)blocking_task_add(fx_dim_countdown))->timer = args[2];
                gWorld->brosFlags.bits.dimmed = 1;
            }
            args += 3;
            break;
        case FX_OP_DIM_END:
            battle_fade_resume(1, -1);
            gWorld->brosFlags.bits.dimmed = 0;
            break;
        case FX_OP_LIGHT_START:
            light_shape_start((u16)args[0]);
            args++;
            break;
        case FX_OP_LIGHT_CIRCLE:
            light_shape_draw_circle(fx->x + args[0], fx->y + args[1], fx->z + args[2], args[3]);
            args += 4;
            break;
        case FX_OP_LIGHT_POINTS:
            light_shape_load_points(&gLightShapePoints[(u16)args[0]]);
            args++;
            break;
        case FX_OP_LIGHT_SCALE:
            light_shape_scale(args[0], args[1], args[2]);
            args += 3;
            break;
        case FX_OP_LIGHT_ROTATE_X:
            light_shape_rotate_x(args[0]);
            args++;
            break;
        case FX_OP_LIGHT_ROTATE_Y:
            light_shape_rotate_y(args[0]);
            args++;
            break;
        case FX_OP_LIGHT_ROTATE_Z:
            light_shape_rotate_z(args[0]);
            args++;
            break;
        case FX_OP_LIGHT_MOVE:
            light_shape_move(args[0], args[1], args[2]);
            args += 3;
            break;
        case FX_OP_LIGHT_POLYGON:
            light_shape_draw_polygon(fx->x + args[0], fx->y + args[1], fx->z + args[2]);
            args += 3;
            break;
        case FX_OP_LIGHT_STOP:
            light_shape_stop();
            break;
        case FX_OP_PICTURE_SHOW:
            fx_picture_show(args[0]);
            args++;
            break;
        case FX_OP_PICTURE_REMOVE:
            fx_picture_remove();
            break;
        case FX_OP_PICTURE_SCROLL:
            fx_picture_scroll(args[0], args[1]);
            args += 2;
            break;
        case FX_OP_PICTURE_TILES:
            vblank_task_add(fx_picture_copy_tiles, args);
            args += 3;
            break;
        case FX_OP_OWNER_TILES:
            if (fx->u.owner != NULL)
                sprite_copy_tile_strip(fx->u.owner->sprite, (struct TileStrip *)args);
            args += 3;
            break;
        case FX_OP_SOUND:
            play_sound(args[0], -1);
            args++;
            break;
        case FX_OP_SLOTS_REFRESH_TASK:
        {
            struct Actor *owner = fx->u.owner;

            ((struct TaskNode *)late_task_add(sprite_palette_anim_replace, owner->sprite))->data =
                (void *)(s32)args[0];
            args++;
            break;
        }
        case FX_OP_SLOTS_REFRESH:
            sprite_palette_anim_stop(fx->u.owner->sprite, args[0]);
            args++;
            break;
        case FX_OP_OWNER_ACTION:
            sprite_set_action(fx->u.owner, args[1], args[0], 0);
            args += 2;
            break;
        default:
            /* any other value is an effect to spawn */
            effect_spawn_at(op, fx->x + args[0], fx->y + args[1], fx->z + args[2], fx->u.owner);
            args += 3;
            break;
        }
        fx->timer = *args++;
        fx->script = args;
    }
}

/* Starts the effects of a list, each when its time has come. A record is the effect, its offset (x, y,
 * h), which is mirrored with the owner, and the frames until the next one; below 0 ends the list. */
void fx_spawn_list_step(struct EffectTask *fx)
{
    while (fx->timer == 0)
    {
        s16 *rec = fx->script;
        u16 type = rec[0];

        if (type == 0xFFFD)
        {
            effect_spawn_at(type, rec[1], rec[2], rec[3], NULL);
        }
        else
        {
            s32 x = fx->x;
            struct Actor *owner = fx->u.owner;

            if (owner != NULL && owner->sprite->oam.bits.flipX)
            {
                x -= rec[1];
            }
            else
            {
                x += rec[1];
            }
            effect_spawn_at(type, x, fx->y + rec[2], fx->z + rec[3], owner);
        }
        fx->timer = rec[4];
        fx->script = rec + 5;
    }
    if (fx->timer < 0)
    {
        fx->fn = NULL;
    }
    else
    {
        fx->timer--;
    }
}

/* Moves the owner's sprite along up to three tracks of gFxKeyframes: x is the key of its offset (dx, dy,
 * last frame), y the key of its size (width, height, last frame) and z the key of its action (frame,
 * action). The objects that belong to the owner move with it. */
void fx_keyframes_step(struct EffectTask *fx)
{
    struct Actor *owner;
    struct Actor *child;
    struct ActorPart *listHead;
    struct ActorPart *first;
    struct ActorPart *cur;
    s32 timer;
    s32 offsetTrack;
    s32 sizeTrack;
    s32 actionTrack;

    if (++fx->timer == 1)
    {
        s16 *script = fx->script;

        fx->x = script[0] + 1;
        fx->y = script[1] + 1;
        fx->z = script[2] + 1;
    }
    owner = fx->u.owner;
    timer = fx->timer;
    offsetTrack = fx->x;
    sizeTrack = fx->y;
    actionTrack = fx->z;
    actor_apply_keyframes(owner, offsetTrack, sizeTrack);
    /* an owner that is its data's own object also moves its children and the data's record list */
    if (owner->part != NULL && &owner->part->body == owner)
    {
        for (child = owner->child; child != NULL; child = child->child)
        {
            if (child->flags.bits.attached)
            {
                actor_apply_keyframes(child, offsetTrack, sizeTrack);
            }
        }
        listHead = owner->part;
        first = listHead->link;
        if (first != NULL)
        {
            for (cur = first; cur != listHead; cur = cur->link)
            {
                if (cur->body.sprite != owner->sprite)
                {
                    actor_apply_keyframes(&cur->body, offsetTrack, sizeTrack);
                }
            }
        }
    }
    if (offsetTrack != 0)
    {
        const s16 *key = &gFxKeyframes[offsetTrack];

        if (key[2] < 0)
        {
            fx->x = 0;
        }
        else if (key[2] < timer)
        {
            fx->x += 3;
        }
    }
    if (sizeTrack != 0)
    {
        const s16 *key = &gFxKeyframes[sizeTrack];

        if (key[2] < 0)
        {
            fx->y = 0;
        }
        else if (key[2] < timer)
        {
            fx->y += 3;
        }
    }
    if (actionTrack != 0)
    {
        const s16 *key = &gFxKeyframes[actionTrack];

        if (key[0] < timer)
        {
            /* key[2] is the next key's frame */
            if (key[2] < 0)
            {
                fx->z = 0;
            }
            else
            {
                fx->z += 2;
            }
        }
        else if (key[0] == timer)
        {
            if (!owner->sprite->flags.bits.hidden)
            {
                sprite_set_action(owner, key[1], 0, 0);
            }
        }
    }
    if (fx->x == 0 && fx->y == 0 && fx->z == 0)
    {
        fx->fn = NULL;
    }
}

/* A star in a random direction from the middle, at least params[0] away. It flies towards the viewer or
 * away. */
u32 particle_starfield_init(struct SpriteNode *node, s16 *src)
{
    u32 rnd;
    u32 elev;
    u32 vert;
    s32 horiz;
    u32 heading;
    s32 t;
    s32 dirX;
    s32 dirY;
    s32 dist;

    rnd = mt19937_next();
    elev = rnd & 0xFF;
    rnd >>= 8;
    vert = elev * elev;
    horiz = SQRT(~(vert * vert));
    heading = rnd & 0xFF;
    rnd >>= 8;
    dirX = (horiz * (gCosineTable[heading & 0xFF] / 0x40)) / 0x100;
    dirY = (horiz * (gSineTable[heading & 0xFF] / 0x40)) / 0x100;
    dist = (rnd & 0xFF) + src[0];
    rnd >>= 8;
    if ((rnd & 1) != 0)
    {
        vert = -vert;
    }
    node->x = (dirX * dist) / 0x2000;
    node->y = (s32)(vert * dist) / 0x2000;
    node->z = (dirY * dist) / 0x2000 + (src[1] << 8);
    node->vx = 0;
    node->vy = 0;
    t = src[2];
    node->vz = t << 8;
    node->life = 1;
    return 1;
}

/* A drop that jumps up and drifts in a random direction, with 75 to 100% of the speeds in params. */
u32 particle_fountain_init(struct SpriteNode *node, s16 *src)
{
    u32 rnd;
    u32 riseScale;
    u32 speedScale;
    s32 speed;
    u32 heading;

    node->x = 0;
    node->z = 0;
    node->y = -0x400;
    rnd = mt19937_next();
    riseScale = -((rnd & 0xFF) + 0x300) >> 2;
    node->vy = (src[0] * riseScale) >> 8;
    rnd >>= 8;
    heading = rnd & 0xFF;
    rnd >>= 8;
    speedScale = ((rnd & 0xFF) + 0x300) >> 2;
    speed = (src[1] * speedScale) >> 8;
    node->vx = speed * (gCosineTable[heading & 0xFF] / 0x40) / 0x100;
    node->vz = speed * (gSineTable[heading & 0xFF] / 0x40) / 0x100;
    node->life = 1;
    return 5;
}

/* The drop spirals up and out: vx is the radius, turn its growth, vz the angle. */
void particle_spiral_step(struct SpriteNode *node, s16 *params)
{
    s32 radius;

    node->y -= node->vy;
    node->vx += node->turn;
    node->vz += params[3];

    node->vy = (node->vy * params[4]) / 0x100;

    node->turn = (node->turn * params[5]) / 0x100;

    /* the tables hold 1.0 as 0x4000; >> 6 makes it 0x100 */
    radius = node->vx;
    node->x = (radius * (gCosineTable[*(u8 *)&node->vz] / 0x40)) / 0x100;

    node->z = (radius * (gSineTable[*(u8 *)&node->vz] / 0x40)) / 0x100;
    node->life--;
}

/* Rotates the pair (*a, *b) by the table angle; cos/sin are scaled down to 1.0 = 0x100. */
static inline void rotate_pair(s32 *a, s32 *b, s32 angle)
{
    s32 t = *a;

    *a = ((t * (gCosineTable[angle] / 64)) - (*b * (gSineTable[angle] / 64))) / 256;
    *b = ((*b * (gCosineTable[angle] / 64)) + (t * (gSineTable[angle] / 64))) / 256;
}

/* Circles in a tilted plane, slowly closing in: vx is the radius, vy the angle. */
void particle_orbit_step(struct SpriteNode *node)
{
    s32 radius;
    s32 angle;
    s32 x;
    s32 y;
    s32 z;
    radius = node->vx;
    angle = node->vy;
    radius = (radius * 254) / 256;
    angle += 4;
    x = radius * (gCosineTable[angle & 0xFF] / 64);
    y = radius * (gSineTable[angle & 0xFF] / 64);
    z = 0;
    rotate_pair(&y, &z, 20);
    rotate_pair(&z, &x, 20);
    node->x = x;
    node->y = y;
    node->z = z;
    node->vx = radius;
    node->vy = angle;
    node->life--;
}

/* A cloud of particles. Their tiles come from a picture of the archive; they use OBJ palette 15, which is
 * given back when the last cloud has gone (gWorld->palette15Users). */
void fx_particles_start(struct EffectTask *task)
{
    struct NodeEffectScript *script = (struct NodeEffectScript *)task->script;

    queue_tile_upload(2, picture_entry(gPictureOffsets[script->picture]), (void *)0x06016800, 0x100, NULL, 0);
    MEM_COPY(picture_palette(script->picture + 1), OBJ_PALETTE(15), 0x20);
    gSys.objPalDirty |= 1 << 15;
    gWorld->palette15Users++;
    task->u.nodes = NULL;
    task->timer = script->count;
    task->frame = 0;
    task->fn = fx_particles_step;
}

/* Gives OBJ palette 15 its own colours back. */
#define RESTORE_PARTICLE_PALETTE()                                  \
    {                                                               \
        u8 *pal;                                                    \
                                                                    \
        if (gSys.gbPlayer == 1 && gSpritePalettes[7] != NULL)       \
            pal = (u8 *)gSpritePalettesBright[7][1];                \
        else                                                        \
            pal = (u8 *)gSpritePalettes[7][1];                      \
        MEM_COPY(pal, OBJ_PALETTE(15), 0x20);                       \
        gSys.objPalDirty |= 1 << 15;                                \
        if ((u8)palette_fade_state(gWorld->fader))                  \
            MEM_COPY(pal, gWorld->fader->palettes + 31 * 16, 0x20); \
    }

/* Adds new particles, moves all of them and draws the ones on the screen. With a depth, the farther ones
 * are drawn smaller. */
void fx_particles_step(struct EffectTask *task)
{
    u16 *oam;
    u16 *script;
    s16 kind;
    s16 mode;
    s32 pos[3];
    s32 ret;
    struct SpriteNode *node;
    struct SpriteNode *prev;
    struct SpriteNode *next;
    s32 depth;
    s32 x;
    s32 y;
    s16 duration;

    oam = gSys.oamCur;
    script = task->script;
    kind = script[0];
    duration = ((struct NodeEffectScript *)script)->duration;
    if (duration != 0 && duration < ++task->frame)
    {
        node = task->u.nodes;
        while (node != NULL)
        {
            struct SpriteNode *nx = node->next;

            sprite_node_release(node);
            node = nx;
        }
        if (gWorld->palette15Users != 0 && --gWorld->palette15Users == 0)
        {
            RESTORE_PARTICLE_PALETTE();
        }
        task->fn = NULL;
        return;
    }
    script += 4;

    mode = kind & 0xC0;
    kind = kind & 0x3F;
    pos[0] = task->x;
    pos[1] = task->y;
    pos[2] = task->z;
    world_to_screen(&pos[0], &pos[1], &pos[2], 0);
    ret = -1;
    while (task->timer != 0)
    {
        struct SpriteNode *added;

        task->timer--;
        added = sprite_node_alloc_empty();
        added->next = task->u.nodes;
        task->u.nodes = added;
        if (ret < 0)
            ret = gParticleInitFns[kind](added, script, task);
        else
            gParticleInitFns[kind](added, script, task);
        if (--ret <= 0)
            break;
    }
    prev = NULL;
    for (node = task->u.nodes; node != NULL; node = next)
    {
        next = node->next;
        if (node->life != 0)
        {
            prev = node;
            gParticleStepFns[kind](node, script, task);
            depth = node->z + 0x8000;
        }
        else
        {
            /* a dead node: unlink and free it */
            if (prev != NULL)
                prev->next = next;
            else
                task->u.nodes = next;
            sprite_node_release(node);
            continue;
        }
        /* skip nodes behind the camera or too far away */
        if (depth <= 0)
            continue;
        if (depth > 0x40000)
            continue;
        x = node->x;
        y = node->y;
        if (mode != 0)
        {
            x = DIV(x << 8, depth) + pos[0];
            if (mode == 0x40)
                y = DIV(y << 8, depth) + pos[1];
            else
                y = DIV((y + 0x3000) << 8, depth) + pos[1] - 0x60;
        }
        else
        {
            x = x / 128 + pos[0];
            y = y / 128 + pos[1];
        }
        if (x >= -8 && y >= -8 && x <= 0xF0 && y <= 0xA0)
        {
            oam[0] = y & 0xFF;
            oam[1] = x & 0x1FF;
            oam[2] = 0xF340;
            if (mode != 0)
            {
                if (depth > 0x15555)
                    oam[2] += 7;
                else if (depth > 0xCCCC)
                    oam[2] += 6;
                else if (depth > 0x9249)
                    oam[2] += 5;
                else if (depth > 0x71C7)
                    oam[2] += 4;
                else if (depth > 0x5D17)
                    oam[2] += 3;
                else if (depth > 0x4EC4)
                    oam[2] += 2;
                else if (depth > 0x4444)
                    oam[2] += 1;
            }
            oam += 4;
        }
    }
    gSys.oamCur = oam;
    if (task->u.nodes != NULL)
        return;
    if (--gWorld->palette15Users == 0)
    {
        RESTORE_PARTICLE_PALETTE();
    }
    task->fn = NULL;
}

/* The links fall to the ground, held together by chain_links_step. */
void chain_step_and_draw(struct ChainLink *links, s32 count)
{
    struct OamNode *spr;
    s32 pos[3];
    s32 i;
    u32 flags;
    u32 pal;

    for (i = 0; i < count; i++)
    {
        links[i].vz -= 0x56;
        if (links[i].z < 0 && links[i].vz < 0)
        {
            links[i].vx = 0;
            links[i].vy = 0;
            links[i].vz = 0;
            links[i].z = 0;
        }
    }
    chain_links_step(links, count);
    spr = gModelCtx->oamCur;
    flags = 0;
    for (i = 0; i < count; i++)
    {
        u32 bits = flags & 0x3FF;
        u16 zero = 0;

        pos[0] = links[i].x / 256;
        pos[1] = links[i].y / 256;
        pos[2] = links[i].z / 256;
        world_to_screen(&pos[0], &pos[1], &pos[2], 0);
        pos[0] -= 4;
        pos[1] -= 4;
        pal = 1;
        if (pos[0] >= -4 && pos[1] >= -4 && pos[0] <= 244 && pos[1] <= 164)
        {
            spr->attr3 = zero;
            spr->key = (pos[2] << 14) | 0x80000000;
            spr->attr0 = zero;
            spr->attr1 = zero;
            spr->attr2 = zero;
            oam_node_set_position(spr, pos[0], pos[1]);
            spr->attr2 = (spr->attr2 & 0xFC00) | 4 | bits;
            spr->attr2 = (spr->attr2 & 0x0FFF) | (pal << 12) | bits;
            spr->attr2 = (spr->attr2 & 0xF3FF) | ((spr->key >> 30) << 10);
            spr = spr->next;
        }
    }
    gModelCtx->oamCur = spr;
}

/* Starts the light: a circle or polygon in one colour is blended over the scene. It is BG2 with a full
 * tile of that colour, seen only inside window 0; an HBlank DMA gives the window its edges for each line. */
void light_shape_start(u32 color)
{
    u16 rgb = color;
    s32 i;
    u32 *p;
    void (*savedIrq)(void) = gWorld->savedIrq;

    if (savedIrq == NULL)
    {
        gWorld->effectState.bldCnt = REG_BUF_BLDCNT;
        gWorld->savedWinOut = REG_BUF_WINOUT;
        gWorld->savedIrq = gSys.irqCallback;
        REG_BUF_BLDCNT = BLDCNT_TGT1_BG2 | BLDCNT_EFFECT_BLEND | BLDCNT_TGT2_BG0 | BLDCNT_TGT2_BG1 |
                         BLDCNT_TGT2_BG2 | BLDCNT_TGT2_OBJ | BLDCNT_TGT2_BD;
        REG_BUF_WINOUT = WIN_BG0 | WIN_BG1 | WIN_BG3 | WIN_OBJ | WIN_EFFECTS | WIN_OTHER(WIN_ALL_LAYERS);
        REG_BUF_WIN0H = 0;
        set_irq_callback(2, light_shape_first_vblank);
        MEM_FILL(0, gWorkBuf->lines.windows, 4);
        p = (u32 *)0x06007FFC;
        for (i = 0; i < 8; i++)
            *p-- = 0xEEEEEEEE;
        BG_PALETTE(14)[14] = rgb;
        gSys.bgPalDirty |= 0x4000;
        gWorld->displayFlags.bits.lineBuffer = 0;
    }
}

void light_shape_stop(void)
{
    void (*savedIrq)(void) = gWorld->savedIrq;
    if (savedIrq != NULL)
    {
        REG_BUF_BLDCNT = gWorld->effectState.bldCnt;
        REG_BUF_WINOUT = gWorld->savedWinOut;
        REG_BUF_WIN0H = WIN_RANGE(0, 240);
        set_irq_callback(2, savedIrq);
        gWorld->effectState.bldCnt = 0;
        gWorld->savedWinOut = 0;
        gWorld->savedIrq = NULL;
        MEM_FILL(0, (u8 *)0x0600F000, 0x500);
        DmaStop(0);
    }
}

/* The circle around (x, y, z). A line of the table holds the edges as left << 8 | right, twice. */
void light_shape_draw_circle(s32 x, s32 y, s32 z, u32 radius)
{
    u32 *out;
    u32 radiusSq;
    s32 row;

    if (gWorld->savedIrq != NULL)
    {
        battle_map_world_to_screen(gWorld->battleMap, &x, &y, &z, 0);
        out = gWorkBuf->lines.windows[gWorld->displayFlags.bits.lineBuffer];
        radiusSq = radius * radius;
        for (row = 0; row < 160; row++)
        {
            s32 half;
            s32 right;
            u32 span;

            /* half width of the circle on this row: sqrt(r^2 - dy^2) */
            half = y - row;
            half *= half;
            half = radiusSq - half;
            if (half <= 0)
            {
                *out++ = 0;
                continue;
            }
            half = SQRT(half);
            right = x + half;
            if (right < 0)
            {
                *out++ = 0;
                continue;
            }
            if (right > 240)
            {
                right = 240;
            }
            half = x - half; /* the left edge */
            if (half > 239)
            {
                *out++ = 0;
                continue;
            }
            if (half < 0)
            {
                *out++ = right | (right << 16);
            }
            else
            {
                span = (half << 8) | right;
                *out++ = span | (span << 16);
            }
        }
    }
}

/* Scales the polygon. Its points are turned round when it is mirrored, so that they stay clockwise. */
void light_shape_scale(s32 scaleX, s32 scaleY, s32 scaleZ)
{
    struct Vec3 *points;
    struct Vec3 swap;
    s32 count;
    s32 reverseOrder;
    s32 i;

    if (gWorld->savedIrq != NULL)
    {
        points = gWorkBuf->points;
        count = gWorld->pointCount;
        reverseOrder = scaleX * scaleZ;
        for (i = 0; i < count; i++)
        {
            points[i].x = (points[i].x * scaleX) / 256;
            points[i].y = (points[i].y * scaleY) / 256;
            points[i].z = (points[i].z * scaleZ) / 256;
        }
        if (reverseOrder < 0)
        {
            for (i = 0, count--; i < count; i++, count--)
            {
                swap = points[i];
                points[i] = points[count];
                points[count] = swap;
            }
        }
    }
}

/* Turns the polygon by an angle of 0x100 to a full turn. The points stay clockwise as in
 * light_shape_scale. */
void light_shape_rotate_x(s32 angle)
{
    struct Vec3 *points;
    struct Vec3 swap;
    s32 cosine;
    s32 sine;
    s32 y;
    s32 z;
    s32 count;
    s32 i;

    if (gWorld->savedIrq != NULL)
    {
        points = gWorkBuf->points;
        count = gWorld->pointCount;
        cosine = gCosineTable[angle & 0xFF] / 64;
        sine = gSineTable[angle & 0xFF] / 64;
        for (i = 0; i < count; i++)
        {
            y = points[i].y;
            z = points[i].z;
            points[i].y = (y * cosine - z * sine) / 256;
            points[i].z = (z * cosine + y * sine) / 256;
        }
        if (cosine < 0)
        {
            for (i = 0, count--; i < count; i++, count--)
            {
                swap = points[i];
                points[i] = points[count];
                points[count] = swap;
            }
        }
    }
}

/* The same around the y axis, but the points keep their order. */
void light_shape_rotate_y(s32 angle)
{
    struct Vec3 *points;
    s32 cosine;
    s32 sine;
    s32 x;
    s32 z;
    s32 count;
    s32 i;

    if (gWorld->savedIrq != NULL)
    {
        points = gWorkBuf->points;
        count = gWorld->pointCount;
        cosine = gCosineTable[angle & 0xFF] / 64;
        sine = gSineTable[angle & 0xFF] / 64;
        for (i = 0; i < count; i++)
        {
            z = points[i].z;
            x = points[i].x;
            points[i].z = (z * cosine - x * sine) / 256;
            points[i].x = (x * cosine + z * sine) / 256;
        }
    }
}

/* The same around the z axis. */
void light_shape_rotate_z(s32 angle)
{
    struct Vec3 *points;
    struct Vec3 swap;
    s32 cosine;
    s32 sine;
    s32 x;
    s32 y;
    s32 count;
    s32 i;

    if (gWorld->savedIrq != NULL)
    {
        points = gWorkBuf->points;
        count = gWorld->pointCount;
        cosine = gCosineTable[angle & 0xFF] / 64;
        sine = gSineTable[angle & 0xFF] / 64;
        for (i = 0; i < count; i++)
        {
            x = points[i].x;
            y = points[i].y;
            points[i].x = (x * cosine - y * sine) / 256;
            points[i].y = (y * cosine + x * sine) / 256;
        }
        if (cosine < 0)
        {
            for (i = 0, count--; i < count; i++, count--)
            {
                swap = points[i];
                points[i] = points[count];
                points[count] = swap;
            }
        }
    }
}

/* Draws the edges of the polygon around (x, y, z) into the line table, each as the left or right end of
 * its lines. */
void light_shape_draw_polygon(s32 x, s32 y, s32 z)
{
    u8 *rows;
    struct Vec3 *pts;
    struct Vec3 *p;
    struct Vec3 cur;
    u32 n;
    s32 prevX;
    s32 prevY;
    s32 x0;
    s32 y0;
    s32 x1;
    s32 y1;
    u8 *out;
    s32 dx;
    s32 dy;
    s32 step;
    s32 err;
    u8 v;
    u32 old;
    u8 left;

    if (gWorld->savedIrq == NULL)
        return;
    gWorld->displayFlags.bits.lineBuffer ^= 1;
    rows = (u8 *)gWorkBuf->lines.windows[gWorld->displayFlags.bits.lineBuffer];
    pts = gWorkBuf->points;
    n = gWorld->pointCount;
    MEM_FILL(-1, rows, 0x280);
    p = pts + n - 1;
    cur.x = p->x / 0x100 + x;
    cur.y = p->y / 0x100 + y;
    cur.z = p->z / 0x100 + z;
    battle_map_world_to_screen(gWorld->battleMap, &cur.x, &cur.y, &cur.z, 0);
    while (n-- != 0)
    {
        p = pts++;
        prevX = cur.x;
        prevY = cur.y;
        cur.x = p->x / 0x100 + x;
        cur.y = p->y / 0x100 + y;
        cur.z = p->z / 0x100 + z;
        battle_map_world_to_screen(gWorld->battleMap, &cur.x, &cur.y, &cur.z, 0);
        if (prevY < cur.y)
        {
            x0 = prevX;
            y0 = prevY;
            x1 = cur.x;
            y1 = cur.y;
            out = rows;
        }
        else
        {
            x0 = cur.x;
            y0 = cur.y;
            x1 = prevX;
            y1 = prevY;
            out = rows + 1;
        }
        if (y1 > 0 && y0 < 0xA0)
        {
            dx = x1 - x0;
            y1++;
            dy = y1 - y0;
            if (dx < 0)
            {
                step = -1;
                dx = -dx;
            }
            else
            {
                step = 1;
            }
            if (y0 < 0)
            {
                for (err = dx * y0; err < 0; err += dy)
                    x0 += step;
                y0 = 0;
            }
            else
            {
                err = 0;
                out += y0 * 4;
            }
            if (y1 > 0xA0)
                y1 = 0xA0;
            y1 -= y0;
            while (--y1 != 0)
            {
                err -= dx;
                while (err < 0)
                {
                    x0 += step;
                    err += dy;
                }
                if (x0 < 0)
                    v = 0;
                else if (x0 < 0xF0)
                    v = x0;
                else
                    v = 0xF0;
                old = out[0];
                left = old;
                if (left == 0xFF)
                    out[0] = v;
                else if (left < v)
                    out[2] = v;
                else
                {
                    out[2] = old;
                    out[0] = v;
                }
                out += 4;
            }
        }
    }
}

/* The path holds the offset (x, y) and the frames until the next one; below 0 puts the map back. */
void fx_move_map_step(struct EffectTask *task)
{
    while (task->timer == 0)
    {
        s16 *path = task->script;

        battle_map_move_camera(gWorld->battleMap, path[0] - task->x, path[1] - task->y);
        task->x = path[0];
        task->y = path[1];
        task->timer = path[2];
        task->script = path + 3;
    }
    if (task->timer < 0)
    {
        battle_map_move_camera(gWorld->battleMap, -task->x, -task->y);
        gWorld->flags.bits.mapMoves = 0;
        task->fn = NULL;
    }
    else
    {
        task->timer--;
    }
}

/* Shows a picture of the archive on BG2: the entry is its tiles, the next one its map, then its palettes
 * and those for the Game Boy Player. The colours it replaces are saved. */
void fx_picture_show(u32 index)
{
    s32 palSize;

    gWorld->effectState.picture = index;
    queue_tile_upload(2, picture_entry(gPictureOffsets[index]), (void *)0x06004000, -1, NULL, 0);
    palSize = picture_palette_size(index);
    MEM_COPY(BG_PALETTE(8), gWorkBuf->savedPalettes[24], palSize);
    MEM_COPY(picture_palette(index + 2), BG_PALETTE(8), palSize);
    /* one dirty bit per 32-byte palette bank, from bank 8 up */
    gSys.bgPalDirty |= (0xFF00 >> (8 - palSize / 0x20)) & 0xFF00;
    vblank_task_add(fx_picture_load_map, NULL);
}

/* Takes the picture away and brings the colours back. */
void fx_picture_remove(void)
{
    s32 palSize;
    u16 *bgPal;
    struct TaskNode *scroll;

    palSize = picture_palette_size(gWorld->effectState.picture);
    bgPal = BG_PALETTE(8);
    MEM_COPY(gWorkBuf->savedPalettes[24], bgPal, palSize);
    /* one dirty bit per 32-byte palette bank, from bank 8 up */
    gSys.bgPalDirty |= (0xFF00 >> (8 - palSize / 0x20)) & 0xFF00;
    scroll = gWorld->scrollBlock;
    if (scroll != NULL)
    {
        scroll->fn = NULL;
        gWorld->scrollBlock = NULL;
        REG_BUF_BG2HOFS = 0;
        REG_BUF_BG2VOFS = 0;
    }
    dma_fill_or_queue(0, (void *)0x0600F000, 0x800, 0x20, 0);
}

/* Turns the pair (*a, *b) by angle (0-255) in its plane. The table values are used at 1/64, so the
 * result is 64 times as large. */
static inline void rotate_pair_x64(s32 *a, s32 *b, s32 angle)
{
    s32 a0 = *a;

    *a = a0 * (gCosineTable[angle & 0xFF] / 64) - *b * (gSineTable[angle & 0xFF] / 64);
    *b = *b * (gCosineTable[angle & 0xFF] / 64) + a0 * (gSineTable[angle & 0xFF] / 64);
}

/* Not used: the affine matrix of a square turned in space. Its angles and scales are never set. */
void build_corner_affine_inverse(void)
{
    s32 spin;
    s32 turn;
    s32 yaw;
    s32 scaleX;
    s32 scaleY;
    s32 tilt;
    s32 ox, ux, vx;
    s32 oy, uy, vy;
    s32 oz, uz, vz;

    ox = -0x800;
    oy = -0x800;
    oz = 0;
    ux = 0x800;
    uy = 0;
    uz = 0;
    vx = 0;
    vy = 0x800;
    vz = 0;

    rotate_pair_x64(&ox, &oy, spin);
    rotate_pair_x64(&ux, &uy, spin);
    rotate_pair_x64(&vx, &vy, spin);

    rotate_pair_x64(&oy, &oz, tilt);
    rotate_pair_x64(&uy, &uz, tilt);
    rotate_pair_x64(&vy, &vz, tilt);

    turn -= spin;
    rotate_pair_x64(&ox, &oy, turn);
    rotate_pair_x64(&ux, &uy, turn);
    rotate_pair_x64(&vx, &vy, turn);

    rotate_pair_x64(&oz, &ox, yaw);
    rotate_pair_x64(&uz, &ux, yaw);
    rotate_pair_x64(&vz, &vx, yaw);

    {
        s32 a, b, c, d, det;
        s32 pa, pb, pc, pd;
        u32 slot;
        struct OamAffineParams *affine;

        a = (ux - ox) * scaleX / 256;
        b = (uy - ox) * scaleY / 256;
        c = (vx - ox) * scaleX / 256;
        d = (vy - ox) * scaleY / 256;
        det = (a * d - b * c) / 256;
        pa = DIV(d << 12, det);
        if (pa > 0x7FFF)
            return;
        if (pa < -0x7FFF)
            return;
        pb = DIV(-c << 12, det);
        if (pb > 0x7FFF)
            return;
        if (pb < -0x7FFF)
            return;
        pc = DIV(-b << 12, det);
        if (pc > 0x7FFF)
            return;
        if (pc < -0x7FFF)
            return;
        pd = DIV(a << 12, det);
        if (pd > 0x7FFF)
            return;
        if (pd < -0x7FFF)
            return;
        slot = gWorld->affine.bits.affineNext--;
        affine = OAM_AFFINE(slot);
        affine->pa = pa;
        affine->pb = pb;
        affine->pc = pc;
        affine->pd = pd;
    }
}

/* The same for the tiles of a sprite. */
void sprite_copy_tile_strip(struct Sprite *obj, struct TileStrip *rec)
{
    u8 *dst;
    s32 size;
    s32 srcOfs;
    s32 dstOfs;

    if (obj == NULL)
    {
        return;
    }
    dst = obj->tiles;
    if (dst == NULL)
    {
        return;
    }
    size = rec->count << 5;
    srcOfs = rec->first << 5;
    dstOfs = rec->second << 5;
    if (srcOfs < 0)
    {
        MEM_FILL(0, dst + dstOfs, size);
    }
    else
    {
        MEM_COPY(dst + srcOfs, dst + dstOfs, size);
    }
}

/* Moves some of the picture's tiles, to animate it; clears them when `first` is below 0. */
void fx_picture_copy_tiles(struct TaskNode *task)
{
    struct TileStrip *rec = task->obj;
    s32 count;
    s32 first;
    s32 second;

    count = rec->count << 5;
    first = rec->first << 5;
    second = rec->second << 5;
    if (first < 0)
    {
        MEM_FILL(0, (u8 *)(second + 0x06004000), count);
    }
    else
    {
        MEM_COPY((u8 *)(first + 0x06004000), (u8 *)(second + 0x06004000), count);
    }
    task->fn = NULL;
}

/* Lets the picture scroll by (x, y) a frame, in 8.8 fixed point. */
void fx_picture_scroll(s32 x, s32 y)
{
    struct TaskNode *block = gWorld->scrollBlock;
    if (block == NULL)
    {
        block = blocking_task_add(fx_picture_scroll_step);
    }
    block->x = x;
    block->y = y;
    block->timer = REG_BUF_BG2HOFS << 8;
    block->step = REG_BUF_BG2VOFS << 8;
    gWorld->scrollBlock = block;
}

void fx_picture_load_map(struct TaskNode *task)
{
    s32 i;
    u32 tile = gWorld->effectState.picture;
    u32 *src = picture_entry(gPictureOffsets[tile + 1]);
    u32 *dst = (u32 *)0x0600F000;

    for (i = 0; i < 0x200; i++)
        dst[i] = src[i] + 0x80008000;
    task->fn = NULL;
}

/* IRQ callback slot the special mode uses (set_irq_callback). */
#define IRQ_SLOT_SPECIAL_MODE 2

/* Shakes or moves the battle map along a path, unless another effect does it already. */
void fx_move_map_start(struct EffectTask *task)
{
    s16 *path;

    if (gWorld->flags.bits.mapMoves)
    {
        task->fn = NULL;
    }
    else
    {
        gWorld->flags.bits.mapMoves = 1;
        path = task->script;
        task->x = 0;
        task->y = 0;
        task->timer = *path++;
        task->script = path;
        task->fn = fx_move_map_step;
    }
}

void light_shape_move(s32 dx, s32 dy, s32 dz)
{
    struct Vec3 *points;
    s32 count;
    s32 i;

    if (gWorld->savedIrq != NULL)
    {
        points = gWorkBuf->points;
        count = gWorld->pointCount;
        for (i = 0; i < count; i++)
        {
            points[i].x += dx << 8;
            points[i].y += dy << 8;
            points[i].z += dz << 8;
        }
    }
}

/* The polygon: a count, then x, y and z of each point in pixels. */
void light_shape_load_points(s16 *stream)
{
    struct Vec3 *points;
    s32 count;
    s32 i;

    if (gWorld->savedIrq != NULL)
    {
        points = gWorkBuf->points;
        count = *stream++;
        gWorld->pointCount = count;
        for (i = 0; i < count; i++)
        {
            points[i].x = *stream++ << 8;
            points[i].y = *stream++ << 8;
            points[i].z = *stream++ << 8;
        }
    }
}

/* Clears the map of BG2 before the first frame of the light. */
void light_shape_first_vblank(void)
{
    gWorld->savedIrq();
    REG_WIN0H = 0;
    REG_WIN1H = 0;
    MEM_FILL(0xE1FFE1FF, (u8 *)0x0600F000, 0x500);
    set_irq_callback(IRQ_SLOT_SPECIAL_MODE, light_shape_vblank);
}

/* Links of a chain, all at (x, y, z); the first one is fixed. */
struct ChainLink *chain_create(s32 count, s32 x, s32 y, s32 z)
{
    struct ChainLink *links;
    s32 i;

    links = heap_alloc_block(1, count * sizeof(struct ChainLink), gTagYbtb);
    for (i = 0; i < count; i++)
    {
        links[i].x = x;
        links[i].y = y;
        links[i].z = z;
        links[i].len = 0x900;
        links[i].moves = 1;
    }
    links->moves = 0;
    return links;
}

s32 particle_orbit_init(struct SpriteNode *node, s16 *params, struct EffectTask *task)
{
    node->vx = 0x190;
    node->vy = -task->timer;
    node->life = 0x1F4;
    return 1;
}

/* Speed up, turn speed and life are 1 to 2 times those in params. */
s32 particle_spiral_init(struct SpriteNode *node, s16 *params)
{
    u32 rnd;

    node->y = 0;
    rnd = mt19937_next();
    node->life = (((rnd & 0xFF) + 0x100) * params[0]) >> 8;
    rnd >>= 8;
    node->vy = (((rnd & 0xFF) + 0x100) * params[1]) >> 8;
    rnd >>= 8;
    node->turn = (((rnd & 0xFF) + 0x100) * params[2]) >> 8;
    node->vx = 0;
    rnd >>= 8;
    node->vz = rnd;
    return (rnd & 1) + 1;
}

/* Falls and bounces to 3/4 of the height until it is slower than params[3]. */
void particle_fountain_step(struct SpriteNode *node, s16 *params)
{
    node->x += node->vx;
    node->y += node->vy;
    node->z += node->vz;
    node->vy += params[2];
    if (node->y >= 0)
    {
        if (node->vy < params[3])
        {
            node->life = 0;
        }
        else
        {
            node->vy = params[3] + (-node->vy * 3) / 4;
            node->y = 0;
        }
    }
}

void particle_starfield_step(struct SpriteNode *node, s16 *params)
{
    node->z += node->vz;
    if (node->vz < 0)
    {
        if (node->z < -32768)
            node->life = 0;
    }
    else if ((params[3] << 8) < node->z)
    {
        node->life = 0;
    }
}

/* Moves and resizes the actor's sprite by a key of the offset track and one of the size track (0: none). */
void actor_apply_keyframes(struct Actor *obj, u32 offsetTrack, u32 sizeTrack)
{
    struct Sprite *sprite = obj->sprite;

    if (sprite == NULL)
    {
        return;
    }
    if (offsetTrack != 0)
    {
        const s16 *offset = &gFxKeyframes[offsetTrack];
        if (sprite->oam.bits.flipX)
        {
            sprite->x -= offset[0];
        }
        else
        {
            sprite->x += offset[0];
        }
        sprite->y += offset[1];
    }
    if (sizeTrack != 0)
    {
        const s16 *size = &gFxKeyframes[sizeTrack];
        sprite->scaleX = size[0];
        sprite->scaleY = size[1];
    }
}

/* A sprite (id, animation) that is gone when its animation is over. */
void fx_sprite_start(struct EffectTask *task)
{
    struct Sprite *sprite = sprite_create(task->script[0], task->script[1], 2, 1);

    sprite_show(sprite);
    task->u.sprite = sprite;
    task->fn = fx_sprite_step;
    fx_sprite_step(task);
}

void fx_spawn_list_start(struct EffectTask *task)
{
    task->timer = *task->script++;
    task->fn = fx_spawn_list_step;
    task->fn(task);
}

void fx_sequence_start(struct EffectTask *task)
{
    task->timer = *task->script++;
    task->fn = fx_sequence_step;
    task->fn(task);
}

void fx_script_start(struct EffectTask *task)
{
    task->timer = *task->script++;
    task->fn = fx_script_step;
    task->fn(task);
}

/* The action that an effect gave the actor is over: goes back to the sprite and action before it. */
void actor_end_fx_action(struct Sprite *sprite, struct ActorPart *part)
{
    u32 image = part->body.returnSprite;
    u32 action = part->body.returnAction;
    part->body.returnSprite = 0;
    part->body.returnAction = 0;
    sprite->callback = NULL;
    sprite->callbackArg = 0;
    if (image != 0 && part->body.mode.bits.hold != 0)
    {
        sprite_set_action(&part->body, action, image, 0);
        part->body.mode.bits.hold = 0;
    }
}

/* Lights the screen again when the time is up. */
void fx_dim_countdown(struct TaskNode *task)
{
    if (task->timer > 0)
    {
        task->timer--;
    }
    else
    {
        battle_fade_hold();
        task->fn = NULL;
    }
}

/* Reads word `index` of the effect scripts; returns the address of the next one. */
u32 fx_script_word(s32 *value, u32 index)
{
    const u8 *table = (const u8 *)gEffectScriptTable;
    u32 offset = index << 1;
    *value = *(s16 *)(table + offset);
    table += 2;
    return offset + (u32)table;
}

void fx_picture_scroll_step(struct TaskNode *task)
{
    task->timer += task->x;
    task->step += task->y;
    REG_BUF_BG2HOFS = task->timer / 0x100;
    REG_BUF_BG2VOFS = task->step / 0x100;
}

void light_shape_vblank(u32 arg0, u32 arg1, u32 arg2, u32 arg3)
{
    gWorld->savedIrq();
    DmaStop(0);
    DmaSet(0, gWorkBuf->lines.windows[gWorld->displayFlags.bits.lineBuffer], REG_ADDR_WIN0H,
           DMA_EACH_HBLANK(DMA_32BIT | DMA_DEST_RELOAD, 1));
    *(vu32 *)REG_ADDR_WIN0H = *gWorkBuf->lines.windows[gWorld->displayFlags.bits.lineBuffer];
}

void fx_sprite_step(struct EffectTask *task)
{
    struct Sprite *sprite = task->u.sprite;

    if (!sprite->flags.bits.animDone)
    {
        sprite_place_at((u16 *)sprite, task->x, task->y, task->z, 0);
    }
    else
    {
        hidden_sprite_release(sprite);
        task->fn = NULL;
    }
}

/* Starts effects one after the other at the same place: pairs of an effect and the frames until the next
 * one. */
void fx_sequence_step(struct EffectTask *task)
{
    while (task->timer == 0)
    {
        s16 *cmd = task->script;

        effect_spawn_at((u16)cmd[0], task->x, task->y, task->z, task->u.owner);
        task->timer = cmd[1];
        task->script = cmd + 2;
    }
    if (task->timer < 0)
    {
        task->fn = NULL;
    }
    else
    {
        task->timer--;
    }
}

/* Rotates the pair (*pa, *pb) by the angle's high byte (gCosineTable/gSineTable at 1/64, 8.8 result). */
static inline void spin_rotate(s32 *pa, s32 *pb, s32 angle)
{
    u8 a = angle / 256;

    if (a != 0)
    {
        s32 a0 = *pa;

        *pa = (a0 * (gCosineTable[a] / 64) - (gSineTable[a] / 64) * *pb) / 256;
        *pb = (*pb * (gCosineTable[a] / 64) + (gSineTable[a] / 64) * a0) / 256;
    }
}

/* Adds v to the list of distinct vertices (*count of them so far) unless it is in it already. */
static inline void model_add_vertex(const struct Vec3 **verts, const struct Vec3 *v, s32 *count)
{
    s32 i;

    for (i = 0;; i++)
    {
        if (i == *count)
        {
            verts[*count] = v;
            (*count)++;
            return;
        }
        if (verts[i] == v)
            return;
    }
}

/* Builds a model from triangles, each with a colour. The vertices they share are kept once. */
struct ViewModel *view_model_build(struct ViewModel *model, struct ModelFace *tris, s32 count, u32 tile,
                                   u32 palette, u32 affine)
{
    const struct Vec3 *verts[32];
    s32 n;
    s32 i;
    s32 j;

    n = 0;
    for (i = 0; i < count; i++)
    {
        model_add_vertex(verts, tris[i].v[0], &n);
        model_add_vertex(verts, tris[i].v[1], &n);
        model_add_vertex(verts, tris[i].v[2], &n);
    }
    model->vertices = heap_alloc_block(1, n << 4, gTagObj3A);
    model->faces = heap_alloc_block(1, count << 4, gTagObj3A);
    model->faceCount = count;
    model->vertexCount = n;
    model->tile = tile;
    model->palette = palette;
    model->affine = affine;
    model->angleX = 0;
    model->angleY = 0;
    model->angleZ = 0;
    model->scale = 0x100;
    model->scaleZ = 0x100;
    model->x = 0x7800;
    model->y = 0x5000;
    model->z = 0;
    model->lightX = 0;
    model->lightY = 0xA000;
    model->lightZ = 0xA000;
    model->shadeLit = 0x10;
    model->shadeDark = -0x10;
    for (j = 0; j < n; j++)
        model->vertices[j].src = verts[j];
    for (j = 0; j < count; j++)
    {
        model->faces[j].v[0] = &model->vertices[model_find_vertex(verts, tris[j].v[0])].pos;
        model->faces[j].v[1] = &model->vertices[model_find_vertex(verts, tris[j].v[1])].pos;
        model->faces[j].v[2] = &model->vertices[model_find_vertex(verts, tris[j].v[2])].pos;
        model->faces[j].tile = tris->tile;
    }
    return model;
}

/* Draws the faces that look at the viewer, each as an affine sprite of a triangle in its own colour,
 * shaded by the light. *slotCounter counts the colours and matrices used so far. */
void view_model_draw(struct ViewModel *model, u32 *slotCounter)
{
    struct OamNode *oam;
    s32 i;
    struct ModelVertex *entry;
    u32 slot;
    s32 affIndex;
    s32 tileAttr;
    struct ModelFace *face;
    const struct Vec3 *v0;
    const struct Vec3 *v1;
    const struct Vec3 *v2;
    s32 v1x;
    s32 v1y;
    s32 v2x;
    s32 v2y;
    s32 e1x;
    s32 e1y;
    s32 e2x;
    s32 e2y;
    s32 det;
    s32 invA;
    s32 invB;
    s32 invC;
    s32 invD;
    s32 z1;
    s32 z2;
    s32 nx;
    s32 ny;
    s32 nz;
    s32 lx;
    s32 ly;
    s32 lz;
    s32 len;
    s32 dot;
    s32 light;
    u32 color;
    u32 rb;
    s32 f;
    u32 addRB;
    u32 addG;
    u16 *paletteBuf;
    s32 pos[3];
    struct OamAffineParams *affine;

    paletteBuf = OBJ_PALETTE(0);
    oam = gModelCtx->oamCur;
    for (i = 0; i < model->vertexCount; i++)
    {
        entry = &model->vertices[i];
        entry->pos.x = entry->src->x;
        entry->pos.y = entry->src->y;
        entry->pos.z = entry->src->z;
        spin_rotate(&entry->pos.y, &entry->pos.z, model->angleX);
        spin_rotate(&entry->pos.z, &entry->pos.x, model->angleY);
        spin_rotate(&entry->pos.x, &entry->pos.y, model->angleZ);
        entry->pos.x = entry->pos.x * model->scale / 0x100;
        entry->pos.y = entry->pos.y * model->scale / 0x100;
        entry->pos.z = entry->pos.z * model->scaleZ / 0x100;
    }

    slot = *slotCounter;
    affIndex = slot + model->affine;
    tileAttr = slot * 16 + model->tile + (model->palette << 12) + 0x800;
    for (i = 0; i < model->faceCount; i++)
    {
        face = &model->faces[i];
        v0 = face->v[0];
        v1 = face->v[1];
        v2 = face->v[2];
        pos[0] = v0->x;
        pos[1] = -v0->z;
        pos[2] = v0->y;
        v1x = v1->x;
        v1y = -v1->z;
        v2x = v2->x;
        v2y = -v2->z;
        e1x = v1x - pos[0];
        e1y = v1y - pos[1];
        e2x = v2x - pos[0];
        e2y = v2y - pos[1];
        det = (e2y * e1x - e1y * e2x) / 0x100;
        if (det <= 0)
            continue;
        pos[0] = (v1x + v2x) / 0x200 - 0x10;
        pos[1] = (v1y + v2y) / 0x200 - 0x10;
        pos[0] += model->x / 0x100;
        pos[1] += model->y / 0x100;
        pos[2] = model->z / 0x100;
        world_to_screen(&pos[0], &pos[1], &pos[2], 0);
        if (pos[0] < -0x20 || pos[1] < -0x20 || pos[0] > 0x110 || pos[1] > 0xC0)
            continue;
        invA = DIV(e2y << 13, det);
        if (invA > 0x7FFF)
            continue;
        if (invA < -0x7FFF)
            continue;
        invB = DIV((-e2x) << 13, det);
        if (invB > 0x7FFF)
            continue;
        if (invB < -0x7FFF)
            continue;
        invC = DIV((-e1y) << 13, det);
        if (invC > 0x7FFF)
            continue;
        if (invC < -0x7FFF)
            continue;
        invD = DIV(e1x << 13, det);
        if (invD > 0x7FFF)
            continue;
        if (invD < -0x7FFF)
            continue;
        affine = OAM_AFFINE(affIndex);

        affine->pa = invA;
        affine->pb = invB;
        affine->pc = invC;
        affine->pd = invD;

        e1x = v1->x - v0->x;
        e2x = v2->x - v0->x;
        e1y = v1->y - v0->y;
        e2y = v2->y - v0->y;
        z1 = v1->z + v0->z;
        z2 = v2->z + v0->z;
        nx = (e1y * z2 - e2y * z1) / 0x8000;
        ny = (z1 * e2x - z2 * e1x) / 0x8000;
        nz = (e1x * e2y - e2x * e1y) / 0x8000;
        lx = (0x7800 - model->lightX) / 0x80;
        ly = (0x5000 - model->lightY) / 0x80;
        lz = (-model->lightZ) / 0x80;
        len = (nx * nx + ny * ny + nz * nz) / 0x100;
        len *= (lx * lx + ly * ly + lz * lz) / 0x100;
        dot = nx * lx + ny * ly + nz * lz;
        light = DIV(dot, SQRT(len));
        light = ((light + 0x100) * (model->shadeLit - model->shadeDark)) / 0x200 + model->shadeDark;
        color = face->tile;
        if (light != 0)
        {
            if (light < 0)
            {
                f = light + 0x20;
                addRB = 0;
                addG = 0;
            }
            else
            {
                f = 0x20 - light;
                addRB = (light << 5) | (light << 15);
                addG = light << 10;
            }
            rb = color & 0x7C1F;
            color &= 0x3E0;
            color = (((rb * f + addRB) >> 5) & 0x7C1F) | (((color * f + addG) >> 5) & 0x3E0);
        }
        paletteBuf[model->palette * 16 + ++slot] = color;
        oam->attr0 = (pos[1] & 0xFF) | 0x100;
        oam->attr1 = (pos[0] & 0x1FF) | 0x8000 | (affIndex << 9);
        affIndex++;
        oam->attr2 = tileAttr;
        tileAttr += 0x10;
        oam->key = (pos[2] << 14) | 0x80000000;
        oam->attr3 = 0;
        oam = oam->next;
    }
    *slotCounter = slot;
    gSys.objPalDirty |= 1 << model->palette;
    gModelCtx->oamCur = oam;
}

/* flags bit 0: frees the model itself too. */
void view_model_free(struct ViewModel *model, u32 flags)
{
    heap_free(model->vertices);
    heap_free(model->faces);
    if (flags & 1)
    {
        heap_delete(model);
    }
}

/* Builds a model from triangles, each with a tile. The vertices they share are kept once. */
struct SpinModel *spin_model_build(struct SpinModel *model, struct ModelFace *tris, s32 count, u32 palette,
                                   u32 affine)
{
    const struct Vec3 *vertList[32];
    s32 vertCount;
    s32 i;
    s32 j;

    vertCount = 0;
    for (i = 0; i < count; i++)
    {
        model_add_vertex(vertList, tris[i].v[0], &vertCount);
        model_add_vertex(vertList, tris[i].v[1], &vertCount);
        model_add_vertex(vertList, tris[i].v[2], &vertCount);
    }
    model->vertices = heap_alloc_block(1, vertCount << 4, gTagObj3B);
    model->faces = heap_alloc_block(1, count << 4, gTagObj3B);
    model->faceCount = count;
    model->vertexCount = vertCount;
    model->palette = palette;
    model->affine = affine;
    model->angleX = 0;
    model->angleY = 0;
    model->angleZ = 0;
    model->scale = 0x100;
    model->scaleZ = 0x100;
    model->x = 0x7800;
    model->y = 0x5000;
    model->z = 0;
    for (j = 0; j < vertCount; j++)
        model->vertices[j].src = vertList[j];
    for (j = 0; j < count; j++)
    {
        model->faces[j].v[0] = &model->vertices[model_find_vertex(vertList, tris[j].v[0])].pos;
        model->faces[j].v[1] = &model->vertices[model_find_vertex(vertList, tris[j].v[1])].pos;
        model->faces[j].v[2] = &model->vertices[model_find_vertex(vertList, tris[j].v[2])].pos;
        model->faces[j].tile = tris[j].tile;
    }
    return model;
}

/* Draws the faces that look at the viewer, each as an affine sprite. */
void spin_model_draw(struct SpinModel *model, u32 *matrixCount)
{
    struct OamNode *oam;
    s32 i;
    u32 base;
    s32 rotIndex;
    s32 attr2;
    struct ModelFace *face;
    s32 a1;
    s32 b1;
    s32 a2;
    s32 b2;
    s32 det;
    struct ModelVertex *vertex;
    const struct Vec3 *p0;
    const struct Vec3 *p1;
    const struct Vec3 *p2;
    s32 x1;
    s32 y1;
    s32 x2;
    s32 y2;
    s32 pa;
    s32 pb;
    s32 pc;
    s32 pd;
    vu16 *cell;
    s32 pos[3];

    oam = gModelCtx->oamCur;
    for (i = 0; i < model->vertexCount; i++)
    {
        vertex = &model->vertices[i];
        vertex->pos.x = vertex->src->x;
        vertex->pos.y = vertex->src->y;
        vertex->pos.z = vertex->src->z;
        spin_rotate(&vertex->pos.z, &vertex->pos.x, model->angleY);
        spin_rotate(&vertex->pos.y, &vertex->pos.z, model->angleX);
        spin_rotate(&vertex->pos.x, &vertex->pos.y, model->angleZ);
        vertex->pos.x = vertex->pos.x * model->scale / 0x100;
        vertex->pos.y = vertex->pos.y * model->scale / 0x100;
        vertex->pos.z = vertex->pos.z * model->scaleZ / 0x100;
    }

    base = *matrixCount;
    rotIndex = base + model->affine;
    attr2 = (model->palette << 12) + 0x800;
    for (i = 0; i < model->faceCount; i++)
    {
        face = &model->faces[i];
        p0 = face->v[0];
        p1 = face->v[1];
        p2 = face->v[2];
        pos[0] = p0->x;
        pos[1] = -p0->y;
        pos[2] = p0->z;
        x1 = p1->x;
        y1 = -p1->y;
        x2 = p2->x;
        y2 = -p2->y;
        a1 = (((x1 - pos[0]) * 31) << 3) / 0x100;
        b1 = (((y1 - pos[1]) * 31) << 3) / 0x100;
        a2 = (((x2 - pos[0]) * 31) << 3) / 0x100;
        b2 = (((y2 - pos[1]) * 31) << 3) / 0x100;
        det = (b2 * a1 - b1 * a2) / 0x100;
        if (det <= 0)
            continue;
        pos[0] = ((x1 + x2 + 0x100) / 0x200) - 0x10;
        pos[1] = ((y1 + y2 + 0x100) / 0x200) - 0x10;
        pos[0] += (model->x + 0x80) / 0x100;
        pos[1] += (model->y + 0x80) / 0x100;
        pos[2] = (model->z + 0x80) / 0x100;
        world_to_screen(&pos[0], &pos[1], &pos[2], 0);
        if (pos[0] < -0x10 || pos[1] < -0x10 || pos[0] > 0x100 || pos[1] > 0xB0)
            continue;
        pa = DIV(b2 << 12, det);
        if (pa > 0x7FFF)
            continue;
        if (pa < -0x7FFF)
            continue;
        pb = DIV((-a2) << 12, det);
        if (pb > 0x7FFF)
            continue;
        if (pb < -0x7FFF)
            continue;
        pc = DIV((-b1) << 12, det);
        if (pc > 0x7FFF)
            continue;
        if (pc < -0x7FFF)
            continue;
        pd = DIV(a1 << 12, det);
        if (pd > 0x7FFF)
            continue;
        if (pd < -0x7FFF)
            continue;
        cell = (vu16 *)OAM_AFFINE(rotIndex);
        cell[3];
        cell[3] = pa;
        cell[7];
        cell[7] = pb;
        cell[11];
        cell[11] = pc;
        cell[15];
        cell[15] = pd;
        oam->attr0 = (pos[1] & 0xFF) | 0x300;
        oam->attr1 = (pos[0] & 0x1FF) | 0x4000;
        oam->attr1 |= rotIndex << 9;
        rotIndex++;
        oam->attr2 = attr2 | face->tile;
        oam->key = (pos[2] << 14) | 0x80000000;
        oam->attr3 = 0;
        oam = oam->next;
    }
    *matrixCount = base;
    gSys.objPalDirty |= 1 << model->palette;
    gModelCtx->oamCur = oam;
}

/* flags bit 0: frees the model itself too. */
void spin_model_free(struct SpinModel *model, u32 flags)
{
    heap_free(model->vertices);
    heap_free(model->faces);
    if (flags & 1)
    {
        heap_delete(model);
    }
}

/* Turns the squares of the grid one diagonal after the other. The squares of a diagonal share a matrix. */
void cell_grid_step(struct CellGrid *obj)
{
    s32 frame = obj->frame;
    s32 tile = obj->tile;
    u32 palette = obj->palette;
    s32 cols = obj->cols;
    s32 rows = obj->rows;
    s32 speed = obj->speed;
    s32 stagger = obj->stagger;
    s32 cellW = (cols + 0xEF) / cols;
    s32 cellH = (rows + 0x9F) / rows;
    s32 visible = 0;
    s32 k;

    if (speed != 0)
        obj->frame = frame + 1;
    for (k = 0x21 - (cols + rows); k <= 0x1F; k++)
    {
        s32 angle = frame * speed + k * stagger - stagger * 0x20;

        if (angle <= 0)
        {
            struct OamAffineParams *affine = OAM_AFFINE(k);

            affine->pa = DIV(0x2000, cellW);
            affine->pb = 0;
            affine->pc = 0;
            affine->pd = DIV(0x2000, cellH);
            visible |= 1 << k;
        }
        else if (angle <= 0x3F)
        {
            struct OamAffineParams *affine;
            s32 t = gCosineTable[angle & 0xFF] / 0x40;
            s32 a = cellW * (t + 0x100) / 2;
            s32 c = (t - 0x100) * cellH / 2;
            s32 b = cellW * (t - 0x100) / 2;
            s32 d = (t + 0x100) * cellH / 2;

            t = (a * d - c * b) / 0x100; /* the determinant */

            d = DIV((d * 31) << 8, t);
            b = DIV((b * -31) << 8, t);
            c = DIV((c * -31) << 8, t);
            a = DIV((a * 31) << 8, t);
            affine = OAM_AFFINE(k);
            affine->pa = d;
            affine->pb = b;
            affine->pc = c;
            affine->pd = a;
            visible |= 1 << k;
        }
    }
    if (visible == 0)
    {
        if (obj != NULL)
        {
            obj->task.vtable = gCellVtable;
            if (obj->flag != NULL)
                *obj->flag = 0;
            task_remove(&obj->task, 3);
        }
    }
    else
    {
        u16 *oam = gSys.oamCur;
        u32 attr2 = (palette << 12) | tile;
        s32 row;
        s32 col;
        s32 x;
        s32 y;

        for (row = 0, y = (cellH - 0x20) / 2; row < rows; row++, y += cellH)
        {
            y &= 0xFF;
            for (col = 0, x = (cellW - 0x20) / 2; col < cols; col++, x += cellW)
            {
                s32 diagonal = 0x1F - (row + col);

                if ((1 << diagonal) & visible)
                {
                    x &= 0x1FF;
                    oam[0] = y | 0x100;
                    oam[1] = x | 0x8000 | (diagonal << 9);
                    oam[2] = attr2;
                    oam += 4;
                }
            }
        }
        gSys.oamCur = oam;
    }
}

void cell_grid_destroy(struct CellGrid *obj, u32 kind)
{
    obj->task.vtable = gCellVtable;
    if (obj->flag != NULL)
    {
        *obj->flag = 0;
    }
    task_remove(&obj->task, kind);
}

/* Constructor: a screen of 12 x 5 squares made of the tile. */
struct CellGrid *cell_grid_init(struct CellGrid *obj, u32 kind, const u8 *tag, u32 tile, u32 palette)
{
    task_insert(&obj->task, kind, tag);
    obj->task.vtable = gCellVtable;
    obj->frame = 0;
    obj->flag = NULL;
    obj->tile = tile;
    obj->palette = palette;
    obj->cols = 12;
    obj->rows = 5;
    obj->unk25_4 = 0;
    obj->speed = 3;
    obj->stagger = 6;
    return obj;
}

/* Puts the pattern of gTileBlock5x2Table on BG2, in palette 8. */
void zoom_spin_load_bg2(s32 n)
{
    // the shadows of BG2CNT (REG_BUF_BG2CNT), BG2HOFS and BG2VOFS
    s32 i;

    REG_BUF_BG2CNT = BGCNT_SCREENBASE(30) | BGCNT_CHARBASE(1) | BGCNT_PRIORITY(0);
    REG_BUF_BG2HOFS = 0;
    REG_BUF_BG2VOFS = 8;
    // two tilemap entries per word
    for (i = 0; i < 0x150; i++)
    {
        struct BattleWork *work = gWorkBuf;
        u32 off = i * 4;
        u8 *map = (u8 *)&work->flee;

        *(u32 *)(map + off) = gTileBlock5x2Table[i] + ((TILEMAP_PALETTE(8) << 16) | TILEMAP_PALETTE(8));
    }
    dma_copy_or_queue(WORK_TILES, (void *)(VRAM + 0xF000), 0x540, 0x20, 0);
    MEM_COPY(gPaletteGrayPink, BG_PALETTE(8), 0x20);
    gSys.bgPalDirty = 0xFFFF;
    gSys.palMask = -1; /* reload every palette */
}

/* The screen turns around its middle line like a page, to one side for n > 0 and back for n < 0; n is the
 * speed. */
struct TaskNode *zoom_spin_start(s32 n)
{
    struct TaskNode *task;
    zoom_spin_load_bg2(n);
    {
        void (**slot)(void) = &gWorld->savedIrq;
        *slot = gSys.irqCallback;
    }
    set_irq_callback(2, zoom_spin_vblank);
    gWorld->displayFlags.bits.lineBuffer = 0;
    task = late_task_add(zoom_spin_task, NULL);
    task->x = (n > 0) ? 0 : 0x4000;
    task->y = n;
    if (n < 0)
        task->index = 0x43;
    else
        task->index = 0x34;
    zoom_spin_task(task);
    return task;
}

#define SCROLL_LINE_SIZE 0x10

/* Loads the scroll registers of the first line, the HBlank DMA those of the others. */
void zoom_spin_vblank(void)
{
    if (gWorld->savedIrq != NULL)
        gWorld->savedIrq();
    MEM_COPY(gWorkBuf->lines.scroll[gWorld->displayFlags.bits.lineBuffer], (u8 *)REG_ADDR_BG0HOFS,
             SCROLL_LINE_SIZE);
    DmaStop(0);
    DmaSet(0, gWorkBuf->lines.scroll[gWorld->displayFlags.bits.lineBuffer], REG_ADDR_BG0HOFS,
           DMA_EACH_HBLANK(DMA_32BIT | DMA_DEST_RELOAD, SCROLL_LINE_SIZE / 4));
}

/* Puts the scroll registers back. */
void zoom_spin_end_vblank(void)
{
    DmaStop(0);
    set_irq_callback(2, gWorld->savedIrq);
    REG_BUF_BG2VOFS = 0;
    tile_window_load_frames(gWorld->tileWindow);
    gWorld->savedIrq = NULL;
    REG_BG0HOFS = REG_BUF_BG0HOFS;
    REG_BG1HOFS = REG_BUF_BG1HOFS;
    REG_BG2HOFS = REG_BUF_BG2HOFS;
    REG_BG3HOFS = REG_BUF_BG3HOFS;
    REG_BG0VOFS = REG_BUF_BG0VOFS;
    REG_BG1VOFS = REG_BUF_BG1VOFS;
    REG_BG2VOFS = REG_BUF_BG2VOFS;
    REG_BG3VOFS = REG_BUF_BG3VOFS;
}

#define SET_SCALE(matrix, scaleX, scaleY)        \
    {                                            \
        struct OamAffineParams *affine = matrix; \
                                                 \
        affine->pa = scaleX;                     \
        affine->pb = 0;                          \
        affine->pc = 0;                          \
        affine->pd = scaleY;                     \
    }

/* Turns and squeezes the sprites of the OAM buffer with the background: `centre` is where line 80 goes, `slope`
 * the height of a line there. */
#define ZOOM_SPRITES(lineStep, centre, slope)                                             \
    {                                                                                     \
        s32 k;                                                                            \
        u16 scale;                                                                        \
        u16 oldY; /* old Y of the sprite, not used */                                     \
        struct OamHalf a1;                                                                \
        u32 bits;                                                                         \
        s32 dy;                                                                           \
        s32 y;                                                                            \
                                                                                          \
        scale = (lineStep) + 0x100;                                                       \
        SET_SCALE(OAM_AFFINE(28), 0x100, scale);                                          \
        SET_SCALE(OAM_AFFINE(29), -0x100, scale);                                         \
        SET_SCALE(OAM_AFFINE(30), 0x100, -scale);                                         \
        SET_SCALE(OAM_AFFINE(31), -0x100, -scale);                                        \
        for (k = 127; k >= 0; k--)                                                        \
        {                                                                                 \
            memcpy(halfSizes, gSpriteHalfSizes, sizeof halfSizes);                        \
            a1 = *(struct OamHalf *)&oam[1]; /* attr1, kept as a halfword */              \
            bits = a1.v << 16;                                                            \
            half = halfSizes[(bits >> 30) | ((oam[0] >> 14) << 2)];                       \
            a0 = oam[0];                                                                  \
            mode = oam[0] & 0x300;                                                        \
            if (mode != 0x200)                                                            \
            {                                                                             \
                if (mode == 0x300)                                                        \
                    half <<= 1;                                                           \
                oldY = a0 & 0xFF;                                                         \
                dy = 0x50 - ((a0 & 0xFF) + half);                                         \
                y = (centre) - (dy * (slope)) / 0x100 - half;                             \
                if (mode != 0)                                                            \
                {                                                                         \
                    oam[0] = (a0 & 0xFF00) | (y & 0xFF);                                  \
                    mat = oamBase + ((a1.v >> 9) & 0x1F) * 16;                            \
                    mat[15] = (mat[15] * scale) / 0x100;                                  \
                }                                                                         \
                else                                                                      \
                {                                                                         \
                    oam[0] = (a0 & 0xFF00) | (y & 0xFF) | 0x100;                          \
                    size = a1.v & 0x3000;                                                 \
                    oam[1] = (a1.v & 0xCFFF) + (size >> 3) + 0x3800 - ((size >> 12) & 1); \
                }                                                                         \
            }                                                                             \
            oam += 4;                                                                     \
        }                                                                                 \
    }

/* One line of the scroll table: the layers whose bit is set in `flags` are moved by t, the others are off the
 * map. */
#define SCROLL_LINE(flags)                                      \
    {                                                           \
        vofs = (flags & 1) ? (t + v0) & 0xFFFF : 0x1000 - line; \
        dst[0] = (vofs << 16) | h0;                             \
        vofs = (flags & 2) ? (t + v1) & 0xFFFF : 0x1000 - line; \
        dst[1] = (vofs << 16) | h1;                             \
        vofs = (flags & 4) ? (t + v2) & 0xFFFF : 0x1000 - line; \
        dst[2] = (vofs << 16) | h2;                             \
        vofs = (flags & 8) ? (t + v3) & 0xFFFF : 0x1000 - line; \
        dst[3] = (vofs << 16) | h3;                             \
        dst += 4;                                               \
    }

/* Sets the scroll offsets of each line so that the layers shrink to the middle: the layers of index bits
 * 0-3 above `rows`, those of bits 4-7 below. The sprites are moved and squeezed with them. */
void zoom_spin_task(struct TaskNode *task)
{
    u8 halfSizes[12];
    s32 flags;
    s32 flags2;
    s32 speed;
    s32 angle;
    s32 sinv;
    s32 cosv;
    s32 top;
    s32 rows;
    s32 step;
    s32 step2;
    u32 *dst;
    u32 h0;
    u32 h1;
    u32 h2;
    u32 h3;
    u32 v0;
    u32 v1;
    u32 v2;
    u32 v3;
    s32 t;
    s32 line;
    u32 vofs;
    u16 *oamBase;
    u16 *oam;
    u32 a0;
    u16 size;
    s32 half;
    u16 mode;
    u16 *mat;

    gWorld->displayFlags.bits.lineBuffer ^= 1;
    flags = task->index;
    flags2 = task->index >> 4;
    speed = task->y;
    task->x += speed;
    angle = task->x / 0x100;
    if ((speed > 0 && angle > 0x3F) || (speed < 0 && angle <= 0))
    {
        set_irq_callback(2, zoom_spin_end_vblank);
        task->fn = NULL;
        return;
    }
    sinv = gSineTable[angle & 0xFF] / 64;
    cosv = gCosineTable[angle & 0xFF] / 64;
    top = ((0x100 - cosv - sinv) * 0x50) / 0x100;
    rows = ((cosv + 0x100 - sinv) * 0x50) / 0x100;
    step = DIV(0x10000, cosv) - 0x100;
    dst = (u32 *)gWorkBuf->lines.scroll[gWorld->displayFlags.bits.lineBuffer];
    h0 = REG_BUF_BG0HOFS;
    h1 = REG_BUF_BG1HOFS;
    h2 = REG_BUF_BG2HOFS;
    h3 = REG_BUF_BG3HOFS;
    v0 = REG_BUF_BG0VOFS;
    v1 = REG_BUF_BG1VOFS;
    v2 = REG_BUF_BG2VOFS;
    v3 = REG_BUF_BG3VOFS;
    for (line = 0; line < rows; line++)
    {
        t = ((line - top) * step) / 0x100 - top;
        SCROLL_LINE(flags);
    }
    step2 = DIV(0x10000, sinv) - 0x100;
    for (; line < 160; line++)
    {
        t = ((line - rows) * step2) / 0x100 - rows;
        SCROLL_LINE(flags2);
    }
    oamBase = (u16 *)((gSys.oamBank << 10) + (u32)&gSys.oam);
    oam = oamBase;
    if (speed > 0)
        ZOOM_SPRITES(step2, ((cosv + 0x100) * 0x50) / 0x100, sinv)
    else
        ZOOM_SPRITES(step, ((0x100 - sinv) * 0x50) / 0x100, cosv)
}

/* The same with the layers of the two pages swapped. */
struct TaskNode *zoom_spin_start_swapped(s32 dir)
{
    struct TaskNode *task = zoom_spin_start(dir);

    if (dir < 0)
        task->index = 0x34;
    else
        task->index = 0x43;
    return task;
}

void shadow_upload_tiles(void)
{
    queue_tile_upload(2, gShadowShapeTiles, (void *)0x06004000, -1, NULL, 0);
}

/* Draws two tiles of a background layer as a sprite in front of everything, brightened: the ones at (x,
 * y, z). They are copied to OBJ VRAM at slot, their palette to a free OBJ palette. */
void place_layer_tile(s32 x, s32 y, s32 z, u32 layer, u32 slot)
{
    u16 bgcnt;
    s32 col;
    s32 row;
    u32 idx;
    u8 *objTiles;
    u8 *chars;
    u16 *map;
    u16 tile0;
    u16 tile1;
    u32 pal;
    s32 i;
    struct OamNode *oam;
    s32 scrollX;
    s32 px;
    s32 scrollY;
    s32 n;
    u32 dofs;
    u32 add;
    u32 fix;
    u32 *dst;
    u32 *src;

    battle_map_world_to_screen(gWorld->battleMap, &x, &y, &z, 0);
    bgcnt = ((u16 *)&REG_BUF_BG0CNT)[layer];
    scrollX = (&REG_BUF_BG0HOFS)[layer * 2] + 4;
    px = x + scrollX;
    /* Rounds toward zero like a division by 8. */
    if (px < 0)
        px += 7;
    col = px >> 3;
    scrollY = (&REG_BUF_BG0VOFS)[layer * 2] + 4;

    row = (y + scrollY) / 8;
    idx = col & 0x1F;
    if ((bgcnt & 0x4000) && (col & 0x3F) > 0x1F)
        idx += 0x400;
    idx += (((bgcnt & 0x8000) ? 0x3F : 0x1F) & row) << 5;
    map = (u16 *)(VRAM + (((bgcnt >> 8) & 0x1F) << 11));
    tile0 = map[idx];
    tile1 = map[idx + 1];
    chars = (u8 *)VRAM + (((bgcnt >> 2) & 3) << 14);
    objTiles = (u8 *)0x06010000;
    MEM_COPY(chars + (tile0 & 0x3FF) * 32, objTiles + slot * 32, 0x20);
    MEM_COPY(chars + (tile1 & 0x3FF) * 32, objTiles + (slot + 1) * 32, 0x20);
    pal = tile0 >> 12;
    for (i = 0; i < 16; i++)
    {
        if (gObjPaletteOwners[i] == pal)
            goto found;
    }
    /* No slot holds this bank: take the highest free slot (owner byte -1) and blend the bank's
     * palette row into it. */
    for (i = 15; gObjPaletteOwners[i] != -1; i--)
        ;
    gModelCtx->palSlots[i] = 0x1FFF;
    dofs = i << 5;
    add = 0x04430443;
    /* The base is set before fix and the row offset added afterwards. */
    dst = (u32 *)OBJ_PLTT_BUF;
    fix = 0x3DEF3DEF;
    dst = (u32 *)((u8 *)dst + dofs);
    src = (u32 *)(BG_PLTT_BUF + pal * 0x20);
    for (n = 0; n < 8; n++)
    {
        u32 c = *src;
        int carry = ((((c & add) << 1) + ((c ^ add) & 0x7BDE7BDE)) & 0x84208420) >> 5;

        carry = (carry + fix) ^ fix;
        c += add;
        *dst = (c - carry) | carry;
        dst++;
        src++;
    }
    gSys.objPalDirty |= 1 << i;
    gObjPaletteOwners[i] = pal;
found:
    oam = gModelCtx->oamCur;
    oam->attr0 = (y & 0xFF) | 0x4000;
    oam->attr1 = (x & 0x1FF) | ((tile0 & 0xC00) << 2);
    oam->attr2 = (slot & 0x3FF) | (i << 12) | 0x800;
    oam->key = 0x8FFFFFFF;
    oam->attr3 = 0;
    gModelCtx->oamUsed += 2;
    gModelCtx->oamCur = oam->next;
}

/* Marks in gObjPaletteOwners which OBJ palettes place_layer_tile may take (-1) and which not (-2). */
void layer_tile_find_free_palettes(void)
{
    s32 palette;

    for (palette = 0; palette < 16; palette++)
    {
        gObjPaletteOwners[palette] =
            gModelCtx->palSlots[palette] == 0xFFFF || gModelCtx->palSlots[palette] == 0x1FFF ? -1 : -2;
    }
}

u8 battle_fade_running(void)
{
    if ((u8)palette_fade_state(gWorld->fader) != 0)
        return 1;
    return 0;
}

/* Fades in from the colour of the battle's parameters. */
void battle_fade_in(u32 arg)
{
    struct BattleParams *obj;
    u32 n;
    obj = gWorld->params;
    n = 0;
    if (obj != NULL)
        n = obj->fadeColour;
    palette_fade_start(gWorld->fader, 0, n, 0x10, 0xFFFF, 0xFFFF, NULL, NULL);
    gSys.palMask = -1;
}

void battle_clear_bg_vram(void)
{
    MEM_FILL(0, (void *)0x06004000, 0x9000);
    MEM_FILL(0, (void *)0x0600F000, 0x1000);
}

/* Once nothing is going on any more, the palettes are no longer reloaded every frame. */
u8 battle_setup_busy(void)
{
    u8 busy = is_unpacking();
    if (busy != 0)
        return 1;
    gSys.palMask = busy;
    return 0;
}

/* Sets every colour to the one the battle fades in from. */
void battle_fill_palettes(void)
{
    struct BattleParams *obj;
    u32 fillValue;

    obj = gWorld->params;
    fillValue = 0;
    if (obj != NULL)
        fillValue = obj->fadeColour;
    MEM_FILL(fillValue, BG_PALETTE(0), 0x200);
    fillValue |= fillValue << 16;
    MEM_FILL(fillValue, BG_PALETTE(0), 0x400);
    gSys.bgPalDirty = 0xFFFF;
    gSys.objPalDirty = -1;
    gSys.palMask = -1;
}

/* The speed (*outVx, *outVy) of a jump from the start to the end that is at its highest at topY, y
 * pointing down. Returns 0 when that is not possible. */
s32 jump_solve_speed(s32 *outVx, s32 *outVy, s32 startX, s32 startY, s32 endX, s32 endY, s32 topY,
                     s32 gravity)
{
    s32 v0;
    s32 v1;
    s32 dy;

    if (gravity <= 0)
        return 0;
    v0 = startY - topY;
    v1 = endY - topY;
    if (v0 <= 0 || v1 <= 0)
        return 0;
    v0 = SQRT((v0 << 1) * gravity);
    *outVy = -v0;
    dy = startY - endY;
    if (dy != 0)
    {
        v1 = SQRT((v1 << 1) * gravity);
        *outVx = DIV((endX - startX) * (v0 - v1) - dy, dy << 1);
    }
    else
    {
        *outVx = DIV((endX - startX) * gravity, v0) / 2;
    }
    return 1;
}

/* Draws a run-length coded picture in one colour into tiles, clipped at the top and bottom. A row is
 * pairs of the pixels to skip and to draw, ended by 0xFF; a length of 0 ends the picture. */
void tile_draw_rle_rows(u32 *dst, s32 pitch, s32 h, unsigned int x0, s32 row, s32 color, u8 *data)
{
    s32 acc;
    s32 x;
    s32 len;
    u32 *line;
    s32 end;

    if (dst == NULL || color == 0 || data == NULL || pitch < 0 || h < 0)
        return;
    end = h * 8;
    if (row >= end)
        return;
    acc = 0;
    row--;
skip_row:
    row++;
    if (row < 0)
    {
    skip_run:
        if (*data++ == 0xFF)
            goto skip_row;
        len = *data++;
        if (len == 0)
            return;
        acc += len;
        goto skip_run;
    next_row:
        row++;
        if (row >= end)
            return;
    }
    line = dst + (row & 7) + pitch * (row & ~7);
    x = x0;
draw_run:
    len = *data++;
    if (len == 0xFF)
        goto next_row;
    x += len;
    len = *data++;
    if (len == 0)
        return;
    ((void (*)(u32 *, u8, s32, s32, s32, s32))(
        gVarBlockRoutineBase + (rle_row_draw_routine - var_block_routines)))(line, pitch, x, len, color, acc);
    acc += len;
    goto draw_run;
}

/* Copies the rect fill routine into IWRAM; returns the first free byte. Without buf the one in ROM is
 * used. */
u8 *rect_fill_load(u8 *buf)
{
    u32 size;
    u8 *dst;
    u8 *src;
    if (buf == NULL)
    {
        gRectFillRoutinePtr = rect_fill_routine;
        return NULL;
    }
    dst = (u8 *)(((u32)buf + 3) & -4);
    src = rect_fill_routine;
    size = var_block_routine - src;
    CpuCopy16(src, dst, size);
    gRectFillRoutinePtr = dst;
    return dst + size;
}

/* The same for all routines of the text printer that draw blocks. */
u8 *var_block_routines_load(u8 *buf)
{
    u8 *dst;
    u8 *src;
    u32 size;
    u32 off;

    if (buf == NULL)
    {
        gVarBlockRoutineBase = var_block_routines;
        return NULL;
    }
    dst = (u8 *)(((u32)buf + 3) & -4);
    src = var_block_routines;
    size = var_block_routine - src;
    CpuCopy16(src, dst, size);
    gVarBlockRoutineBase = dst;
    gRectFillRoutinePtr = dst + (off = rect_fill_routine - src);
    return dst + size;
}

/* Adds v to the list of distinct vertices (n of them so far) unless it is in it already; returns the
   new count. */
static inline s32 mesh_add_vertex(const struct Vec3 **verts, const struct Vec3 *v, s32 n)
{
    s32 i;

    for (i = 0;; i++)
    {
        if (i == n)
        {
            verts[n] = v;
            return n + 1;
        }
        if (verts[i] == v)
            return n;
    }
}

/* Moves the links by their speed, then pulls neighbours that are too far apart together. */
void chain_links_step(struct ChainLink *links, s32 count)
{
    s32 i;
    s32 dx;
    s32 dy;
    s32 dz;
    s32 dist;
    s32 restLen;
    struct ChainLink *cur;
    struct ChainLink *prev;
    struct ChainLink *next;

    if (links == NULL)
        return;
    if (count <= 0)
        return;
    for (i = 0; i < count; i++)
    {
        if (links[i].moves & 1)
        {
            links[i].x += links[i].vx;
            links[i].y += links[i].vy;
            links[i].z += links[i].vz;
        }
        else
        {
            links[i].vx = 0;
            links[i].vz = 0;
            links[i].vy = 0;
        }
    }
    for (i = 0; i < count; i++)
    {
        cur = &links[i];
        if (i > 0)
        {
            prev = &links[i - 1];
            dx = prev->x - cur->x;
            dy = prev->y - cur->y;
            dz = prev->z - cur->z;
            dist = dx * dx + dy * dy + dz * dz;
            restLen = cur->len;
            if (restLen * restLen < dist)
            {
                dist = SQRT(dist);
                dist = DIV((dist - restLen) << 12, dist);
                dx = dx * dist / 0x10000;
                dy = dy * dist / 0x10000;
                dz = dz * dist / 0x10000;
                cur->vx += dx;
                cur->vy += dy;
                cur->vz += dz;
                prev->vx -= dx;
                prev->vy -= dy;
                prev->vz -= dz;
            }
        }
        if (i < count - 1)
        {
            next = &links[i + 1];
            dx = next->x - cur->x;
            dy = next->y - cur->y;
            dz = next->z - cur->z;
            dist = dx * dx + dy * dy + dz * dz;
            restLen = cur->len;
            if (restLen * restLen < dist)
            {
                dist = SQRT(dist);
                dist = DIV((dist - restLen) << 12, dist);
                dx = dx * dist / 0x10000;
                dy = dy * dist / 0x10000;
                dz = dz * dist / 0x10000;
                cur->vx += dx;
                cur->vy += dy;
                cur->vz += dz;
                next->vx -= dx;
                next->vy -= dy;
                next->vz -= dz;
            }
        }
    }
}

/* Builds a mesh from triangles and puts it behind `list`. It moves with its parent. */
struct SpinMesh *spin_mesh_build(struct SpinMesh *list, struct SpinMesh *parent, struct MeshTri *tris,
                                 s32 count)
{
    const struct Vec3 *verts[32];
    u8 masks[4];
    s32 vertCount;
    s32 i;
    s32 j;
    u32 size;
    struct SpinMesh *mesh;
    struct MeshVertex *vtx;
    struct MeshFace *faces;

    vertCount = 0;
    for (i = 0; i < count; i++)
    {
        vertCount = mesh_add_vertex(verts, tris[i].v[0], vertCount);
        vertCount = mesh_add_vertex(verts, tris[i].v[1], vertCount);
        vertCount = mesh_add_vertex(verts, tris[i].v[2], vertCount);
    }
    mesh = heap_alloc_block(1,
                            vertCount * sizeof(struct MeshVertex) +
                                (size = count * sizeof(struct MeshFace) + sizeof(struct SpinMesh)),
                            gTagObj3C);
    mesh->faceCount = count;
    mesh->vertexCount = vertCount;
    mesh->parent = parent;
    mesh->x = 0;
    mesh->y = 0;
    mesh->z = 0;
    mesh->angleX = 0;
    mesh->angleY = 0;
    mesh->angleZ = 0;
    if (list != NULL)
    {
        mesh->next = list->next;
        list->next = mesh;
    }
    else
    {
        mesh->next = NULL;
    }
    vtx = mesh->verts;
    for (j = 0; j < vertCount; j++)
        vtx[j].src = verts[j];
    faces = (struct MeshFace *)&vtx[vertCount];
    memcpy(masks, gLowBitMasks4, sizeof masks);
    for (j = 0; j < count; j++)
    {
        struct MeshFaceDef *def = tris[j].def;

        faces[j].half = masks[def->size];
        faces[j].size = def->size;
        faces[j].tile = def->tile;
        faces[j].palette = def->palette;
        faces[j].v[0] = &vtx[model_find_vertex(verts, tris[j].v[0])].pos;
        faces[j].v[1] = &vtx[model_find_vertex(verts, tris[j].v[1])].pos;
        faces[j].v[2] = &vtx[model_find_vertex(verts, tris[j].v[2])].pos;
    }
    return mesh;
}

/* Draws the meshes of a list, seen from the front with perspective: each face that looks at the viewer is
 * an affine sprite with matrix n and up. Meshes that are too near or too far are left out. */
struct OamNode *spin_mesh_emit_oam(struct SpinMesh *mesh, struct OamNode *oam, s32 n)
{
    s32 pos[3];
    struct SpinMesh *p;
    s32 i;
    struct MeshFace *face;
    s32 count;
    struct OamAffineParams *affine;

    if (gLightShadeCtx == NULL)
        return oam;
    for (; mesh != NULL; mesh = mesh->next)
    {
        struct MeshVertex *verts;

        pos[0] = mesh->x;
        pos[1] = mesh->y;
        pos[2] = mesh->z;
        for (p = mesh->parent; p != NULL; p = p->parent)
        {
            spin_rotate(&pos[1], &pos[2], p->angleX);
            spin_rotate(&pos[2], &pos[0], p->angleY);
            spin_rotate(&pos[0], &pos[1], p->angleZ);
            pos[0] += p->x;
            pos[1] += p->y;
            pos[2] += p->z;
        }
        if (pos[2] <= 0x7FFF)
            continue;
        if (pos[2] > 0x100000)
            continue;

        verts = mesh->verts;
        i = mesh->vertexCount;
        while (i-- > 0)
        {
            struct MeshVertex *v = &verts[i];

            v->pos = *v->src;
            for (p = mesh; p != NULL; p = p->parent)
            {
                spin_rotate(&v->pos.y, &v->pos.z, p->angleX);
                spin_rotate(&v->pos.z, &v->pos.x, p->angleY);
                spin_rotate(&v->pos.x, &v->pos.y, p->angleZ);
            }
        }

        count = mesh->faceCount;

        i = count;
        face = (struct MeshFace *)&verts[mesh->vertexCount] + count;
        while (i-- > 0)
        {
            struct Vec3 *a;
            struct Vec3 *b;
            struct Vec3 *c;
            s32 x;
            s32 y;
            s32 bx;
            s32 by;
            s32 cx;
            s32 cy;
            s32 dx1;
            s32 dy1;
            s32 dx2;
            s32 dy2;
            s32 area;
            s32 s;
            s32 pa;
            s32 pb;
            s32 pc;
            s32 pd;
            s32 pal;

            face--;
            a = face->v[0];
            b = face->v[1];
            c = face->v[2];
            x = a->x;
            y = a->y;
            bx = b->x;
            by = b->y;
            cx = c->x;
            cy = c->y;
            dx1 = (bx - x) / 2;
            dy1 = (by - y) / 2;
            dx2 = (cx - x) / 2;
            dy2 = (cy - y) / 2;
            area = (dy2 * dx1 - dy1 * dx2) / 256 * 32;
            if (area <= 0)
                continue;
            x = (bx + cx) / 2 - face->half * 256;
            y = (by + cy) / 2 - face->half * 256;
            x = DIV((x + pos[0] - 0x7800) * 256, pos[2]) + 0x78;
            y = DIV((y + pos[1] - 0x5000) * 256, pos[2]) + 0x50;
            if (x < -0x20 || y < -0x20 || x > 0x110 || y > 0xC0)
                continue;
            s = face->half * pos[2] / 16;
            pa = DIV(s * dy2, area);
            if (pa > 0x7FFF)
                continue;
            if (pa < -0x7FFF)
                continue;
            pb = DIV(s * -dx2, area);
            if (pb > 0x7FFF)
                continue;
            if (pb < -0x7FFF)
                continue;
            pc = DIV(s * -dy1, area);
            if (pc > 0x7FFF)
                continue;
            if (pc < -0x7FFF)
                continue;
            pd = DIV(dx1 * s, area);
            if (pd > 0x7FFF)
                continue;
            if (pd < -0x7FFF)
                continue;
            affine = OAM_AFFINE(n);

            affine->pa = pa;
            affine->pb = pb;
            affine->pc = pc;
            affine->pd = pd;
            if (mesh->shaded)
                pal = light_obj_palette_for_shade(face->palette, mesh_face_shade(face));
            else
                pal = light_obj_palette_for_shade(face->palette, 0);
            oam->attr0 = (y & 0xFF) | 0x300;
            oam->attr1 = (x & 0x1FF) | (face->size << 14) | (n << 9);
            n++;
            oam->attr2 = (pal << 12) | face->tile;
            oam->key = (pos[2] + (a->z + b->z + c->z) / 2) >> 8;
            oam->attr3 = 0;
            oam = oam->next;
        }
    }
    return oam;
}

/* The light and its palettes, made on first use. */
struct LightCtx *light_ctx_get_or_alloc(void)
{
    if (gLightShadeCtx == NULL)
    {
        gLightShadeCtx = heap_alloc_block(1, sizeof(struct LightCtx), gTagOb3l);
        MEM_FILL(0, gLightShadeCtx, 0x60);
        gLightShadeCtx->min = -0x10;
        gLightShadeCtx->max = 0x10;
        gLightShadeCtx->start = 0;
        gLightShadeCtx->end = 0x10;
    }
    return gLightShadeCtx;
}

/* Shade of a face: from min when it is turned away from the light to max when it looks at it. */
s32 mesh_face_shade(struct MeshFace *face)
{
    struct Vec3 *a = face->v[0];
    struct Vec3 *b = face->v[1];
    struct Vec3 *c = face->v[2];
    s32 ux = (b->x - a->x) / 128;
    s32 uy = (b->y - a->y) / 128;
    s32 uz = (b->z - a->z) / 128;
    s32 vx = (c->x - a->x) / 128;
    s32 vy = (c->y - a->y) / 128;
    s32 vz = (c->z - a->z) / 128;
    s32 nx = (uy * vz - vy * uz) / 2;
    s32 ny = (uz * vx - ux * vz) / 2;
    s32 nz = (ux * vy - vx * uy) / 2;
    s32 lx = (0x7800 - gLightShadeCtx->x) / 128;
    s32 ly = (0x5000 - gLightShadeCtx->y) / 128;
    s32 lz = -gLightShadeCtx->z / 128;
    s32 len;
    s32 lo;
    s32 d;
    s32 dot;
    s32 hi;

    /* Product of both squared lengths, multiplied in place. */
    len = (nx * nx + ny * ny + nz * nz) / 256;
    len *= (lx * lx + ly * ly + lz * lz) / 256;
    len = SQRT(len);
    /* The dot product is computed before the division routine's address. */
    dot = nx * lx + ny * ly + nz * lz;
    d = DIV(dot, len);
    lo = gLightShadeCtx->min;
    hi = gLightShadeCtx->max;
    return (d + 256) * (hi - lo) / 512 + lo;
}

/* An OBJ palette with the colours of pal at a shade below 0 (darker) or above (lighter): one that has
 * them already, or a free one. Returns -1 when all are taken. */
s32 light_obj_palette_for_shade(const u16 *pal, s32 shade)
{
    s32 slot = -1;
    s32 i;
    u16 *dst;
    u32 factor;
    u32 addRB;
    u32 addG;
    u32 color;
    u32 rb;
    u32 g;
    s32 n;

    i = gLightShadeCtx->end;
    while (i-- != gLightShadeCtx->start)
    {
        if (gLightShadeCtx->src[i] == NULL)
            slot = i;
        else if (gLightShadeCtx->src[i] == pal && gLightShadeCtx->shade[i] == shade)
            return i;
    }
    if (slot < 0)
        return -1;
    dst = OBJ_PALETTE(slot);
    gLightShadeCtx->src[slot] = pal;
    gLightShadeCtx->shade[slot] = shade;
    gSys.objPalDirty |= 1 << slot;
    if (shade == 0)
    {
        MEM_COPY(pal, dst, 0x20);
    }
    else
    {
        if (shade < 0)
        {
            factor = shade + 32;
            addRB = 0;
            addG = 0;
        }
        else
        {
            factor = 32 - shade;
            addRB = (shade << 5) | (shade << 15);
            addG = shade << 10;
        }
        for (n = 0; n < 16; n++)
        {
            color = pal[n];
            rb = color & 0x7C1F;
            g = color & 0x3E0;
            dst[n] = (((rb * factor + addRB) >> 5) & 0x7C1F) | (((g * factor + addG) >> 5) & 0x3E0);
        }
    }
    return slot;
}

void light_ctx_free(void)
{
    heap_free(gLightShadeCtx);
    gLightShadeCtx = NULL;
}

void light_ctx_clear_pal_slots(void)
{
    MEM_FILL(0, gLightShadeCtx->src, sizeof gLightShadeCtx->src);
}

/* Removes a mesh and those that move with it from the list; key NULL frees the whole list. Returns the
 * new head. */
struct SpinMesh *spin_mesh_remove(struct SpinMesh *head, struct SpinMesh *key)
{
    struct SpinMesh *cur;
    struct SpinMesh *node;
    struct SpinMesh *next;
    struct SpinMesh *prev;

    if (key == NULL)
    {
        struct SpinMesh *all;

        all = head;
        while (all != NULL)
        {
            next = all->next;
            heap_free(all);
            all = next;
        }
        return NULL;
    }
    for (cur = head; cur != NULL; cur = cur->next)
    {
        if (key == cur->parent)
        {
            spin_mesh_mark_children(head, cur);
        }
        else if (key == cur)
        {
            cur->faceCount = -1;
        }
    }
    prev = NULL;
    for (node = head; node != NULL; node = next)
    {
        next = node->next;
        if (node->faceCount < 0)
        {
            if (prev != NULL)
            {
                prev->next = next;
            }
            else
            {
                head = next;
            }
            heap_free(node);
        }
    }
    return head;
}

/* Marks a mesh and those that move with it for removal. */
void spin_mesh_mark_children(struct SpinMesh *head, struct SpinMesh *key)
{
    struct SpinMesh *node;

    for (node = head; node != NULL; node = node->next)
    {
        if (key == node->parent)
        {
            spin_mesh_mark_children(head, node);
        }
        else if (key == node)
        {
            node->faceCount = -1;
        }
    }
}

void line_window_stop(void)
{
    heap_free(gWindowLineTable);
    gWindowLineTable = NULL;
    switch (gWindowLineDmaChannel)
    {
    case 0:
        DmaStop(0);
        break;
    case 1:
        DmaStop(1);
        break;
    case 2:
        DmaStop(2);
        break;
    case 3:
        DmaStop(3);
        break;
    }
    set_irq_callback(2, gWindowLinePrevVBlank);
    REG_BUF_DISPCNT &= ~(DISPCNT_WIN0_ON | DISPCNT_WIN1_ON);
}

#define WINDOW_DMA_START(channel)                                          \
    {                                                                      \
        DmaStop(channel);                                                  \
        DmaSet(channel, gWindowLineTable[gWindowLineBank], REG_ADDR_WIN0H, \
               DMA_EACH_HBLANK(DMA_32BIT | DMA_DEST_RELOAD, 1));           \
    }

/* Starts the HBlank DMA for the half of the table that was filled last, and changes halves. */
void line_window_vblank(void)
{
    ((void (*)(void))gWindowLinePrevVBlank)();
    switch (gWindowLineDmaChannel)
    {
    case 0:
        WINDOW_DMA_START(0);
        break;
    case 1:
        WINDOW_DMA_START(1);
        break;
    case 2:
        WINDOW_DMA_START(2);
        break;
    case 3:
        WINDOW_DMA_START(3);
        break;
    }
    *(vu32 *)REG_ADDR_WIN0H = *gWindowLineTable[gWindowLineBank];
    gWindowLineBank ^= 1;
}

/* The windows show the inside of the polygon (24.8 fixed point). */
void line_window_draw_polygon(struct Vec2 *pts, s32 count)
{
    u8 *line;
    struct Vec2 *prev;
    struct Vec2 *from;
    s32 x;
    s32 y;
    s32 x1;
    s32 y1;
    s32 dx;
    s32 dy;
    s32 err;
    s32 step;
    u8 *p;
    u32 old;
    u8 v;

    line = (u8 *)gWindowLineTable[gWindowLineBank];
    MEM_FILL(0xFFFFFFFF, line, 0x280);
    prev = pts + count - 1;
    while (--count != -1)
    {
        from = prev;
        prev = pts;
        pts++;
        if (from->y < prev->y)
        {
            x = from->x / 256;
            y = from->y / 256;
            x1 = prev->x / 256;
            y1 = prev->y / 256;
            p = line;
        }
        else
        {
            x = prev->x / 256;
            y = prev->y / 256;
            x1 = from->x / 256;
            y1 = from->y / 256;
            p = line + 1;
        }
        if (y1 > 0 && y < 160)
        {
            dx = x1 - x;
            y1++;
            dy = y1 - y;
            if (dx < 0)
            {
                step = -1;
                dx = -dx;
            }
            else
            {
                step = 1;
            }
            if (y < 0)
            {
                for (err = dx * y; err < 0; err += dy)
                {
                    x += step;
                }
                y = 0;
            }
            else
            {
                err = 0;
                p += y * 4;
            }
            if (y1 > 160)
                y1 = 160;
            y1 -= y;
            while (--y1 != 0)
            {
                err -= dx;
                while (err < 0)
                {
                    x += step;
                    err += dy;
                }
                if (x < 0)
                    v = 0;
                else if (x < 240)
                    v = x;
                else
                    v = 240;
                old = *p;
                if (old == 0xFF)
                    *p = v;
                else if (old < v)
                {
                    p[2] = v;
                }
                else
                {
                    p[2] = old;
                    *p = v;
                }
                p += 4;
            }
        }
    }
}

/* The windows show an ellipse around (cx, cy) with the height of `radius`, `scale` / 256 times as wide. */
void line_window_draw_ellipse(s32 cx, s32 cy, s32 scale, s32 radius)
{
    s32 midY;
    s32 radSq;
    s32 rcp;
    s32 dy;
    s32 dySq;
    s32 half;
    s32 left;
    s32 right;
    u8 *line;

    line = (u8 *)gWindowLineTable[gWindowLineBank];
    MEM_FILL(0xFFFFFFFF, line, 0x280);
    midY = cy;
    radSq = radius * radius;
    rcp = DIV(0x40000000, radSq);
    for (cy = 0; cy < 160; line += 4, cy++)
    {
        dy = cy - midY;
        dySq = dy * dy;
        if (dySq >= radSq)
            continue;
        half = scale * SQRT(0x4000 - dySq * rcp / 0x10000) / 128;
        left = cx - half;
        if (left > 239)
            continue;
        if (left < 0)
            line[1] = 0;
        else
            line[1] = left;
        right = cx + half;
        if (right < 0)
            line[0] = 0;
        if (right > 239)
            continue;
        line[0] = right;
    }
}

/* Windows 0 and 1 with a shape for each line, which show `layers`. dmaChannel is the DMA channel for it.
 * Returns 0 when the windows are in use already. */
u8 line_window_start(s32 dmaChannel, u32 layers)
{
    u32 started;

    if (gWindowLineTable != NULL)
    {
        started = 0;
    }
    else
    {
        REG_BUF_DISPCNT |= DISPCNT_WIN0_ON | DISPCNT_WIN1_ON;
        REG_BUF_WININ = (layers << 8) | layers;
        REG_BUF_WINOUT = layers ^ 0x3F;
        REG_BUF_WIN0V = 0xA0;
        REG_BUF_WIN1V = 0xA0;
        gWindowLineTable = heap_alloc_block(1, 0xA0 << 3, gWindowBufTag);
        gWindowLineBank = 0;
        gWindowLinePrevVBlank = gSys.irqCallback;
        set_irq_callback(2, line_window_vblank);
        if (dmaChannel > 3)
        {
            dmaChannel = 3;
        }
        if (dmaChannel < 0)
        {
            dmaChannel = 0;
        }
        gWindowLineDmaChannel = dmaChannel;
        started = 1;
    }
    return started;
}

/* The lines from `lines` down wave like water and are a bit darker. */
void line_scroll_fill_wave(s32 phase, s32 lines, s32 start, s32 amp, s32 freq)
{
    u16 *dst;
    u16 *src;
    s32 i;
    s32 j;
    s32 k;
    s32 end;
    s32 off;

    dst = (u16 *)(gLineScrollBuf + ((gLineScrollColCount * 5) << 7) * gLineScrollBank);
    if (lines > 0xA0)
        lines = 0xA0;
    for (i = 0; i < lines; i++)
    {
        s32 last = gLineScrollFirstCol + gLineScrollColCount;
        s32 col = gLineScrollFirstCol;

        for (; col < last; col++)
        {
            *(u32 *)dst = ((u32 *)&REG_BUF_BG0HOFS)[col];
            dst += 2;
        }
    }
    for (k = 0, i = lines; i < 0xA0; i++)
    {
        off = DIV(freq << 8, k + start);
        off = k * 2 + amp * (k + start) * (gSineTable[(off + phase) & 0xFF] / 64 + 0x100) / 0x10000;
        k++;
        end = gLineScrollFirstCol + gLineScrollColCount;
        for (j = gLineScrollFirstCol; j < end; j++)
        {
            src = (u16 *)&REG_BUF_BG0HOFS + j * 2;
            *dst = *src;
            src++;
            *++dst = *src - off;
            dst++;
        }
    }
    REG_BUF_DISPCNT |= DISPCNT_WIN0_ON;
    REG_BUF_WININ = WIN_ALL_LAYERS;
    REG_BUF_WINOUT = WIN_BG_ALL | WIN_OBJ;
    REG_BUF_WIN0H = WIN_RANGE(0, 240);
    REG_BUF_WIN0V = (lines << 8) | 0xA0;
    REG_BUF_BLDCNT = BLDCNT_TGT1_BG1 | BLDCNT_TGT1_BG2 | BLDCNT_TGT1_BG3 | BLDCNT_EFFECT_DARKEN;
    REG_BUF_BLDY = 2;
}

void line_scroll_stop(void)
{
    heap_free(gLineScrollBuf);
    set_irq_callback(2, NULL);
}

/* Scroll offsets for each line for the layers first to last. */
void line_scroll_start(s32 first, s32 last)
{
    if (first < 0)
    {
        first = 0;
    }
    else if (first > 3)
    {
        first = 3;
    }
    if (last < 0)
    {
        last = 0;
    }
    else if (last > 3)
    {
        last = 3;
    }
    if (last < first)
    {
        last = first;
    }
    gLineScrollFirstCol = first;
    gLineScrollColCount = last - first + 1;
    gLineScrollBuf = heap_alloc_block(1, (gLineScrollColCount * 5) << 8, gTagYwav);
    MEM_FILL(0, gLineScrollBuf, (gLineScrollColCount * 5) << 8);
    gLineScrollBank = 0;
    set_irq_callback(2, line_scroll_vblank);
}

void line_scroll_vblank(void)
{
    u32 src;
    u32 dst;
    s32 size;

    DmaStop(0);
    src = (u32)gLineScrollBuf + ((gLineScrollColCount * 5) << 7) * gLineScrollBank;
    size = gLineScrollColCount * 4;
    dst = gLineScrollFirstCol * 4 + REG_ADDR_BG0HOFS;
    DmaSet(0, src, dst, DMA_EACH_HBLANK(DMA_32BIT | DMA_DEST_RELOAD, size / 4));
    gLineScrollBank ^= 1;
}

void free_engine_block(void)
{
    heap_free(gTileShiftCodeRam);
}

/* Loads the text printer: its code and tables go to IWRAM. */
void load_engine_block(void)
{
    u32 driverOff;
    u32 textOff;
    u32 size;
    u8 **block;

    block = &gTileShiftCodeRam;
    driverOff = palette_blend_code - tile_shift_copy;
    textOff = driverOff + ((u32)umull_high - (u32)iwram_overlay);
    size = textOff + (var_block_routine - rect_fill_routine);
    *block = heap_alloc_block(0, size, gEngineBlockTag);
    CpuCopy32(tile_shift_copy, *block, driverOff);
    text_printer_init(*block + driverOff, gFonts);
    rect_fill_load(*block + textOff);
}
