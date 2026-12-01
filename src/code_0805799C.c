#include "global.h"

struct SceneObj
{
    u8 filler0[0x18];
    u8 *unk18;             /* class pointer, gSceneStepClass once freed (scene_step_free) */
    u8 filler1C[0x3C - 0x1C];
    void *unk3C;           /* child task, removed with kind 3 before the object itself */
};

struct MapObj
{
    u8 filler0[0x18];
          void *unk18; /* class pointer, gMapObjClass once released */
      u8 filler1C[0x94 - 0x1C];
      void *unk94; /* heap buffers freed by obj_release_parts (unk94-unkA8) */
    void *unk98;
    void *unk9C;
    void *unkA0;
    void *unkA4;
    void *unkA8;
    u8 fillerAC[0xB8 - 0xAC];
    void *unkB8;
};

/* Task holding a number as decimal digits (set_obj_digits), most significant digit first. */
struct DigitsObj
{
    u8 filler0[0x14];
    u8 *parent;
    u8 *vtable;        /* gObjDigitsClass */
    u8 digits[6];      /* a 6-digit number */
    u8 smallDigits[2]; /* a 2-digit number */
};

/* One entry of the OAM list built each frame: attributes, sort key, next entry. */
struct OamNode
{
    u16 attr0;
    u16 attr1;
    u16 attr2;
    u16 attr3;
    u32 key;
    u32 unkC;
    struct OamNode *next;
};

struct ObjLists
{
    u8 filler0[0x38];
    struct OamNode *oamCur;
    u32 root;
};

extern const s16 gUnitMarkerTopY[];
extern const s16 gUnitMarkerBottomY[];

struct TrackObj
{
    u8 filler0[0x1E];
    u16 selector;
    u8 filler20[0x36 - 0x20];
    u16 widthPx[2];
    u8 filler3A[0x3C - 0x3A];
    u16 heightPx[2];
    u8 filler40[0x42 - 0x40];
    u16 mapCols[2];
    u8 filler46[0x48 - 0x46];
    u16 mapRows[2];
    u8 filler4C[0x4E - 0x4C];
    u16 posA[2];
    s16 camX;
    u16 posB[2];
    s16 camY;
    u16 dstA[2];
    s16 velX;
    u16 dstB[2];
    s16 velY;
    s16 stepA[2];
    u16 deltaX;
    s16 stepB[2];
    u16 deltaY;
    u16 baseA[2];
    u8 filler76[0x78 - 0x76];
    u16 baseB[2];
    u8 filler7C[0x7E - 0x7C];
    s16 scaleA[2];
    u8 filler82[0x84 - 0x82];
    s16 scaleB[2];
    u8 filler88[0x8A - 0x88];
    u8 flags[2];
    u8 filler8C;
    u8 phase[2];
    u8 filler8F;
    u8 rate[2];
};

struct MapStateScroll
{
    u8 filler0[0xC];
    u16 scroll;
};

/* gUnk_03000DD0 (the area entry map_obj_draw_load_map_state copies) as map_obj_start reads it. */
struct AreaLayerCfg
{
    u8 filler0[2];
    u8 layerOrder;  /* bits 5-6: BG priority order */
    u8 filler3[0xC - 3];
    u16 layerMode;  /* per layer: follow/wrap flags, parallax rates */
    u8 fillerE[0x12 - 0xE];
    u16 layerOfs;   /* per layer: start offset (sign + 3 bits) */
};

extern u8 gSceneChildClass[];
extern u8 gMapSceneClass[];
extern u8 gObjDigitsClass[];
extern u8 gMapObjClass[];
extern void *gUnk_03000DA0;
extern u8 gUnk_02000080[];
void obj_stop_line_scroll(u8 *obj);
void dma_cancel_request(u32 addr);
void heap_free_a(void *p);
void heap_free_b(void *p);
void frame_update(void);
extern u8 gSceneStepClass[];
extern u8 gSys[];
extern struct ObjLists gUnk_0203FFB8;
extern u32 (*gUnk_03000D48)();
extern u32 (*gUnk_03000D4C)();
void task_insert(void *node, u8 kind);
void task_remove(void *node, u32 kind);
void run_pending_obj_callbacks(void);
void obj_list_pass_0a8c(void);
extern u8 gUnk_03000DD0[];
extern u8 gUnk_0203FFF8[];
void set_irq_callback(u32 kind, void *cb);
u8 *ptr_03000ffc_plus_1ff8(void);
u32 eeprom_save_slots(void *rec, u32 mode);
extern const u8 gColumnTable[];
extern s16 gWaveX[];
extern s16 gWaveY[];
void scroll_map_slot(struct TrackObj *obj, u32 slot, s16 a, s16 b);
void redraw_metatile_column(struct TrackObj *obj, u16 slot, s16 col, s16 row);
void redraw_metatile_row(struct TrackObj *obj, u16 slot, s16 col, s16 row);
void redraw_map_row(struct TrackObj *obj, u16 slot, s16 col, s16 row, s16 dstCol, s16 dstRow);
void redraw_map_column(struct TrackObj *obj, u16 slot, s16 col, s16 row, s16 dstCol, s16 dstRow);
void *heap_alloc(u32 size, u32 mode, const u8 *tag, u32 flags);
void cpu_fast_set(const void *src, void *dst, u32 control);
extern const u8 gHeapTagObjBgLayers[];
extern u8 gUnk_0200000A[];
/* gTblMapLayers, per map: the indices into gLayerSets of its layers 1 and 2 */
struct MapLayerPair
{
    u16 layer1;
    u16 layer2;
};
extern const u16 gTblMapLayers[];
extern const u32 gLayerSets[];
extern const u32 gLayer3Sets[];
/* gLayer3Table, per map variant: its change list and the index into gLayer3Sets of its layer 3 */
struct Layer3Info
{
    const void *list;
    u16 set;
};
extern const struct Layer3Info gLayer3Table[];
extern const u8 gLayouts[];

/* The map object's layer sizes as load_map_layout fills them (struct MetatileMapObj below). */
struct MapLayers
{
    u8 filler0[0x18];
    const u8 *desc;  /* gMapObjClass */
    u16 phase;
    u16 selector;
    u8 filler20[0x22 - 0x20];
    u16 startX;      /* camera position given to map_obj_start */
    u16 startY;
    u16 lastMapCols; /* mapCols of the last layer load_map_layout loaded */
    u16 lastMapRows;
    u16 stride[3];  /* metatiles per map row of each layer (mapCols rounded up to 4) */
    u16 rows[3];    /* mapRows, cut to 8 bits */
    u16 pixelW[3];  /* mapCols * 16 */
    u16 pixelH[3];  /* mapRows * 16 */
    u16 mapCols[3]; /* map width in metatiles */
    u16 mapRows[3]; /* map height in metatiles */
    s16 scrollX[3]; /* each layer's camera position in pixels */
    s16 scrollY[3];
    s16 targetX[3];
    s16 targetY[3];
    s16 stepX[3];
    s16 stepY[3];
    u16 baseX[3];    /* layer offset: scrollX = (targetX[2] * scaleX >> 2) + baseX */
    u16 baseY[3];
    s16 scaleX[3];   /* parallax factor, 4 = 1:1 */
    s16 scaleY[3];
    u8 layerFlags[3]; /* bit 7: follows the camera directly, bit 6: the layer wraps around */
    u8 filler8D[0x90 - 0x8D];
    u8 rate[3];
    u8 filler93;
    void *buf94;
    u16 *tilemap;
    void *buf9C;
    void *bufA0;
    void *bufA4;
    void *bufA8;
    u8 fillerAC[0x578 - 0xAC];
    u8 flag578;
    u8 redrawn579;
    u8 filler57A[0x57C - 0x57A];
    void *extra57C;
};

