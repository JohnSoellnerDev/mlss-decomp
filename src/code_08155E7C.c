#include "global.h"
#include "transition.h"

extern u8 *gGamePtr;
extern u16 gUnk_02000048[]; // WININ shadow (WIN0H/WIN0V at -8/-4, BLDCNT/BLDALPHA at +8)
extern u8 gUnk_02000050[];
extern u16 gUnk_0200000C;
extern const u8 gHeapTagTransitionSprite[];
extern const u8 gHeapTagTransitionRec[];
extern const u8 gTransitionClassDf20[];
void *heap_alloc2(u32 size, u32 a, const void *table, u32 c);
s32 transition_scene_update(u8 *game);
void obj_reset_e400(void *obj);
void obj_create_sprite_record(void *obj);
s32 obj_anim_fall_step(void *obj);
void obj_build_iris_rows(void *iris, void *rows);
void obj_set_sprite_kind(void *obj, u32 kind);
void game_set_chars_active(u8 *game, u32 active);
void obj_clear_flag_01(void *obj);
void *obj_init_find_type13(void *obj);

/* Iris transition, one of two variants: state 0 sets up the window and palette (or fades it when skipping),
 * state 1 shows the iris sprite, state 2 waits for the fall animation then aims the iris at the player,
 * state 3 closes the iris in on the player and picks the sprite kind from its distance, and state 4 hands
 * over to the transition's own object. */
s32 transition_step_a(struct TransIris *obj, u8 *game)
{
    u16 skip_flag;
    u32 *iris;
    u32 *player;
    s32 iris_px;
    void *rec;

    transition_scene_update(game);
    switch (obj->state)
    {
    case 0:
        skip_flag = *(u16 *)(game + GAME_FLAGS) & 2;
        if (skip_flag != 0)
        {
            register vu16 *p asm("r1");

            *(vu16 *)0x02000000 |= 0x400;
            *(vu16 *)0x02000000 |= 0x2000;
            p = (vu16 *)gUnk_02000048;
            *p = 0x3F;
            p++;
            *p = 0x1F;
            p += 3;
            *p = 0x3F44;
            p++;
            *p = 0x1008;
            p -= 9;
            *p = 0;
            p += 2;
            *p = 0xA0;
        }
        else
        {
            vu16 *p;

            *(vu16 *)0x02000000 &= 0xFBFF;
            p = (vu16 *)gUnk_02000050;
            *p = skip_flag;
            p += 2;
            *p = skip_flag;
        }
        obj->state++;
    case 1:
        DISPCNT_SHADOW |= 0x1B40;
        obj_create_sprite_record(*(void **)(game + 0x1CA0));
        obj->state++;
    case 2:
        if (obj_anim_fall_step(*(void **)(game + 0x1CA0)) != 3)
            break;
        obj->unk24 = gUnk_0200000C & 3;
        player = (u32 *)(gGamePtr + 0x1C9C);
        obj->stepX = (*(s32 *)(*player + 4) - 0x7800) / 50;
        obj->stepY = (*(s32 *)(*player + 8) - 0x5000) / 50;
        obj->size = 0xA000;
        obj->speed = 0x233;
        obj->unkC = 0x1E;
        obj->state++;
    case 3:
        if (obj_anim_fall_step(*(void **)(game + 0x1CA0)) != 2)
        {
            if (obj->size <= 0x3200)
                obj->size = 0x3200;
            iris = (u32 *)(game + 0x1CB4);
            obj_build_iris_rows((void *)*iris, (void *)(*(u32 *)(game + 0x1C98) + 4));
            *(s32 *)(*iris + 0xC) += obj->stepX;
            *(s32 *)(*iris + 0x10) += obj->stepY;
            obj->size -= obj->speed;
            iris_px = *(s32 *)(*iris + 0xC) >> 8;
            if (iris_px > 10)
                obj_set_sprite_kind(*(void **)(game + 0x1C98), 0);
            else if (iris_px > 4)
                obj_set_sprite_kind(*(void **)(game + 0x1C98), 4);
            else if (iris_px > -5)
                obj_set_sprite_kind(*(void **)(game + 0x1C98), 5);
            else
                obj_set_sprite_kind(*(void **)(game + 0x1C98), 6);
            break;
        }
        obj->state++;
    case 4:
        game_set_chars_active(game, 0);
        obj->sub->fn0C((u8 *)obj + obj->sub->offset8, 3);
        if (game[GAME_STATE] == 0)
        {
            obj_clear_flag_01(*(void **)(game + 0x1CB4));
            *(void **)(game + GAME_1CAC) = obj_init_find_type13(heap_alloc2(0x50, 1, gHeapTagTransitionSprite, 0));
        }
        else
        {
            rec = heap_alloc2(0xC, 1, gHeapTagTransitionRec, 0);
            obj_reset_e400(rec);
            ((struct TransRec *)rec)->klass4 = (u32)gTransitionClassDf20;
            *(u32 *)((u8 *)rec + 8) = 0;
            *(void **)(game + GAME_1CAC) = rec;
        }
        break;
    }
    return 1;
}

