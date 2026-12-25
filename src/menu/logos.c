/* The logos at the start of the game, run as a list of steps. */

#include "global.h"
#include "agb/libagbsyscall.h"
#include "gfx/sprite.h"
#include "gfx/sprite_alloc.h"
#include "gfx/sprite_draw.h"
#include "menu/logos.h"
#include "menu/options_menu.h"
#include "menu/title_screen.h"
#include "minigame/tile_ring.h"
#include "struct/bro_sprite.h"
#include "struct/obj_list_head.h"
#include "struct/reset_info.h"
#include "struct/save_file.h"
#include "struct/sprite.h"
#include "struct/sys.h"
#include "struct/task.h"
#include "struct/title_screen.h"
#include "struct/unpack_job.h"
#include "system/heap.h"
#include "system/main.h"
#include "system/ram_routines.h"
#include "system/save.h"
#include "system/sound.h"
#include "system/task.h"
#include "system/unpack.h"

/* The bros have landed on the logo and strike a pose. */
#define BRO_SPRITE_MARIO_POSE 0x100D
#define BRO_SPRITE_LUIGI_POSE 0x100E
#define SPRITE_DEVELOPER_LOGO 0x814F

#define SE_LOGO_LANDS 0x86
#define SE_LOGO       0xDD /* the word is spoken */

/* Logos.task.state */
enum LogoState
{
    LOGO_FALL,
    LOGO_SHAKE,
    LOGO_HOLD,
    LOGO_FADE_OUT,
    DEVELOPER_FADE_IN,
    DEVELOPER_HOLD,
    DEVELOPER_FADE_OUT
};

extern const u8 gNintendoLogo[];
extern const u8 gNintendoLogoMap[];
extern const u8 gDeveloperLogoMap[];
extern const u8 gDeveloperLogoTiles[];
extern const u8 gNintendoLogoPalette[];

/* Starts the logos. */
struct Logos *logos_init(struct Logos *logos, u32 prio, const u8 *tag)
{
    struct Task *drawTask;
    u8 *block;
    struct ScoreRecord *record;

    task_insert(&logos->task, prio, tag);
    logos->task.vtable = gLogosClass;
    BG_PALETTE(0)[0] = RGB_WHITE;
    gSys.bgPalDirty = 1;
    REG_BUF_DISPCNT = 0;
    frame_update();

    drawTask = heap_new(sizeof(struct Task), 0, gHeapTagTitleRecord, 0);
    task_insert(drawTask, 8, gHeapTagTitleRecord);
    drawTask->vtable = gLogosDrawTaskClass;
    logos->drawTask = drawTask;
    drawTask->parent = &logos->task;
    gUnpackTask = NULL;
    sprites_init(0, 0, 0, 128);
    ((struct {
        u8 lo2  : 2;
        u8 b2   : 1;
        u8 rest : 5;
    } *)&gObjLists)
        ->b2 = 1;

    logos->mario = sprite_new(2, BRO_SPRITE_MARIO, 1, -1, -1, -1, -1);
    sprite_set_anim(logos->mario, 12, -1, NULL, 0);
    logos->mario->x = 80;
    logos->mario->y = -35;
    logos->mario->oam.flipX = 1;
    logos->luigi = sprite_new(2, BRO_SPRITE_LUIGI, 1, -1, -1, -1, -1);
    sprite_set_anim(logos->luigi, 12, -1, NULL, 0);
    logos->luigi->x = 160;
    logos->luigi->y = -35;
    logos->developer = sprite_new(7, SPRITE_DEVELOPER_LOGO, 1, -1, -1, -1, -1);
    sprite_set_anim(logos->developer, 0, -1, NULL, 0);
    logos->developer->x = 120;
    logos->developer->y = 74;

    sprite_load_tiles(0, BRO_SPRITE_MARIO_POSE, -1, 1);
    sprite_load_tiles(0, BRO_SPRITE_LUIGI_POSE, -1, 1);
    logos->marioX = PIXELS(80);
    logos->marioY = PIXELS(-35);
    logos->luigiX = PIXELS(160);
    logos->luigiY = PIXELS(-35);