/* The map object as map_obj_slots_obj_state_step steps it (struct MapLoaderObj in code_0805AF28.c). */
struct MapLoaderObj
{
    u8 filler0[0x1C];
    s16 phase;
    u8 filler1E[0x94 - 0x1E];
    void *bgBuf;      /* DMAed to BG VRAM while layer3Flag579 is set */
    u8 filler98[0xA4 - 0x98];
    void *tileBuf;    /* copied to character VRAM by the load phases */
    u8 fillerA8[0x578 - 0xA8];
    u8 flag578;
    u8 layer3Flag579;
    u8 filler57A[0x584 - 0x57A];
    u8 displayFlag584;
    u8 filler585[0x599 - 0x585];
    u8 layer3Flag599;
};

NONMATCH("asm/code_0805799C/oam_draw_unit_markers.s", void oam_draw_unit_markers(struct DigitsObj *obj))
{
  int new_var;
  u8 *parent = obj->parent;
  u8 *sys;
  u32 oam;
  u8 **unitp;
  struct OamNode *node;
  s32 i;
  s32 j;
  s32 y;
  obj_list_pass_0a8c();
  sys = gSys;
  oam = *((u32 *) (sys + 0x880));
  if (((u8) ((*((u8 **) (parent + 0xDC)))[0x21] - 3)) <= 2)
  {
    unitp = (u8 **) (parent + 0xDC);
    node = gUnk_0203FFB8.oamCur;
    y = gUnitMarkerTopY[(*unitp)[0x22] - 10] - 0x22;
    for (i = 0; i < 6; i++)
    {
      node->attr1 = (j = (i * 7) + 0x2B);
      node->attr0 = y;
      node->attr2 = (obj->digits[i] + 0x2C) | 0x2400;
      if (node != 0)
      {
      }
      node->attr3 = 0;
      node->key = 0x40000000;
      node = node->next;
    }

    new_var = gUnitMarkerBottomY[(*unitp)[0x22] - 10] - 0x15;
    y = new_var;
    for (j = 0; j < 2; j++)
    {
      node->attr0 = y;
      node->attr1 = (j * 7) + 0x40;
      node->attr2 = (obj->smallDigits[j] + 0x2C) | 0x2400;
      node->attr3 = 0;
      node->key = 0x40000000;
      node = node->next;
    }

    gUnk_0203FFB8.oamCur = node;
  }
  gUnk_03000D48(gUnk_0203FFB8.root, gUnk_0203FFB8.root + 0xA14);
  oam = gUnk_03000D4C(gUnk_0203FFB8.root, oam);
  i = 0x880;
  sys = gSys;
  *((u32 *) (sys + i)) = oam;
}
END_NONMATCH

/* Starts a digits task (struct DigitsObj, priority kind) showing `value` as 6 decimal digits and
   `small` as 2, most significant digit first; higher digits are dropped. The map scene fills one
   from the save. The digits are written by byte offset: field access changes the code. */
u8 *set_obj_digits(u8 *obj, u8 kind, u32 unusedTag, u32 value, u8 small)
{
    s32 i;
    u8 *tens;

    task_insert(obj, kind);
    ((struct DigitsObj *)obj)->vtable = gObjDigitsClass;
    for (i = 0; i < 6; i++)
    {
        obj[0x21 - i] = value % 10; /* digits[5 - i], from the last digit up */
        value /= 10;
    }
    tens = obj + 0x22;              /* smallDigits[0] */
    obj[0x23] = small % 10;         /* smallDigits[1] */
    *tens = (u8)(small / 10) % 10;
    return obj;
}

/* Tears the map scene down: stops DMA0 and the line IRQ callback, removes the scene's child task
 * (unkB8), frees the scene's buffer (gUnk_03000DA0), resets the backdrop colour to white, sets the
 * system flag bit that asks for a palette update, marks the system state, and removes the object
 * from its task list. */
void map_scene_free(struct MapObj *obj, u32 kind)
{
    vu16 *dma0;
    u8 *sys;
    u32 bits;
    u16 zero;
    u16 oldFlags;

    obj->unk18 = gMapSceneClass;
    dma0 = (vu16 *)REG_ADDR_DMA0SAD;
    dma0[5] = dma0[5] & 0xC5FF;
    dma0[5] = dma0[5] & 0x7FFF;
    (void)dma0[5];
    set_irq_callback(2, NULL);
    if (obj->unkB8 != NULL)
    {
        task_remove(obj->unkB8, 3);
    }
    heap_free_b(gUnk_03000DA0);
    run_pending_obj_callbacks();
    *(u16 *)gUnk_02000080 = 0x7FFF;
    sys = gSys;
    oldFlags = *(u16 *)(sys + 2);
    bits = 1;
    zero = 0;
    bits |= oldFlags;
    *(u16 *)(sys + 2) = bits;
    *(u16 *)0x02000000 = zero;
    sys[0x31] = 2;
    frame_update();
    task_remove(obj, kind);
}

/* Builds this frame's OAM entries from the object list and stores the end of the list in the
   OAM write pointer (gSys + 0x880), which the next vblank DMA uses. */
void flip_oam_buffer(void)
{
    u8 *sys = gSys;
    u32 *oamWritePtr = (u32 *)(sys + 0x880);
    u32 oam = *oamWritePtr;

    obj_list_pass_0a8c();
    gUnk_03000D48(gUnk_0203FFB8.root, gUnk_0203FFB8.root + 0xA14);
    oam = gUnk_03000D4C(gUnk_0203FFB8.root, oam);
    *oamWritePtr = oam;
}

/* Frees a scene step object: switches its class to gSceneStepClass, runs the pending object
 * callbacks, removes the child task if it has one, then removes the object's own task. */
void scene_step_free(struct SceneObj *scene, u32 kind)
{
    scene->unk18 = gSceneStepClass;
    run_pending_obj_callbacks();
    if (scene->unk3C != NULL)
    {
        task_remove(scene->unk3C, 3);
    }
    task_remove(scene, kind);
}

/* Inserts a scene child task at the given priority and sets its class pointer to gSceneChildClass. */
struct SceneObj *scene_child_init(struct SceneObj *obj, u8 prio)
{
    task_insert(obj, prio);
    obj->unk18 = gSceneChildClass;
    return obj;
}