#include "transition.h"

extern u8 gGameMode[];
extern u8 *gGamePtr;
extern u8 *gUnk_03001014;
extern u8 gSys[];
extern u8 gText[];
extern u8 gUnk_02000050[];
extern u16 gUnk_02000008;
extern u16 gUnk_02000004;
extern u16 gUnk_02000080;
/* per scene state (game[GAME_STATE]): its tilemap at +0x14 */
struct SceneStateEntry
{
    u8 filler0[0x14];
    const void *tilemap;
    u8 filler18[0x20 - 0x18];
};
extern const struct SceneStateEntry gSceneStateTable_083CCAC0[];

/* gUnk_03001014: the iris window hblank_iris_window draws */
struct IrisWindow
{
    u32 unk0 : 16;
    u32 size : 16; /* radius, pixels */
};

/* the transition's window object (window_obj_setup) */
struct TransWindow
{
    u8 filler0[0xA2];
    u16 unkA2;
};

/* gText + 0x11C518: a text per language (gSys[0x8C0]) */
struct LangText
{
    const void *text[1];
};
extern const u8 gTransitionClassDec0[];
extern const u8 gHeapTagTransitionObjDec0[];
extern const u8 gHeapTagTransitionObjDea0[];
extern const u8 gHeapTagScanPoolObj[];
extern const u8 gHeapTagWindowObj[];

void *heap_alloc2(u32 size, u32 a, const void *table, u32 c);
void game_var_write(s32 index, u8 value);
void sync_script_vars(void);
s32 transition_scene_update(u8 *game);
void obj_reset_e400(void *obj);
void *obj_init_alloc(void *obj);
void *transition_states_obj_init_scan_pool(void *obj, u8 *game);
s32 obj_flush_anim(const void *klass);
void obj_release_and_flush(void *obj, u32 mode);
void window_destroy(void *win, u32 flags);
void *window_obj_setup(void *a, u32 b, u32 c, u32 d, u32 e);
void win_set_layout(void *win, const void *layout, u32 x, u32 y);
void obj_free_tile_bufs(void *obj);
void obj_setup_tiles(void *obj, const void *tbl, u32 a, u32 b, u32 c, u32 d, u32 e, u32 f);
void dma3_copy_tilemap(void *obj);
void set_irq_callback(u32 kind, void *cb);
void hblank_iris_window(void);

#define DISPCNT_SHADOW (*(u16 *)0x02000000)
#define GAME_1064 0x1064
#define GAME_1CA8 0x1CA8
#define GAME_1CAC 0x1CAC
#define GAME_FLAGS 0x1CC4
#define GAME_STATE 0x1F20