    block = heap_new_array(2 * BG_CHAR_SIZE, 1, gHeapTagTitleUnpack, 0);
    gRamDecompressRoutine(gNintendoLogo, block);
    CpuFastCopy(block, BG_TILES(2, 0), read_packed_length(gNintendoLogo));
    CpuFastCopy(gNintendoLogoMap, BG_MAP(28), SCREEN_MAP_SIZE);
    CpuFastFill(0, BG_MAP(28) + SCREEN_MAP_SIZE, BG_MAP_SIZE - SCREEN_MAP_SIZE);
    gRamDecompressRoutine(gDeveloperLogoTiles, block);
    CpuFastCopy(block, BG_TILES(3, 0), read_packed_length(gDeveloperLogoTiles));
    CpuFastCopy(gDeveloperLogoMap, BG_MAP(29), SCREEN_MAP_SIZE);
    heap_delete(block);
    gUnpackTask = unpack_queue_run;

    record = save_record_get();
    gResetInfo.score = record->score;
    gResetInfo.phase = record->phase;
    gResetInfo.bootMode = BOOT_NORMAL;
    gResetInfo.easySleep = gSaveFile->opts.easySleep;
    gResetInfo.autoSleep = gSaveFile->opts.autoSleep;
    gResetInfo.lang = gSaveFile->opts.lang;
    gResetInfo.gbPlayer = gSys.gbPlayer;

    REG_BUF_BG0CNT = BGCNT_PRIORITY(0) | BGCNT_CHARBASE(2) | BGCNT_SCREENBASE(28);
    REG_BUF_BG0HOFS = 0;
    REG_BUF_BG0VOFS = 99;
    logos->logoY = PIXELS(99);
    CpuFastCopy(gNintendoLogoPalette, BG_PALETTE(0), PALETTE_SIZE);
    BG_PALETTE(0)[0] = RGB_WHITE;
    gSys.bgPalDirty = ALL_PALETTES;

    sprite_turn_on(logos->mario);
    sprite_turn_on(logos->luigi);
    logos->speedY = 0;
    logos->gravity = FIXED(0.46);
    logos->brosMove = 1;
    logos->task.state = LOGO_FALL;
    REG_BUF_DISPCNT = DISPCNT_OBJ_1D_MAP | DISPCNT_BG0_ON | DISPCNT_OBJ_ON;

    return logos;
}

extern const u8 gDeveloperLogoPalette[];
extern const u8 gHeapTagTitle[];

/* Runs the logos: moves the bros and Nintendo's logo, fades to the developer's, which a key skips, and goes
 * on to the title screen, or to the choice of the language when there is none yet. */