/* Serial IRQ callback (slot 1): loads the idle word 0xFEFE into the multi-play send register for the next exchange. */
void sio_send_callback(void)
{
    REG_SIOMLT_SEND = 0xFEFE;
}

/* Resets the serial port: masks the serial interrupt (IE bit 7) while it clears its pending flag
   (IF bit 7), then starts the port in multi-player mode with the serial IRQ enabled. */
void sio_reset_and_ack(void)
{
    REG_IME = 0;
    REG_IE = REG_IE & 0xFF7F;
    REG_IF = REG_IF | 0x80;
    REG_IME = 1;
    REG_IME = 0;
    REG_SIOCNT = 0x2003;
    REG_IME = 1;
}

/* Sets up the GBA multi-play link: the send callback on IRQ slot 1, multi mode at 115200 bps with
   the serial interrupt on, the idle send word, then the serial IRQ enabled and any stale flag cleared. */
void sio_multi_setup(void)
{
    set_irq_callback(1, sio_send_callback);
    REG_IME = 0;
    REG_RCNT = 0;
    REG_SIOCNT = SIO_MULTI_MODE;
    REG_SIOCNT = REG_SIOCNT | SIO_IRQ_ENABLE | SIO_115200_BPS;
    REG_SIOMLT_SEND = 0xFEFE;
    REG_IME = 1;
    REG_IME = 0;
    REG_IE = REG_IE | 0x80;
    REG_IF = REG_IF | 0x80;
    REG_IME = 1;
}

/* Copies the reset-surviving counter (gUnk_0203FFF8, 20000 and 3 at start-up) into the EEPROM reset record when
   it is higher, and saves the EEPROM if anything changed. On a successful save the record is reset to 20000 and 3
   in both places. Returns 1 when nothing changed, else the save result. */
u32 check_warm_reset_counter(void)
{
    u8 *save;
    u8 *fresh;
    u32 savedCount;
    u8 savedFlag;
    u32 changed;
    u8 result;

    save = ptr_03000ffc_plus_1ff8();
    savedCount = *(u32 *)save;
    savedFlag = save[4];
    changed = 0;
    if (*(u32 *)gUnk_0203FFF8 > savedCount)
    {
        changed = 1;
        *(u32 *)save = *(u32 *)gUnk_0203FFF8;
    }
    if (gUnk_0203FFF8[4] > savedFlag)
    {
        changed = 1;
        save[4] = gUnk_0203FFF8[4];
    }
    if (changed != 0)
    {
        result = (u8)eeprom_save_slots(save, 0);
        if (result == 0)
        {
            fresh = ptr_03000ffc_plus_1ff8();
            *(u32 *)fresh = 0x4E20;
            fresh[4] = 3;
            *(u32 *)gUnk_0203FFF8 = 0x4E20;
            gUnk_0203FFF8[4] = fresh[4];
        }
        return result;
    }
    return 1;
}