NONMATCH("asm/code_08155E7C/transition_states_transition_step_b.s", s32 transition_states_transition_step_b(struct TransStep *obj, u8 *game))
{
  s32 status;
  unsigned char new_var;
  void *mem;
  void **slot;
  vu16 *p;
  char skip;
  switch (obj->state)
  {
    case 0:
      status = transition_scene_update(game);
      if (status != 0)
    {
      sync_script_vars();
    }
      if (status != 1)
    {
      goto check_status_23;
    }
      if ((((s32) (((u32) gGameMode[0]) << 27)) >> 27) <= 5)
    {
      goto path_b;
    }
      if (gGamePtr[GAME_STATE] <= 4)
    {
      goto path_b;
    }
      path_a:
    game_var_write(0x1D, 1);

      obj->sub->fn0C(((u8 *) obj) + obj->sub->offset8, 3);
      mem = heap_alloc2(0x18, 1, gHeapTagTransitionObjDec0, 0);
      obj_reset_e400(mem);
      ((struct TransRec *) mem)->klass4 = (u32) gTransitionClassDec0;
      ((struct TransRec *) mem)->unk14 = 0;
      *((void **) (game + GAME_1CAC)) = mem;
      break;
      path_b:
    (*obj).sub->fn0C(((u8 *) obj) + obj->sub->offset8, 3);

      *((void **) (game + GAME_1CAC)) = transition_states_obj_init_scan_pool(heap_alloc2(0x1C, 1, gHeapTagScanPoolObj, 0), game);
      break;
      check_status_23:
    if (status == 2)
    {
      goto path_a;
    }

      if (status != 3)
    {
      break;
    }
      if ((((s32) (((u32) gGameMode[0]) << 27)) >> 27) > 5)
    {
      if ((*((s16 *) ((*((u8 **) (gGamePtr + 0x1CB0))) + 0x1C))) == 0)
      {
        game_var_write(0x1D, 0);
      }
      else
      {
        game_var_write(0x1D, 1);
      }
    }
    else
    {
      game_var_write(0x1D, 0);
    }
      obj->sub->fn0C(((u8 *) obj) + obj->sub->offset8, 3);
      *((void **) (game + GAME_1CAC)) = obj_init_alloc(heap_alloc2(0x18, 1, gHeapTagTransitionObjDea0, 0));
      return 1;

    case 1:
      obj_free_tile_bufs(game + GAME_1064);
      *((vu16 *) 0x02000000) &= 0xFEFF;
      *((u16 *) (game + GAME_FLAGS)) &= 0xFFFB;
      obj->state++;
      break;

    case 2:
      *((vu16 *) 0x02000000) |= 0x100;
      slot = (void **) (game + GAME_1CA8);
      *slot = window_obj_setup(heap_alloc2(0xA4, 0, gHeapTagWindowObj, 0), 0, 2, 0x1C, 0xD);
      new_var = (unsigned char) 0x6F;
      ((struct TransWindow *) (*slot))->unkA2 = new_var;
      win_set_layout(*slot, ((const struct LangText *) (gText + 0x11C518))->text[gSys[0x8C0]], 0x35, 0x3D);
      obj->state++;
      break;

    case 3:
      status = obj_flush_anim(*((void **) (GAME_1CA8 + game)));
      if (status != (-1))
    {
      obj_release_and_flush(*((void **) (game + GAME_1CA8)), 0);
      if (status == 1)
      {
        obj->state = 0xA;
      }
      else
        if ((status == 2) || (status == 0x3E7))
      {
        *((vu16 *) 0x02000000) &= 0xFEFF;
        obj->state++;
      }
    }
      break;

    case 4:
      if ((*((void **) (game + GAME_1CA8))) != 0)
    {
      window_destroy(*((void **) (game + GAME_1CA8)), 3);
    }
      *((void **) (game + GAME_1CA8)) = 0;
      *((vu16 *) 0x02000000) &= 0xFEFF;
      obj->state++;
      break;

    case 5:
      obj_setup_tiles(game + GAME_1064, gSceneStateTable_083CCAC0[game[GAME_STATE]].tilemap, 0x60, 0x20, 0, 0, 0x0600E000, 0);
      dma3_copy_tilemap(game + GAME_1064);
      *((vu16 *) (&gUnk_02000008)) = 0x1C03;
      *((vu16 *) 0x02000000) |= 0x100;
      *((u16 *) (game + GAME_FLAGS)) |= 4;
      obj->state = 0;
      break;

    case 10:
      if ((*((void **) (game + GAME_1CA8))) != 0)
    {
      window_destroy(*((void **) (game + GAME_1CA8)), 3);
    }
      *((void **) (game + GAME_1CA8)) = 0;
      obj->counter = 0;
      ((struct IrisWindow *) gUnk_03001014)->size = 0;
      REG_IME = 0;
      gUnk_02000004 &= 0xFFEF;
      REG_IE &= 0xFFFD;
      REG_IF |= 2;
      REG_IME = 1;
      set_irq_callback(4, hblank_iris_window);
      REG_IME = 0;
      gUnk_02000004 |= 0x10;
      REG_IE |= 2;
      REG_IF |= 2;
      REG_IME = 1;
      obj->state = 0xB;
      break;

    case 11:
      ((struct IrisWindow *) gUnk_03001014)->size = obj->counter >> 8;
      obj->counter += 0x200;
      if (obj->counter <= 0x5000)
    {
      break;
    }
      game_var_write(0x1D, 0);
      skip = gGameMode[1] & 0x80;
      if (skip)
    {
      p = (vu16 *) gUnk_02000050;
      *p = 0;
      p += 2;
      *p = 0;
    }
    else
    {
      p = (vu16 *) gUnk_02000050;
      *p = 0xDF;
      REG_BLDCNT = *p;
      p += 2;
      *p = 0x1F;
      REG_BLDY = *p;
      gUnk_02000080 = skip;
    }
      obj->sub->fn0C(((u8 *) obj) + obj->sub->offset8, 3);
      return 0;

  }

  return 1;
}
END_NONMATCH

NONMATCH("asm/code_08155E7C/obj_step_ddf00.s", void obj_step_ddf00(void))
{}
END_NONMATCH