void logos_update(struct Logos *logos)
{
    switch (logos->task.state)
    {
    case LOGO_FALL:
        logos->marioY += logos->speedY;
        logos->luigiY += logos->speedY;
        logos->logoY -= logos->speedY;
        logos->speedY += logos->gravity;

        if (logos->logoY <= 0)
        {
            logos->timer = FADE_FRAMES;
            logos->logoY = 0;
            logos->speedY = -FIXED(5.172);
            play_sound(SE_LOGO_LANDS, -1);

            logos->task.state = LOGO_SHAKE;
        }
        break;

    case LOGO_SHAKE:
        if (logos->timer > 10)
            logos->logoY ^= PIXELS(2);
        else
            logos->logoY ^= PIXELS(1);

        if (--logos->timer == 0)
        {
            logos->timer = 100;
            REG_BUF_BG0VOFS = 0;
            logos->task.state = LOGO_HOLD;
        }
        break;

    case LOGO_HOLD:
        if (logos->timer == 80)
            play_sound(SE_LOGO, -1);
        if (--logos->timer == 0)
        {
            logos->timer = FADE_FRAMES;
            REG_BUF_BLDCNT = BLDCNT_TGT1_ALL | BLDCNT_EFFECT_LIGHTEN;
            REG_BUF_BLDY = 0;
            logos->task.state = LOGO_FADE_OUT;
        }
        break;

    case LOGO_FADE_OUT:

        logos->timer--;
        REG_BUF_BLDY = FADE_FRAMES - logos->timer;

        if (logos->timer == 0)
        {
            sprite_turn_off(logos->mario);
            sprite_turn_off(logos->luigi);
            CpuFastCopy(gDeveloperLogoPalette, BG_PALETTE(0), PALETTE_SIZE);
            gSys.bgPalDirty = ALL_PALETTES;
            REG_BUF_BG0CNT = BGCNT_PRIORITY(0) | BGCNT_CHARBASE(3) | BGCNT_SCREENBASE(29);
            sprite_turn_on(logos->developer);
            logos->developer->flags.hold = 1;
            logos->timer = FADE_FRAMES;

            logos->task.state = DEVELOPER_FADE_IN;
        }
        break;

    case DEVELOPER_FADE_IN:

        logos->timer--;
        REG_BUF_BLDY = logos->timer;

        if (gSys.keys[0].pressed & (A_BUTTON | B_BUTTON | START_BUTTON))
        {
            logos->timer = FADE_FRAMES - logos->timer;
            logos->task.state = DEVELOPER_FADE_OUT;
            break;
        }

        if (logos->timer == 0)
        {
            logos->timer = 120;
            logos->developer->flags.hold = 0;
            logos->developer->flags.mode = ANIM_HOLD_LAST;
            logos->task.state = DEVELOPER_HOLD;
        }
        break;

    case DEVELOPER_HOLD:
        if (!(gSys.keys[0].pressed & (A_BUTTON | B_BUTTON | START_BUTTON)) && --logos->timer != 0)
            break;

        logos->timer = FADE_FRAMES;
        logos->task.state = DEVELOPER_FADE_OUT;
        break;

    case DEVELOPER_FADE_OUT:

        logos->timer--;
        REG_BUF_BLDY = FADE_FRAMES - logos->timer;

        if (logos->timer == 0)
        {
            if (logos != NULL)
                logos_tear_down(logos, 3);

            if (gSys.lang == LANG_NONE)
            {
                gSys.lang = 0;
                options_menu_create(heap_new(sizeof(struct OptionsMenu), 0, gHeapTagOptionsMenu, 0), 8,
                                    gHeapTagOptionsMenu, 1);
            }
            else
            {
                title_init(heap_new(sizeof(struct TitleScreen), 0, gHeapTagTitle, 0), 8, gHeapTagTitle,
                           TITLE_WITH_INTRO);
            }

            return;
        }
        break;
    }

    if (logos->task.state <= LOGO_HOLD)
    {
        if (logos->task.state != LOGO_FALL && logos->brosMove)
        {
            logos->marioX -= FIXED(1.5);
            logos->luigiX += FIXED(1.5);
            logos->marioY += logos->speedY;
            logos->luigiY += logos->speedY;
            logos->speedY += logos->gravity;

            if (logos->marioY >= PIXELS(94))
            {
                logos->marioY = PIXELS(94);
                logos->luigiY = PIXELS(94);

                sprite_change(logos->mario, 2, BRO_SPRITE_MARIO_POSE, 1, -1, -1, -1, -1);
                sprite_set_anim(logos->mario, 0, -1, NULL, 0);
                sprite_turn_on(logos->mario);
                sprite_toggle_flip_x(logos->mario);
                logos->mario->flags.mode = ANIM_HOLD_LAST;

                sprite_change(logos->luigi, 2, BRO_SPRITE_LUIGI_POSE, 1, -1, -1, -1, -1);
                sprite_set_anim(logos->luigi, 0, -1, NULL, 0);
                sprite_turn_on(logos->luigi);
                logos->luigi->flags.mode = ANIM_HOLD_LAST;
                logos->brosMove = 0;
            }
        }

        REG_BUF_BG0VOFS = TO_PIXELS(logos->logoY);
        logos->mario->x = TO_PIXELS(logos->marioX);
        logos->mario->y = TO_PIXELS(logos->marioY);
        logos->luigi->x = TO_PIXELS(logos->luigiX);
        logos->luigi->y = TO_PIXELS(logos->luigiY);
    }

    sprites_step_anims();
}