extern const u8 gMapObjBuf94Tag[];
extern const u8 gMapObjBuf98Tag[];
extern const u8 gMapObjBufA8Tag[];
extern const u8 gMapObjBuf9cTag[];
extern const u8 gMapObjBufA0Tag[];
void map_obj_draw_load_map_state(void *obj, u16 cfg);
NONMATCH("asm/code_0805799C/map_obj_start.s", struct MapLayers *map_obj_start(struct MapLayers *obj, u8 kind, u32 data, u16 selector, u16 x, u16 y, void *extra))
{
  void **buf94;
  void **buf98;
  void **bufA8;
  void **buf9C;
  void **bufA0;
  void **bufA4;
  u32 zero;
  s16 i;
  u16 ofs;
  u8 layerOrder;
  u16 bg1Priority;
  u16 bg2Priority;
  u16 bg3Priority;
  task_insert(obj, kind);
  obj->desc = gMapObjClass;
  obj->extra57C = extra;
  obj->phase = 0xFFFB;
  obj->selector = selector;
  obj->startX = x;
  obj->startY = y;
  buf94 = &obj->buf94;
  *buf94 = heap_alloc(0x3000, 1, gMapObjBuf94Tag, 0);
  buf98 = (void **) (&obj->tilemap);
  *buf98 = heap_alloc(0x3000, 1, gMapObjBuf98Tag, 0);
  bufA8 = &obj->bufA8;
  *bufA8 = heap_alloc(0x2800, 1, gMapObjBufA8Tag, 0);
  buf9C = &obj->buf9C;
  *buf9C = heap_alloc(0x1000, 1, gMapObjBuf9cTag, 0);
  bufA0 = &obj->bufA0;
  *bufA0 = heap_alloc(0x400, 1, gMapObjBufA0Tag, 0);
  bufA4 = &obj->bufA4;
  *bufA4 = heap_alloc(0x2000, 1, gHeapTagObjBgLayers, 0);
  zero = 0;
  cpu_fast_set(&zero, *buf94, 0x01000C00);
  zero = 0;
  cpu_fast_set(&zero, *buf98, 0x01000C00);
  zero = 0;
  cpu_fast_set(&zero, *bufA8, 0x01000A00);
  zero = 0;
  cpu_fast_set(&zero, *buf9C, 0x01000400);
  zero = 0;
  cpu_fast_set(&zero, *bufA0, 0x01000100);
  zero = 0;
  cpu_fast_set(&zero, *bufA4, 0x01000800);
  map_obj_draw_load_map_state(obj, obj->selector & 0x7FFF);
  obj->baseX[2] = 0;
  obj->baseY[2] = 0;
  obj->layerFlags[2] = 0;
  if (((struct AreaLayerCfg *) gUnk_03000DD0)->layerOfs & 0x80)
  {
    obj->baseX[1] = (-((((struct AreaLayerCfg *) gUnk_03000DD0)->layerOfs & 0x70) >> 4)) * 480;
  }
  else
  {
    obj->baseX[1] = (((((struct AreaLayerCfg *) gUnk_03000DD0)->layerOfs & 0x70) >> 3) >> 1) * 480;
  }
  ofs = ((struct AreaLayerCfg *) gUnk_03000DD0)->layerOfs;
  obj->baseY[1] = ((ofs & 8) ? (-(ofs & 7)) : (ofs & 7)) * 320;
  obj->layerFlags[1] = 0;
  if ((((struct AreaLayerCfg *) gUnk_03000DD0)->layerMode & 0x3000) == 0x1000)
  {
    obj->layerFlags[1] = (((struct AreaLayerCfg *) gUnk_03000DD0)->layerMode & 7) | 0x80;
  }
  if (((struct AreaLayerCfg *) gUnk_03000DD0)->layerMode & 0x400)
  {
    obj->layerFlags[1] |= 0x40;
  }
  if (((struct AreaLayerCfg *) gUnk_03000DD0)->layerOfs & 0x8000)
  {
    obj->baseX[0] = (-((((struct AreaLayerCfg *) gUnk_03000DD0)->layerOfs & 0x7000) >> 12)) * 480;
  }
  else
  {
    obj->baseX[0] = ((((struct AreaLayerCfg *) gUnk_03000DD0)->layerOfs & 0x7000) >> 12) * 480;
  }
  ofs = ((struct AreaLayerCfg *) gUnk_03000DD0)->layerOfs;
  obj->baseY[0] = ((ofs & 0x800) ? (-((ofs & 0x700) >> 8)) : ((ofs & 0x700) >> 8)) * 320;
  obj->layerFlags[0] = 0;
  if ((((struct AreaLayerCfg *) gUnk_03000DD0)->layerMode & 0xC000) == 0x4000)
  {
    obj->layerFlags[0] = ((((struct AreaLayerCfg *) gUnk_03000DD0)->layerMode & 0x38) >> 3) | 0x80;
  }
  if (((struct AreaLayerCfg *) gUnk_03000DD0)->layerMode & 0x800)
  {
    obj->layerFlags[0] |= 0x40;
  }
  obj->scaleY[2] = 4;
  obj->scaleX[2] = 4;
  switch (((struct AreaLayerCfg *) gUnk_03000DD0)->layerMode & 0x300)
  {
    case 0:
      obj->scaleX[0] = 4;
      obj->scaleY[0] = 4;
      obj->rate[0] = 4;
      break;
    case 0x100:
      obj->scaleX[0] = 1;
      obj->scaleY[0] = 1;
      obj->rate[0] = 1;
      break;
    case 0x200:
      obj->scaleX[0] = 2;
      obj->scaleY[0] = 2;
      obj->rate[0] = 2;
      break;
    case 0x300:
      obj->scaleX[0] = 8;
      obj->scaleY[0] = 8;
      obj->rate[0] = 8;
      break;
  }
  if ((((struct AreaLayerCfg *) gUnk_03000DD0)->layerMode & 0x38) == 8)
  {
    obj->scaleY[0] = 4;
  }
  else
    if ((((struct AreaLayerCfg *) gUnk_03000DD0)->layerMode & 0x38) == 0x10)
  {
    obj->scaleX[0] = 4;
  }
  switch (((struct AreaLayerCfg *) gUnk_03000DD0)->layerMode & 0xC0)
  {
    case 0:
      obj->scaleX[1] = 4;
      obj->scaleY[1] = 4;
      obj->rate[1] = 4;
      break;
    case 0x40:
      obj->scaleX[1] = 1;
      obj->scaleY[1] = 1;
      obj->rate[1] = 1;
      break;
    case 0x80:
      obj->scaleX[1] = 2;
      obj->scaleY[1] = 2;
      obj->rate[1] = 2;
      break;
    case 0xC0:
      obj->scaleX[1] = 8;
      obj->scaleY[1] = 8;
      obj->rate[1] = 8;
      break;
  }
  if ((((struct AreaLayerCfg *) gUnk_03000DD0)->layerMode & 7) == 1)
  {
    obj->scaleY[1] = 4;
  }
  else
    if ((((struct AreaLayerCfg *) gUnk_03000DD0)->layerMode & 7) == 2)
  {
    obj->scaleX[1] = 4;
  }
  for (i = 2; i >= 0; i--)
  {
    if ((i != 2) && (!(obj->layerFlags[i] & 0x80)))
    {
      obj->scrollX[i] = obj->baseX[i] + ((obj->targetX[2] * obj->scaleX[i]) >> 2);
      obj->scrollY[i] = obj->baseY[i] + ((obj->targetY[2] * obj->scaleY[i]) >> 2);
      if (obj->scrollX[i] < 0)
      {
        obj->scrollX[i] = 0;
      }
      else
        if (obj->scrollX[i] > (obj->pixelW[i] - 240))
      {
        obj->scrollX[i] = obj->pixelW[i] - 240;
      }
      if (obj->scrollY[i] < 0)
      {
        obj->scrollY[i] = 0;
      }
      else
        if (obj->scrollY[i] > (obj->pixelH[i] - 160))
      {
        obj->scrollY[i] = obj->pixelH[i] - 160;
      }
      obj->targetX[i] = obj->scrollX[i];
      obj->targetY[i] = obj->scrollY[i];
    }
    else
    {
      obj->scrollX[i] = obj->startX;
      obj->scrollY[i] = obj->startY;
      obj->targetX[i] = obj->startX;
      obj->targetY[i] = obj->startY;
    }
    obj->stepX[i] = 0;
    obj->stepY[i] = 0;
  }
  layerOrder = ((struct AreaLayerCfg *) gUnk_03000DD0)->layerOrder & 0x60;
  bg1Priority = 0;
  bg2Priority = 0;
  bg3Priority = 0;
  switch (layerOrder)
  {
    case 0:
      bg1Priority = 1;
      bg2Priority = 2;
      bg3Priority = 3;
      break;
    case 0x20:
      bg1Priority = 1;
      bg2Priority = 3;
      bg3Priority = 2;
      break;
    case 0x40:
      bg1Priority = 2;
      bg2Priority = 3;
      bg3Priority = 1;
      break;
  }
  {
    register vu16 *bgCnt asm("r1") = (vu16 *) gUnk_0200000A;
    *(bgCnt++) = bg1Priority | ((BGCNT_TXT512x256 | BGCNT_SCREENBASE(0)) | BGCNT_CHARBASE(1));
    *(bgCnt++) = bg2Priority | ((BGCNT_TXT512x256 | BGCNT_SCREENBASE(2)) | BGCNT_CHARBASE(1));
    *bgCnt = bg3Priority | ((BGCNT_TXT512x256 | BGCNT_SCREENBASE(4)) | BGCNT_CHARBASE(1));
  }
  obj->flag578 = 0;
  return obj;
}
END_NONMATCH


/* Releases a map object: resets its class, stops its line scroll if one runs, cancels its
 * pending VRAM DMA, frees the six heap buffers it owns and removes its task. */
void obj_release_parts(struct MapObj *obj, u32 mode)
{
    obj->unk18 = gMapObjClass;
    if (((u8 *)obj)[0x584] != 0)
    {
        obj_stop_line_scroll((u8 *)obj);
    }
    dma_cancel_request(0x06000000);
    if (obj->unkA4 != NULL)
    {
        heap_free_a(obj->unkA4);
    }
    if (obj->unkA0 != NULL)
    {
        heap_free_a(obj->unkA0);
    }
    if (obj->unk9C != NULL)
    {
        heap_free_a(obj->unk9C);
    }
    if (obj->unkA8 != NULL)
    {
        heap_free_a(obj->unkA8);
    }
    if (obj->unk98 != NULL)
    {
        heap_free_a(obj->unk98);
    }
    if (obj->unk94 != NULL)
    {
        heap_free_a(obj->unk94);
    }
    task_remove(obj, mode);
}

/*
 * Sets the map scene's BG layers up: allocates and clears its 8 KiB layer buffer (obj+0xA4) and
 * writes the BG1-BG3 control shadows (gUnk_0200000A, mirrors of REG_BG1CNT..REG_BG3CNT): 512x256
 * text BGs with tiles in char block 1 and maps at screen blocks 0, 2 and 4. Their priorities come
 * from bits 5-6 of the current area entry's byte 2 (gUnk_03000DD0[2]); an unknown order leaves all 0.
 */
void init_obj_bg_layers(u8 *obj)
{
    u32 zero = 0;
    u16 phase = 0xFFFB;
    void **bufSlot;
    void *buf;
    u8 layerOrder;
    u16 bg1Priority;
    u16 bg2Priority;
    u16 bg3Priority;

    *(u16 *)(obj + 0x1C) = phase;
    obj[0x578] = 1;
    bufSlot = (void **)(obj + 0xA4);
    buf = heap_alloc(0x2000, 1, gHeapTagObjBgLayers, 0);
    *bufSlot = buf;
    {
        u32 fill = zero;

        // Fill 0x800 words (8 KiB) with 0.
        cpu_fast_set(&fill, buf, 0x1000800);
    }
    layerOrder = gUnk_03000DD0[2] & 0x60;
    bg1Priority = 0;
    bg2Priority = 0;
    bg3Priority = 0;
    switch (layerOrder)
    {
    case 0:
        bg1Priority = 1;
        bg2Priority = 2;
        bg3Priority = 3;
        break;
    case 0x20:
        bg1Priority = 1;
        bg2Priority = 3;
        bg3Priority = 2;
        break;
    case 0x40:
        bg1Priority = 2;
        bg2Priority = 3;
        bg3Priority = 1;
        break;
    }
    {
        register vu16 *bgCnt asm("r1") = (vu16 *)gUnk_0200000A;

        *bgCnt++ = bg1Priority | (BGCNT_TXT512x256 | BGCNT_SCREENBASE(0) | BGCNT_CHARBASE(1));
        *bgCnt++ = bg2Priority | (BGCNT_TXT512x256 | BGCNT_SCREENBASE(2) | BGCNT_CHARBASE(1));
        *bgCnt = bg3Priority | (BGCNT_TXT512x256 | BGCNT_SCREENBASE(4) | BGCNT_CHARBASE(1));
    }
}

/* Clamps the camera target (x, y) to the map's pixel size, given a 240x160 screen. Stores the
 * scroll step from the current camera position for this layer and returns edge flags:
 * 4 = left, 8 = right, 1 = top, 2 = bottom. */
u8 clamp_camera_to_map(struct TrackObj *obj, s16 target_x, s16 target_y)
{
    s16 cam_x;
    s16 cam_y;
    u8 edge_flags;
    u32 slot;

    cam_x = target_x;
    cam_y = target_y;
    edge_flags = 0;
    slot = 2;
    if (cam_x <= 0)
    {
        cam_x = 0;
        edge_flags = 4;
    }
    else if (cam_x >= obj->widthPx[slot] - 240)
    {
        cam_x = obj->widthPx[slot] - 240;
        edge_flags = 8;
    }
    if (cam_y <= 0)
    {
        cam_y = 0;
        edge_flags |= 1;
    }
    else if (cam_y >= obj->heightPx[slot] - 160)
    {
        cam_y = obj->heightPx[slot] - 160;
        edge_flags |= 2;
    }
    obj->stepA[slot] = cam_x - (s16)obj->posA[slot];
    obj->stepB[slot] = cam_y - (s16)obj->posB[slot];
    return edge_flags;
}

extern const u8 gTbase[];
extern const u8 gLoadList[];
extern u32 gUnk_03000DC0[];
void table_register(void *entry);
void copy_rom_block_fixed_dst();
void obj_reload_map(u8 *obj);
void map_anim2_init();
void map_refresh_entry();
void obj_load_rom_block_a0(u8 *obj);
void obj_blit_tile_rows(u8 *obj);
void map_obj_setup_state_sprites();
void map_check_layer3();
void obj_slots_update(struct TrackObj *obj);
void obj_slots_motion(struct TrackObj *obj);
void map_anim2_update();
void map_entry_step();
void write_scroll_shadows(u8 *obj);
void update_scanline_offsets();
void dma_copy_or_queue(void *src, void *dst, u32 len, u32 unit, u32 flags);
/* One step of the map object's loading state machine: phases 0-3 queue the tile blocks of the
 * current tileset (one per DMA slot at 0x06004000, 0x06006000, 0x06008000), phase 4 sets up the
 * map's sprites, layer and scroll state, and later phases run the per-frame map updates.
 * Finally it copies the BG buffer to VRAM when layer 3 has changed. */
void map_obj_slots_obj_state_step(struct MapLoaderObj *obj)
{
  const u8 *tileGfx;
  const u32 *tileOffsets;
  u8 tileset;
  u32 entry;
  u32 zero;
  u32 i;
  tileGfx = gTbase;
  tileOffsets = (const u32 *) tileGfx;
  tileset = gUnk_03000DD0[3];
  obj->layer3Flag599 = 0;
  switch ((s16) (obj->phase + 5))
  {
    case 0:
      ((u8 *) obj)[0x579] = 1;
      copy_rom_block_fixed_dst(obj);
      zero = 0;
      gUnk_03000DC0[0] = zero;
    {
      register const u8 *list asm("r1") = gLoadList;
 do { i = tileset * 4; entry = *((const u8 *) (i + ((u32) list))); } while (0);
    }
      if (entry != 0xFF)
    {
      gUnk_03000DC0[1] = (u32) (tileGfx + tileOffsets[entry]);
      gUnk_03000DC0[2] = (u32) obj->tileBuf;
      gUnk_03000DC0[3] = zero;
      table_register(gUnk_03000DC0);
    }
      obj->phase++;
      break;

    case 1:
    {
      u32 state = gUnk_03000DC0[0];
      if (state != 0)
      {
        break;
      }
      cpu_fast_set(obj->tileBuf, (void *) 0x06004000, 0x800);
      gUnk_03000DC0[0] = state;
      {
        register const u8 *list asm("r1") = gLoadList;
        i = (tileset * 4) + 1;
        entry = *((const u8 *) (i + ((u32) list)));
      }
      if (entry != 0xFF)
      {
        gUnk_03000DC0[1] = (u32) (tileGfx + tileOffsets[entry]);
        gUnk_03000DC0[2] = (u32) obj->tileBuf;
        gUnk_03000DC0[3] = state;
        table_register(gUnk_03000DC0);
      }
      obj->phase++;
      break;
    }

    case 2:
    {
      u32 state = gUnk_03000DC0[0];
      if (state != 0)
      {
        break;
      }
      cpu_fast_set(obj->tileBuf, (void *) 0x06006000, 0x800);
      gUnk_03000DC0[0] = state;
      {
        register const u8 *list asm("r1") = gLoadList;
        i = (tileset * 4) + 2;
        entry = *((const u8 *) (i + ((u32) list)));
      }
      if (entry != 0xFF)
      {
        gUnk_03000DC0[1] = (u32) (tileGfx + tileOffsets[entry]);
        gUnk_03000DC0[2] = (u32) obj->tileBuf;
        gUnk_03000DC0[3] = state;
        table_register(gUnk_03000DC0);
        obj->phase++;
      }
      else
      {
        obj->phase = -1;
      }
      break;
    }

    case 3:
      if (gUnk_03000DC0[0] != 0)
    {
      break;
    }
      cpu_fast_set(obj->tileBuf, (void *) 0x06008000, 0x800);
      obj->phase++;
      break;

    case 4:
      if (obj->flag578 == 0)
    {
      obj_reload_map((u8 *) obj);
    }
      map_anim2_init(obj);
      map_refresh_entry(obj);
      obj_load_rom_block_a0((u8 *) obj);
      obj_blit_tile_rows((u8 *) obj);
      map_obj_setup_state_sprites(obj);
      map_check_layer3(obj);
      obj->displayFlag584 = 0;
      obj->phase++;
      break;

    default:
      obj_slots_update((struct TrackObj *) obj);
      obj_slots_motion((struct TrackObj *) obj);
      map_anim2_update(obj);
      map_entry_step(obj);
      write_scroll_shadows((u8 *) obj);
      if (obj->displayFlag584 != 0)
    {
      update_scanline_offsets(obj);
    }
      break;

  }

  if (obj->layer3Flag579 != 0)
  {
    dma_copy_or_queue(obj->bgBuf, (void *) 0x06000000, 0x3000, 0x20, 0);
    obj->layer3Flag579 = 0;
  }
}

/* Shifts the object's base position on one map layer (0 or 1) by (dx, dy) pixels, but only when
 * that layer is in scroll mode 2: bits 14-15 of the map scroll word for layer 0, bits 12-13 for
 * layer 1. The x shift goes to baseA[layer] and the y shift to baseB[layer]. */
void offset_obj_pos_by_mode(struct TrackObj *obj, u8 layer, s16 dx, s16 dy)
{
    s16 *pos;

    switch (layer)
    {
    case 0:
        if ((((struct MapStateScroll *)gUnk_03000DD0)->scroll & 0xC000) != 0x8000)
            return;
        pos = &obj->baseA[0];
        *pos = dx + *pos;
        pos += 3;
        *pos = dy + *pos;
        break;
    case 1:
        if ((((struct MapStateScroll *)gUnk_03000DD0)->scroll & 0x3000) != 0x2000)
            return;
        pos = &obj->baseA[1];
        *pos = dx + *pos;
        pos += 3;
        *pos = dy + *pos;
        break;
    }
}

NONMATCH("asm/code_0805799C/obj_slots_update.s", void obj_slots_update(struct TrackObj *obj))
{
  s16 i;
  s16 pos;
  for (i = 2; i >= 0; i--)
  {
    u8 *cols;
    cols = (u8 *) gColumnTable;
    if ((*((u16 *) (cols + (((2 - i) << 1) + (obj->selector << 3))))) != 0xFFFF)
    {
      if (i != 2)
      {
        if (!(obj->flags[i] & 0x80))
        {
          pos = obj->baseA[i] + ((obj->velX * obj->scaleA[i]) >> 2);
          obj->stepA[i] = obj->dstA[i];
          obj->stepA[i] = obj->stepA[i];
          obj->stepA[i] = pos - obj->stepA[i];
          pos = obj->baseB[i] + ((obj->velY * obj->scaleB[i]) >> 2);
          obj->stepB[i] = obj->dstB[i];
          obj->stepB[i] = pos - obj->stepB[i];
        }
        else
        {
          obj->stepA[i] = obj->deltaX;
          obj->stepB[i] = obj->deltaY;
        }
      }
      if ((obj->stepA[i] != 0) || (obj->stepB[i] != 0))
      {
        scroll_map_slot(obj, (u16) i, obj->stepA[i], obj->stepB[i]);
      }
    }
    else
    {
      obj->posA[i] = *((u16 *) (&obj->camX));
      obj->posB[i] = *((u16 *) (&obj->camY));
      obj->dstA[i] = obj->posA[i];
      obj->dstB[i] = obj->posB[i];
    }
  }

  obj->stepA[1] = 0;
  obj->deltaX = 0;
  obj->stepA[0] = 0;
  obj->deltaY = 0;
  obj->stepB[1] = 0;
  obj->stepB[0] = 0;
}
END_NONMATCH

/* Moves each layer of a track object's scroll. A layer with a layout advances its wave
 * (when its flags say it waves) and clears its step; a layer without one snaps its
 * position and destination to the camera. */
void obj_slots_motion(struct TrackObj *obj)
{
    u16 layer;

    for (layer = 0; layer < 2; layer++)
    {
        u8 *columnTable;
        u16 layout;

        columnTable = (u8 *)gColumnTable;
        layout = *(u16 *)(columnTable + (((2 - layer) << 1) + (obj->selector << 3)));

        if (layout != 0xFFFF)
        {
            u8 *stepXs;
            u8 *stepYs;
            s32 wave;
            u32 ofs;

            wave = obj->flags[layer] & 0x80;
            ofs = layer << 1;
            stepXs = (u8 *)obj->stepA;
            stepYs = (u8 *)obj->stepB;
            if (wave != 0)
            {
                obj->phase[layer] += obj->rate[layer];
                *(s16 *)(stepXs + ofs) = gWaveX[obj->flags[layer] & 0xF] * (obj->phase[layer] >> 2);
                *(s16 *)(stepYs + ofs) = gWaveY[obj->flags[layer] & 0xF] * (obj->phase[layer] >> 2);
                if (*(s16 *)(stepXs + ofs) != 0 || *(s16 *)(stepYs + ofs) != 0)
                {
                    scroll_map_slot(obj, layer, *(s16 *)(stepXs + ofs), *(s16 *)(stepYs + ofs));
                    obj->phase[layer] = 0;
                }
            }
            *(s16 *)(stepXs + ofs) = 0;
            *(s16 *)(stepYs + ofs) = 0;
        }
        else
        {
            obj->posA[layer] = *(u16 *)&obj->camX;
            obj->posB[layer] = *(u16 *)&obj->camY;
            obj->dstA[layer] = obj->posA[layer];
            obj->dstB[layer] = obj->posB[layer];
        }
    }
}

/* Computes the scroll position of each of the two layers from the camera: the layer's base plus the
   camera position times its parallax scale (in quarters). X uses camX, Y uses camY. */
void calc_obj_scaled_pos(struct TrackObj *obj)
{
    u16 layer;

    for (layer = 0; layer < 2; layer++)
    {
        obj->posA[layer] = obj->baseA[layer] + ((obj->camX * obj->scaleA[layer]) >> 2);
        obj->posB[layer] = obj->baseB[layer] + ((obj->camY * obj->scaleB[layer]) >> 2);
    }
}

NONMATCH("asm/code_0805799C/load_map_layout.s", void load_map_layout(u8 *obj))
{
    struct MapLayers *m = (struct MapLayers *)obj;
    const u8 *layouts = gLayouts;
    u16 y;
    u16 layer;
    const u16 *entry;
    const u8 *layout;
    s32 w;
    u8 cols;
    u8 rows;
    u16 x;
    u16 j;
    u16 k;
    u16 n;
    u8 flags;
    u16 tile;
    const u8 *columns;

    for (layer = 0; layer <= 2; layer++)
    {
        entry = (const u16 *)(gColumnTable + (((2 - layer) << 1) + (m->selector << 3)));
        if (*entry != 0xFFFF)
        {
            layout = layouts + ((const u32 *)gLayouts)[*entry];
            w = layout[0] * 15;
            if ((w & 3) == 0)
                m->stride[layer] = cols = (w >> 2) << 2;
            else
                m->stride[layer] = cols = ((w >> 2) + 1) << 2;
            m->rows[layer] = rows = layout[1] * 10;
            m->lastMapCols = m->mapCols[layer] = layout[0] * 15;
            m->lastMapRows = m->mapRows[layer] = layout[1] * 10;
            m->pixelW[layer] = layout[0] * 15 * 16;
            m->pixelH[layer] = layout[1] * 10 * 16;
            k = 2;
            n = 0;
            for (y = 0; y < rows; y++)
            {
                for (x = 0; x < cols; x += 4)
                {
                    flags = layout[k++];
                    for (j = 0; j < 4; j++)
                    {
                        tile = ((flags & 0xC0) << 2) | layout[k++];
                        m->tilemap[(layer << 11) + n] = tile;
                        flags <<= 2;
                        n++;
                    }
                }
            }
        }
    }
    for (layer = 0; layer <= 1; layer++)
    {
        columns = gColumnTable;
        if (*(const u16 *)(columns + (((2 - layer) << 1) + (m->selector << 3))) == 0xFFFF)
        {
            m->stride[layer] = m->stride[2];
            m->rows[layer] = m->rows[2];
            m->pixelW[layer] = m->pixelW[2];
            m->pixelH[layer] = m->pixelH[2];
            m->mapCols[layer] = m->mapCols[2];
            m->mapRows[layer] = m->mapRows[2];
        }
    }
}
END_NONMATCH

struct MetatileMapObj;
void draw_metatile_2x2(struct MetatileMapObj *map, u16 layer, s16 col, s16 row, u32 tileArg);

NONMATCH("asm/code_0805799C/redraw_map_columns.s", void redraw_map_columns(struct MapLayers *obj))
{
  u16 layer;
  u16 stride;
  u16 ncols;
  u16 nrows;
  s16 col0;
  s16 row0;
  s16 new_var;
  s16 x;
  s16 y;
  s16 col;
  s16 row;
  s32 edge;
  const u8 *columns;
  obj->redrawn579 = 1;
  for (layer = 0; layer <= 2; layer++)
  {
    columns = gColumnTable;
    if ((*((const u16 *) (columns + (((2 - layer) << 1) + (obj->selector << 3))))) == 0xFFFF)
    {
      continue;
    }
    if (obj->layerFlags[layer] & 0x40)
    {
      stride = obj->stride[layer];
      col0 = (obj->scrollX[layer] >> 4) - 1;
      new_var = obj->scrollY[layer] >> 4;
      row0 = new_var - 1;
      ncols = 18;
      nrows = 13;
      for (y = 0; y < nrows; y++)
      {
        for (x = 0; x < ncols; x++)
        {
          col = x + col0;
          row = y + row0;
          while (col < 0)
          {
            col += obj->mapCols[layer];
          }

          while (row < 0)
          {
            row += obj->mapRows[layer];
          }

          col = col % obj->mapCols[layer];
          row = row % obj->mapRows[layer];
          draw_metatile_2x2((struct MetatileMapObj *) obj, layer, col0 + x, row0 + y, obj->tilemap[((layer << 11) + (row * stride)) + col]);
        }

      }

    }
    else
    {
      stride = obj->stride[layer];
      col0 = (obj->scrollX[layer] >> 4) - 1;
      row0 = (obj->scrollY[layer] >> 4) - 1;
      ncols = 18;
      nrows = 13;
      edge = obj->scrollX[layer] >> 4;
      if (edge == 0)
      {
        ncols = 17;
        col0++;
      }
      if ((edge + 15) > obj->mapCols[layer])
      {
        ncols--;
      }
      edge = obj->scrollY[layer] >> 4;
      if (edge == 0)
      {
        nrows = 12;
        row0++;
      }
      if ((edge + 10) > obj->mapRows[layer])
      {
        ncols--;
      }
      for (y = 0; y < nrows; y++)
      {
        for (x = 0; x < ncols; x++)
        {
          draw_metatile_2x2((struct MetatileMapObj *) obj, layer, x + col0, row0 + y, obj->tilemap[(((layer << 11) + ((y + row0) * stride)) + x) + col0]);
        }

      }

    }
  }

}
END_NONMATCH

/* Copies the current map's tile layers into the map object's buffer (unkA8): layer 1 and layer 2 (0x800 entries
 * each), then layer 3 (0x400 entries) when the area has a layer 3 variant. The layer sets come from the area entry. */
void load_map_tilemap_layers(struct MapObj *obj)
{
    u16 i;
    u8 map;
    const u8 *base;
    const u32 *sets;
    const struct MapLayerPair *layers;
    const u16 *src;
    u8 variant;

    base = (const u8 *)gLayerSets;
    sets = gLayerSets;
    map = gUnk_03000DD0[4];
    layers = (const struct MapLayerPair *)gTblMapLayers;
    src = (const u16 *)(base + sets[layers[map].layer1]);
    for (i = 0; i <= 0x7FF; i++)
    {
        ((u16 *)obj->unkA8)[i] = src[i];
    }
    src = (const u16 *)(base + sets[((const struct MapLayerPair *)gTblMapLayers)[map].layer2]);
    for (i = 0; i <= 0x7FF; i++)
    {
        ((u16 *)obj->unkA8)[0x800 + i] = src[i];
    }
    variant = gUnk_03000DD0[0xA];
    if (variant != 0)
    {
        src = (const u16 *)((const u8 *)gLayer3Sets + gLayer3Sets[gLayer3Table[variant].set]);
        for (i = 0; i <= 0x3FF; i++)
        {
            ((u16 *)obj->unkA8)[0x1000 + i] = src[i];
        }
    }
}

struct MetatileMapObj
{
    u8 filler0[0x1E];
    u16 selector;
    u8 filler20[0x94 - 0x20];
    u16 *bgBuf;
    u16 *tilemap;
    u8 filler9C[0xA8 - 0x9C];
    u16 (*metatiles)[4];
};

/*
 * Draws metatile `tile` (4 tilemap entries: top-left, top-right, bottom-left, bottom-right) at
 * metatile column col, row row into BG layer `layer` of the map's tilemap buffer. A layer is
 * 64 x 32 tiles (0x800 entries): two 32 x 32 screen blocks side by side, so bit 4 of col picks the
 * right one (+0x400) and the low 4 bits of col and row the place in it.
 */
void draw_metatile_2x2(struct MetatileMapObj *map, u16 layer, s16 col, s16 row, u32 tileArg)
{
    register u32 y asm("r5") = (u16)row;
    u16 tile = tileArg;
    u16 (*metatiles)[4] = map->metatiles;
    u16 top;
    u16 bottom;

    if ((col & 0x10) == 0)
    {
        int mask = 0xF;
        int base = layer << 11;
        int ym = y & mask;
        top = base + (ym << 6) + ((col & mask) << 1);
        bottom = base + (((ym << 1) + 1) << 5) + ((col & mask) << 1);
    }
    else
    {
        int mask = 0xF;
        int base = layer << 11;
        int ym = y & mask;
        top = base + (ym << 6) + ((col & mask) << 1) + 0x400;
        bottom = base + (((ym << 1) + 1) << 5) + ((col & mask) << 1) + 0x400;
    }
    map->bgBuf[top] = metatiles[tile][0];
    map->bgBuf[top + 1] = metatiles[tile][1];
    map->bgBuf[bottom] = metatiles[tile][2];
    map->bgBuf[bottom + 1] = metatiles[tile][3];
}

NONMATCH("asm/code_0805799C/scroll_map_slot.s", void scroll_map_slot(struct TrackObj *obj, u32 slot, s16 a, s16 b))
{
  u16 idx = slot;
  s16 dx = a;
  s16 dy = b;
  s16 oldRow;
  s16 oldDstCol;
  s16 oldCol;
  s16 oldDstRow;
  s16 newCol;
  s16 newDstRow;
  s16 newDstCol;
  s16 newRow;
  s16 i;
  s16 n;
  u8 wrap;
  s16 *pos;
  wrap = obj->flags[idx] & 0x40;
  if (!wrap)
  {
    oldCol = ((s16) obj->posA[idx]) >> 4;
    oldRow = ((s16) obj->posB[idx]) >> 4;
    obj->posA[idx] = ((s16) obj->posA[idx]) + dx;
    obj->posB[idx] = ((s16) obj->posB[idx]) + dy;
    if (((s16) obj->posA[idx]) < 0)
    {
      obj->posA[idx] = 0;
    }
    else
      if (((s16) obj->posA[idx]) > (obj->widthPx[idx] - 0xF0))
    {
      obj->posA[idx] = obj->widthPx[idx] - 0xF0;
    }
    if (((s16) obj->posB[idx]) < 0)
    {
      obj->posB[idx] = 0;
    }
    else
      if (((s16) obj->posB[idx]) > (obj->heightPx[idx] - 0xA0))
    {
      obj->posB[idx] = obj->heightPx[idx] - 0xA0;
    }
    newCol = ((s16) obj->posA[idx]) >> 4;
    newRow = ((s16) obj->posB[idx]) >> 4;
    if (newCol > oldCol)
    {
      for (i = oldCol + 1; i <= newCol; i++)
      {
        if (i < (obj->mapCols[idx] - 16))
        {
          redraw_metatile_column(obj, idx, i + 16, newRow - 1);
        }
      }

    }
    else
      if (newCol < oldCol)
    {
      for (i = oldCol - 1; i >= newCol; i--)
      {
        if (i > 0)
        {
          redraw_metatile_column(obj, idx, i - 1, newRow - 1);
        }
      }

    }
    if (newRow > oldRow)
    {
      for (i = oldRow + 1; i <= newRow; i++)
      {
        if (i < (obj->mapRows[idx] - 11))
        {
          redraw_metatile_row(obj, idx, newCol - 1, i + 11);
        }
      }

    }
    else
      if (newRow < oldRow)
    {
      for (i = oldRow - 1; i >= newRow; i--)
      {
        if (i > 0)
        {
          redraw_metatile_row(obj, idx, newCol - 1, i - 1);
        }
      }

    }
    obj->dstA[idx] = obj->posA[idx];
    obj->dstB[idx] = obj->posB[idx];
  }
  else
  {
    oldDstCol = ((s16) obj->dstA[idx]) >> 4;
    oldDstRow = ((s16) obj->dstB[idx]) >> 4;
    obj->dstA[idx] = ((s16) obj->dstA[idx]) + dx;
    obj->dstB[idx] = ((s16) obj->dstB[idx]) + dy;
    newDstCol = ((s16) obj->dstA[idx]) >> 4;
    newDstRow = ((s16) obj->dstB[idx]) >> 4;
    oldCol = ((s16) obj->posA[idx]) >> 4;
    oldRow = ((s16) obj->posB[idx]) >> 4;
    obj->posA[idx] = ((s16) obj->posA[idx]) + dx;
    obj->posB[idx] = ((s16) obj->posB[idx]) + dy;
    if (((s16) obj->posA[idx]) < 0)
    {
      obj->posA[idx] += obj->widthPx[idx];
    }
    else
      if (((s16) obj->posA[idx]) >= obj->widthPx[idx])
    {
      obj->posA[idx] -= obj->widthPx[idx];
    }
    if (((s16) obj->posB[idx]) < 0)
    {
      obj->posB[idx] += obj->heightPx[idx];
    }
    else
      if (((s16) obj->posB[idx]) >= obj->heightPx[idx])
    {
      obj->posB[idx] -= obj->heightPx[idx];
    }
    newCol = ((s16) obj->posA[idx]) >> 4;
    newRow = ((s16) obj->posB[idx]) >> 4;
    if ((dx > 0) && (newDstCol != oldDstCol))
    {
      for (i = 0; i < ((dx / 16) + 1); i++)
      {
        redraw_map_column(obj, idx, ((oldCol + 16) + i) % obj->mapCols[idx], newRow - 1, (oldDstCol + 16) + i, newDstRow - 1);
      }

    }
    else
      if ((dx < 0) && (newDstCol != oldDstCol))
    {
      n = -dx;
      for (i = 0; i < ((n / 16) + 1); i++)
      {
        redraw_map_column(obj, idx, ((oldCol - 1) - i) % obj->mapCols[idx], newRow - 1, (oldDstCol - 1) - i, newDstRow - 1);
      }

    }
    if ((dy > 0) && (newDstRow != oldDstRow))
    {
      for (i = 0; i < ((dy / 16) + 1); i++)
      {
        redraw_map_row(obj, idx, newCol - 1, ((oldRow + 11) + i) % obj->mapRows[idx], newDstCol - 1, (oldDstRow + i) + 11);
      }

    }
    else
      if ((dy < 0) && (newDstRow != oldDstRow))
    {
      n = -dy;
      for (i = 0; i < ((n / 16) + 1); i++)
      {
        redraw_map_row(obj, idx, newCol - 1, ((oldRow - 1) - i) % obj->mapRows[idx], newDstCol - 1, (oldDstRow - i) - 1);
      }

    }
  }
}
END_NONMATCH
