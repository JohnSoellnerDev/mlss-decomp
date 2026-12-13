/* agbcc: -fno-builtin */
#include "global.h"
#include "ram_routines.h"

struct ScreenObj
{
    u8 filler0[0x18];
    void *vtable;
    void *child;
    void *menu;
    void *owner;
    u8 filler28[0x8C - 0x28];
    u8 *keys;
    u8 filler90[0xA6 - 0x90];
    u16 unkA6; /* the enabled keys from before menu_obj_open */
    u8 unkA8;  /* the key repeat delay from before menu_obj_open */
    u8 unkA9;  /* the key repeat rate from before menu_obj_open */
    u8 filler[0xC8 - 0xAA];
    void *unkC8;
};

struct SaveMenuKeys
{
    u16 held;
    u16 pressed;
};

struct SaveMenuCursor
{
    u16 x;
    u16 y;
};

/* A sprite a save menu row shows: its object kind and the record and frame to load. */
struct SaveMenuSprite
{
    u16 kind;
    u8 record;
    u8 frame;
    u8 filler4[4];
};

/* The save menu's state (save_menu_update) */
struct SaveMenu
{
    u8 state;
    u8 filler1[0x14 - 0x1];
    void *unk14;
    u8 filler18[0x1C - 0x18];
    void *child;                   /* 0x1C: a MenuChild */
    u8 filler20[0x24 - 0x20];
    void *owner;                   /* 0x24 */
    struct SaveMenuCursor *cursor; /* 0x28 */
    void *unk2C[2];
    void *unk34[2];
    u16 *unk3C;
    u16 *unk40;
    void *unk44;
    void *unk48[5];
    u8 *saveFile;                  /* 0x5C */
    u8 filler60[0x62 - 0x60];
    u8 unk62;
    u8 unk63[2];
    u8 unk65;
    u8 unk66;
    u8 unk67;
    u8 unk68;
    u8 unk69;
    u8 filler6A[0x6C - 0x6A];
    u32 unk6C;
    struct SaveMenuSprite unk70[2];
    u8 filler80[0x82 - 0x80];
    u16 unk82;
    u8 filler84[0x88 - 0x84];
    u8 unk88;
    u8 filler89[0x8C - 0x89];
    struct SaveMenuKeys *keys;     /* 0x8C */
    s32 unk90;
    const u8 *unk94;
    void *unk98;
    s32 unk9C;
    u16 unkA0;
    u16 unkA2;
    u16 unkA4;
    u16 unkA6;                     /* the enabled keys from before menu_obj_open */
    u8 unkA8;                      /* the key repeat delay from before menu_obj_open */
    u8 unkA9;                      /* the key repeat rate from before menu_obj_open */
    u8 rowY[3];                    /* cursor Y of each row */
    u8 row;                        /* 0xAD: bit 7: the confirm box is open */
    u8 choice;                     /* 0xAE: row of the confirm box */
    u8 unkAF;
    u8 unkB0;
    u8 unkB1;
    u8 unkB2;
    u8 unkB3;
    u8 unkB4;
    u8 width2;                     /* 0xB5 */
    u8 width1;                     /* 0xB6 */
    u8 unkB7;
    u8 unkB8;
    u8 fillerB9;
    u16 unkBA;
    u16 unkBC;
    u16 unkBE;
    u16 unkC0[3];
    u8 fillerC6[0xC8 - 0xC6];
    void *unkC8;
};

/* A slot of a MenuChild's vtable: the this-offset and the function. */
struct MenuVtSlot
{
    s16 offset;
    u16 filler2;
    void (*fn)();
};

struct MenuVtbl
{
    u8 filler0[8];
    struct MenuVtSlot step8;
};

extern u32 gUnk_03000D40; /* save/session state bits; bits 2-3: the selected save slot */
extern u16 gUnk_02000040; /* WIN0H shadow */
extern u16 gUnk_02000044; /* WIN0V shadow */
extern u16 gUnk_02000048; /* WININ shadow, then WINOUT */

/* Where the party was when a save slot was written. */
struct SaveSlotArea
{
    u16 entry; /* area entry, see area_table_lookup_081240AC */
    u8 filler2[12 - 2];
};

/* One save slot in the EEPROM image (see code_081233BC.c). */
struct SaveSlot
{
    u8 index;
    u8 sum;
    u8 tag[2];
    u8 flags0 : 3;
    u8 area : 1; /* which of areas[] is current */
    u8 flags4 : 4;
    u8 filler5[3];
    struct SaveSlotArea areas[2];
    u8 filler20[0x6F8 - 0x20];
};

/* The EEPROM save image. */
struct SaveFile
{
    u8 magic[6];
    u8 valid; /* bit n: slot n holds a save */
    u8 unk7;
    u8 filler8[8];
    struct SaveSlot slots[3];
};

/* The area entry the selected save slot was written in. */
static inline u16 save_area_entry(u8 *image)
{
    struct SaveFile *file = (struct SaveFile *)image;
    register u32 bits asm("r2") = gUnk_03000D40 << 28;

    return file->slots[bits >> 30].areas[file->slots[bits >> 30].area].entry;
}

/* Byte i of language track n. */
static inline const u8 *track_at(u8 **tracks, s32 n, s32 i)
{
    return tracks[n] + i;
}

/* Moves *y down a row when the track's byte at p ends a line. */
static inline void track_line_down(const u8 *p, u8 *y)
{
    if (p[0] == 0 && p[-1] == 0xFF)
        *y += 13;
}

struct MenuChild
{
    u8 filler0[0x14];
    void *parent;
    void *vtable;
};

struct SysBits888
{
    u8 bit0 : 1;
    u8 bit1 : 1;
    u8 bit2 : 1;
    u8 bit3 : 1;
    u8 bit4 : 1;
    u8 bit5 : 1;
    u8 bit6 : 1;
    u8 bit7 : 1;
};

struct SysFlags888
{
    u8 filler0[0x888];
    struct SysBits888 bits;
    u8 filler889;
    struct SysBits888 bits88A;
    u8 filler88B;
    struct SysBits888 bits88C;
};

void set_slot_value(u32 id, s32 value);
u32 table_085213b8(u32 index);
u32 area_table_lookup_081240AC(u16 entry);

/* gSys + 0x78: the enabled keys (as in code_0802BD40.c) */
struct SysKeys78
{
    u8 filler0[0x78];
    u16 keyEnable : 10;
};

/* Byte 0x12 of a save menu sprite (create_obj_de4) */
struct SaveMenuSpriteFlags
{
    u8 filler0[0x12];
    u8 b0 : 1;
    u8 b1_2 : 2;
    u8 b3 : 1;
    u8 b4 : 1;
    u8 b5_7 : 3;
    u8 filler13[0x23 - 0x13];
    u8 unk23;
} __attribute__((packed));

extern u16 gUnk_02000008;
extern const u8 gUnk_08A59364[];
extern const u8 gUnpackTag[];
extern const u8 gSaveMenuClass[];
extern const u8 gSaveMenuChildClass[];
extern const u8 gMenuChildTaskTag[];
extern const u8 gMenuChildObjTag[];
extern u8 gUnk_03000388[]; /* key input settings: [8] repeat delay, [9] repeat rate, +0x3C enabled keys */
#define KEY_REPEAT_DELAY 8          /* byte of gUnk_03000388: frames before a held key repeats */
#define KEY_REPEAT_RATE 9           /* byte of gUnk_03000388: frames between repeats */
#define KEY_INPUT_ENABLED_KEYS 0x3C /* u16 offset in gUnk_03000388 */
#define KEYS_ALL 0x3FF              /* all 10 GBA buttons */
extern u8 gSys[];
extern void (*gUnk_03000C84)(const u8 *src, void *dst);

void *heap_alloc_raw(u32 pool, u32 size, const u8 *tag);
void *heap_alloc2(u32 size, u32 pool, const u8 *tag, u8 clear);
void heap_free(void *p);
void heap_free_a(void *p);
void cpu_set(const void *src, void *dst, u32 ctl);
s32 read_varlen_plus1(const u8 *src);
void task_insert(void *node, u8 kind, const void *data);
void task_remove(void *node, u32 kind);
void frame_update(void);
void *menu_obj_init(void *obj, u8 kind, const u8 *tag, u8 flag);
void menu_obj_free(void *obj, u32 flags);
void owner_destroy(void *owner, u32 flags);
void run_pending_obj_callbacks(void);

/* Fills the tiles from (x, y) in pixels, width by height tiles, of a BG map (32 tiles per row).
 * flag 0 clears them to 0; otherwise each tile gets the next number from first. */
void fill_tile_rect(u16 *map, s32 x, s32 y, s32 width, s32 height, u16 firstTile, u8 flag)
{
    u16 tileY;
    u16 tileX;

    x >>= 3;
    y >>= 3;
    width += x;
    height += y;
    tileY = y;
    if (tileY < height)
    {
        do
        {
            s32 nextTileY;
            tileX = x;
            nextTileY = tileY + 1;
            if (tileX < width)
            {
                u16 *rowStart = (u16 *)((u32)(tileY << 6) + (u32)map);
                do
                {
                    if (flag == 0)
                        rowStart[tileX] = flag;
                    else
                        rowStart[tileX] = firstTile++;
                    tileX++;
                } while (tileX < width);
            }
            tileY = nextTileY;
        } while (tileY < height);
    }
}

/* Returns the 32-byte tile number of VRAM address addr within BG0's character block (the block
   selected by bits 2-3 of the BG0CNT shadow), counted from the block's start. */
u32 vram_tile_index(u32 addr)
{
    u32 charBase = (gUnk_02000008 & 0xC) << 12;
    return ((addr - charBase) << 17) >> 22;
}

/* Unpacks the packed data at src into heap memory; the unpacked size comes first (read_varlen_plus1). Without
 * direct, it unpacks into a temporary heap block and copies that to dst with a 32-bit CpuSet, then frees it. With
 * direct, it unpacks into a new heap block that is not handed back, so the caller only gets the size. Returns the
 * unpacked size. */
s32 unpack_to_block(const u8 *src, void *dst, u32 direct)
{
    s32 size = read_varlen_plus1(src);
    if (direct != 0)
    {
        dst = heap_alloc_raw(1, size, gUnpackTag);
        (*gUnk_03000C84)(src, dst);
        return size;
    }
    else
    {
        void *unpacked = heap_alloc_raw(1, size, gUnpackTag);
        (*gUnk_03000C84)(src, unpacked);
        {
            u32 copyBytes = size;
            if (size < 0)
                copyBytes = size + 3;
            cpu_set(unpacked, dst, ((copyBytes << 9) >> 11) | 0x04000000);
        }
        heap_free(unpacked);
    }
    return size;
}

/* Returns the ROM data for entry idx of the offset table gUnk_08A59364 (u32 offsets from the table's
 * start; each entry runs up to the next one). When len_out is given, stores the entry's length. */
u32 rom_table_entry(u32 idx, u32 *len_out)
{
    u32 off = idx << 2;
    u32 base = (u32)gUnk_08A59364;
    u32 entry = *(u32 *)(base + off) + base;
    if (len_out != 0)
    {
        u32 base4 = base + 4;
        *len_out = *(u32 *)(base4 + off) + base - entry;
    }
    return entry;
}

/* Constructor of the save menu: inserts obj as a task, saves the enabled keys and key repeat delay/rate
 * and switches to all keys with repeat 10/8, blanks the display, runs a frame, sets bits 5 and 6 of
 * byte 0x84C of gUnk_03000388, then creates its child task and menu object. screen_obj_free undoes it. */
void *menu_obj_open(struct ScreenObj *obj, u8 kind, void *arg)
{
    u32 enabledKeys;
    u8 *sysFlags;
    struct MenuChild *child;
    void *menuMem;
    void *menu;

    task_insert(obj, kind, arg);
    obj->vtable = (void *)gSaveMenuClass;
    obj->keys = gUnk_03000388;
    enabledKeys = *(u16 *)(gUnk_03000388 + KEY_INPUT_ENABLED_KEYS);
    obj->unkA6 = (enabledKeys << 22) >> 22;
    *(u16 *)(gUnk_03000388 + KEY_INPUT_ENABLED_KEYS) = enabledKeys | KEYS_ALL;
    obj->unkA8 = obj->keys[KEY_REPEAT_DELAY];
    obj->unkA9 = obj->keys[KEY_REPEAT_RATE];
    obj->keys[KEY_REPEAT_DELAY] = 10;
    obj->keys[KEY_REPEAT_RATE] = 8;
    REG_BUF_DISPCNT = 0;
    REG_BUF_BLDCNT = 0;
    frame_update();
    sysFlags = gUnk_03000388 + 0x84C;
    *sysFlags |= 0x20;
    *sysFlags |= 0x40;
    child = heap_alloc2(0x1C, 0, gMenuChildTaskTag, 1);
    task_insert(child, 8, gMenuChildTaskTag);
    child->vtable = (void *)gSaveMenuChildClass;
    obj->child = child;
    menuMem = heap_alloc2(0x5C, 0, gMenuChildObjTag, 1);
    menu = menu_obj_init(menuMem, 8, gMenuChildObjTag, 8);
    obj->menu = menu;
    ((struct MenuChild *)obj->child)->parent = obj;
    return obj;
}

/* Frees a save menu object: resets its class and the window and blend shadows it changed, frees its
 * owner, pending callbacks, heap block (unkC8), child menu and task, then removes it from its task list. */
void screen_obj_free(struct ScreenObj *screen, u32 taskKind)
{
    screen->vtable = (void *)gSaveMenuClass;
    *(u16 *)0x02000000 = 0;
    *(u16 *)0x02000048 = 0;
    *(u16 *)0x0200004A = 0;
    *(u16 *)0x02000050 = 0;
    ((struct SysFlags888 *)gSys)->bits.bit5 = 0;
    ((struct SysFlags888 *)gSys)->bits.bit3 = 0;
    ((struct SysFlags888 *)gSys)->bits.bit6 = 0;
    if (screen->owner != 0)
        owner_destroy(screen->owner, 3);
    run_pending_obj_callbacks();
    if (screen->unkC8 != 0)
        heap_free_a(screen->unkC8);
    if (screen->menu != 0)
        menu_obj_free(screen->menu, 3);
    if (screen->child != 0)
        task_remove(screen->child, 3);
    task_remove(screen, taskKind);
}

extern u8 **gLangTracksB[];
extern u8 *gUnk_03000FFC;
extern u32 gUnk_03000C78;
extern u8 gUnk_03000C80;
extern u16 gUnk_02000080;
extern u16 gUnk_02000012;
extern u16 gUnk_0200000C;
extern u16 gUnk_0200004A;
extern const u8 gSaveMenuTextTag[];
extern const u8 gSaveMenuGfxTag[];
extern const u8 gSaveMenuOwnerTag[];
extern const u8 gTileBlockKeys[];
void *heap_alloc(u32 size, u32 pool, const u8 *tag, u8 clear);
void save_slot_info(void *dst, u8 slot);
void *owner_create(void *owner, u32 prio, const u8 *tag);
u32 owner_init_entry(void *owner, u8 layer, u8 pal, u32 vramAddr, u32 textSize, u32 gfx, u16 bgArg, u32 curWord20, u8 curMid4, u8 keep_slots);
void status_view_redraw(struct SaveMenu *obj);
void *memcpy(void *dst, const void *src, unsigned long n);
void init_obj_09a8(u16 a, u8 b, u8 c, u8 d);
void refresh_hud_tiles(void *tiles);
void screen_setup_sprites(struct SaveMenu *obj);
void sub_0812B68C(struct SaveMenu *obj);
u8 sub_0812B634(struct SaveMenu *obj);
u32 save_menu_update(struct SaveMenu *obj);
void window_state_update(struct SaveMenu *obj);
void set_sound_slot_modes(u8 count, u8 *slots, u8 mode);
u32 eeprom_store_blocks(u16 block, u32 count);
void sound_driver_init(void);
void sound_dma_reset(void);
void sub_0812B658(struct SaveMenu *obj, u32 a);
void dma_stop_and_reset(void);
void sub_0800063C(void);
void set_flags_2_3(void *p);
void save_menu_step(struct SaveMenu *obj)
{
    void *state = obj->unk14;

    switch (obj->state)
    {
    case 0:
    {
        u8 **tracks;
        u8 **tables;
        u32 **fonts;
        u8 *text;
        s32 code;
        s32 font;
        s32 i;

        tracks = gLangTracksB[gSys[0x8C0]];
        obj->saveFile = gUnk_03000FFC;
        obj->unkAF = 0;
        obj->width2 = 0;
        obj->width1 = 0;
        if (((obj->saveFile[6] >> ((gUnk_03000D40 << 28) >> 30)) & 1) == 0)
        {
            obj->unkB0 = 1;
            ((void (*)(u32, void *, u32))gMemRoutines)(0, obj->unk70, 0x1C);
            obj->unkB4 = 0;
        }
        else
        {
            fonts = (u32 **)table_085213b8(3);
            {
                struct SaveFile *file = (struct SaveFile *)obj->saveFile;
                register u32 raw asm("r0") = gUnk_03000D40;
                register u32 bits asm("r3") = raw << 28;

                if (file->slots[bits >> 30].index == 0xFF)
                {
                    tables = gLangTracksB[gSys[0x8C0]];
                    obj->unkB0 = 1;
                    ((void (*)(u32, void *, u32))gMemRoutines)(0, obj->unk70, 0x1C);
                    obj->unk82 = 0xFFFF;
                    text = tables[10];
                }
                else
                {
                    obj->unkB0 = 0;
                    save_slot_info(obj->unk70, bits >> 30);
                    if (obj->unk82 == 0x113)
                        obj->unkAF |= 1;
                    text = (u8 *)area_table_lookup_081240AC(obj->unk82);
                }
            }
            obj->unkB4 = 0;
            if (text != NULL)
            {
                while (*text != 0)
                {
                    do
                    {
                        code = *text++;
                    } while (code == 0xFF);
                    font = 0xFF - code;
                    if (font > 1)
                    {
                        font = 0;
                    }
                    else
                    {
                        if (fonts[font] == 0)
                            continue;
                        code = *text++;
                    }
                    if (font == 0 && code == ' ')
                    {
                        do
                        {
                            obj->unkB4 += 2;
                        } while (0);
                    }
                    else
                    {
                        s32 next = obj->unkB4 + 1;
                        obj->unkB4 = next + ((fonts[font][(code / 8) + 1] >> ((code & 7) << 2)) & 0xF);
                    }
                }
                obj->unkB4 += 2;
            }
        }
        obj->unkB3 = 0;
        obj->row = 0;
        obj->choice = 1;
        obj->unkB1 = 0;
        obj->unk67 = 0;
        obj->unk68 = 0;
        obj->unkBC = 0;
        *(vu16 *)&obj->unkBE &= 0;
        obj->unkB2 = 0;
        obj->unkB7 = 0;
        obj->unkB8 = 0;
        obj->unkBA = 0;
        obj->unk69 = 0;
        obj->unk65 = 0;
        obj->unk66 = 4;
        obj->unkA4 = 0;
        obj->unkC8 = heap_alloc(0x800, 1, gSaveMenuTextTag, 1);
        obj->rowY[0] = 0x2E;
        obj->rowY[1] = 0x3B;
        for (i = 0; track_at(tracks, 0, i)[0] != 0 || track_at(tracks, 0, i)[-1] == 0xFF; i++)
        {
            if (track_at(tracks, 0, i)[0] == 0 && track_at(tracks, 0, i)[-1] == 0xFF)
                obj->rowY[1] += 13;
        }
        obj->rowY[2] = obj->rowY[1] + 13;
        for (i = 0; track_at(tracks, 1, i)[0] != 0 || track_at(tracks, 1, i)[-1] == 0xFF; i++)
        {
            if (track_at(tracks, 1, i)[0] == 0 && track_at(tracks, 1, i)[-1] == 0xFF)
                obj->rowY[2] += 13;
        }
        obj->state = 1;
        break;
    }
    case 1:
    {
        u8 *sys;

        gUnk_03000C78 = 0;
        sys = gSys;
        *(u32 *)(sys + 0x884) = 0;
        obj->unk94 = (const u8 *)rom_table_entry(6, 0);
        obj->unk90 = read_varlen_plus1(obj->unk94);
        obj->unk98 = heap_alloc_raw(1, obj->unk90, gSaveMenuGfxTag);
        gUnk_03000C84(obj->unk94, obj->unk98);
        refresh_hud_tiles(obj->unk98);
        obj->state = 2;
        break;
    }
    case 2:
        cpu_set(obj->unk98, (void *)0x06010400, (obj->unk90 / 4 & 0x1FFFFF) | 0x04000000);
        heap_free(obj->unk98);
        obj->state = 3;
        break;
    case 3:
        init_obj_09a8(obj->unk90 + 0x400, 0, 0, 0);
        obj->state = 4;
        break;
    case 4:
        screen_setup_sprites(obj);
        obj->state = 5;
        break;
    case 5:
    {
        void *owner;

        owner = owner_create(heap_alloc2(0x2C, 0, gSaveMenuOwnerTag, 0), 7, gSaveMenuOwnerTag);
        obj->owner = owner;
        ((struct MenuChild *)owner)->parent = obj;
        ((void (*)(u32, void *, u32))gMemRoutines)(0, (void *)0x06008000, 0x4000);
        obj->unk6C = owner_init_entry(obj->owner, 0, 0xF, 0x06008000, 0x4B00, (u32)obj->unkC8, 0, 0x7000, 0xF, 1);
        obj->unk67 = 3;
        status_view_redraw(obj);
        obj->state = 6;
        break;
    }
    case 6:
        obj->unkA0 = 0;
        obj->unk94 = (const u8 *)rom_table_entry(0x25, 0);
        obj->unk9C = read_varlen_plus1(obj->unk94);
        obj->unk98 = heap_alloc_raw(1, obj->unk9C, gSaveMenuGfxTag);
        gUnk_03000C84(obj->unk94, obj->unk98);
        obj->unk94 = (const u8 *)rom_table_entry(gSys[0x8C0] + 0x26, 0);
        unpack_to_block(obj->unk94, (u8 *)obj->unk98 + 0x1400, 0);
        obj->state = 7;
        break;
    case 7:
        cpu_set(obj->unk98, (void *)(obj->unkA0 + 0x06000000), (obj->unk9C / 4 & 0x1FFFFF) | 0x04000000);
        heap_free(obj->unk98);
        obj->unkA0 += obj->unk9C;
        if (MATH_ROUTINE(s32 (*)(s32, s32), iwram_math_08199424)(obj->unkA0, 0x800) != 0)
            obj->unkA0 = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(obj->unkA0, 0x800) * 0x800 + 0x800;
        obj->state = 8;
        break;
    case 8:
    {
        u8 keys[2];
        s32 i;

        memcpy(keys, gTileBlockKeys + 1, 2);
        for (i = 0; i < 2; i++)
        {
            obj->unk94 = (const u8 *)rom_table_entry(keys[i], 0);
            obj->unkC0[i] = obj->unkA0;
            ((void (*)(u32, void *, u32))gMemRoutines)(0, (void *)(obj->unkA0 + 0x06000000), 0x800);
            obj->unk9C = unpack_to_block(obj->unk94, (void *)(obj->unkA0 + 0x06000000), 0);
            obj->unkA0 += obj->unk9C;
            if (MATH_ROUTINE(s32 (*)(s32, s32), iwram_math_08199424)(obj->unkA0, 0x800) != 0)
                obj->unkA0 = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(obj->unkA0, 0x800) * 0x800 + 0x800;
        }
        obj->unk94 = (const u8 *)rom_table_entry(keys[1], 0);
        obj->unkC0[2] = obj->unkA0;
        ((void (*)(u32, void *, u32))gMemRoutines)(0, (void *)(obj->unkA0 + 0x06000000), 0x800);
        obj->unk9C = unpack_to_block(obj->unk94, (void *)(obj->unkA0 + 0x06000000), 0);
        obj->unkA0 += obj->unk9C;
        if (MATH_ROUTINE(s32 (*)(s32, s32), iwram_math_08199424)(obj->unkA0, 0x800) != 0)
            obj->unkA0 = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(obj->unkA0, 0x800) * 0x800 + 0x800;
        fill_tile_rect((u16 *)(obj->unkC0[2] + 0x06000000), 0xA8, 0x40, 5, 7, 0, 0);
        obj->state = 9;
        break;
    }
    case 9:
    {
        s32 len;

        {
            u8 *sys = gSys;

            if ((sys[0x888] & 6) == 0)
                obj->unk94 = (const u8 *)rom_table_entry(0x2B, (u32 *)&len);
            else
                obj->unk94 = (const u8 *)rom_table_entry(0x2C, (u32 *)&len);
        }
        cpu_set(obj->unk94, (void *)0x02000080, (len / 4 & 0x1FFFFF) | 0x04000000);
        {
            u8 *sys = gSys;
            s32 all = 0xFFFF;

            *(u16 *)(sys + 2) = all;
        }
        {
            vu16 *ofs = &gUnk_02000012;

            *ofs = 0;
            ofs -= 1;
            *ofs = 0;
            ofs += 5;
            *ofs = 0;
            ofs -= 1;
            *ofs = 0;
            ofs += 2;
            *ofs = 0;
            ofs += 1;
            *ofs = 0;
        }
        {
            vu16 *bg = &gUnk_02000008;

            *bg = 0x1A08;
            bg += 3;
            *bg = (((obj->unkC0[0] >> 11) & 0x1F) << 8) | 2;
            bg += 0x19;
            *bg = 0x2020;
            bg += 2;
            *bg = 0x8090;
            bg += 2;
            *bg = 0x1E;
        }
        gUnk_0200004A = 0x1F;
        if (obj->unkB0 != 0)
        {
            gUnk_0200000C = (((obj->unkC0[1] >> 11) & 0x1F) << 8) | 2;
            obj->unkA2 = 0x3D40;
        }
        else if (obj->unkAF != 0)
        {
            gUnk_0200000C = (((obj->unkC0[2] >> 11) & 0x1F) << 8) | 2;
            obj->unkA2 = 0x3D40;
        }
        else
        {
            obj->unkA2 = 0x3940;
        }
        obj->state = 10;
        break;
    }
    case 10:
        if (gUnk_03000C80 != 0)
            break;
        obj->unk67 = 1;
        obj->unk68 = 0;
        obj->unkBC = 0;
        obj->state = 11;
        break;
    case 11:
        if (obj->unk69 != 1)
            sub_0812B68C(obj);
        obj->state = 12;
        break;
    case 12:
        if (sub_0812B634(obj) != 0)
            break;
        obj->state = 13;
        break;
    case 13:
    {
        u8 result = save_menu_update(obj);

        if (result == 1)
        {
            obj->state = 0x12;
            break;
        }
        if (result != 2)
            break;
        obj->state = 14;
        break;
    }
    case 14:
        if (obj->unkB3 != 2)
            break;
        window_state_update(obj);
        if (obj->unkA4 == 0)
        {
            u8 *sys;
            s32 i;

            if (obj->unkB7 != 1)
                break;
            if (((struct SaveMenuSpriteFlags *)obj->unk48[0])->b3)
            {
                set_sound_slot_modes(obj->unk62, obj->unk63, 0xFF);
                obj->state = 0x12;
                break;
            }
            if (((struct SaveMenuSpriteFlags *)obj->unk48[0])->unk23 == 9 && obj->unkB1 == 0)
            {
                set_slot_value(0xA2, -1);
                obj->unkB1 = 1;
                if (obj->unkB0 & 1)
                {
                    if (obj->unkAF & 2)
                    {
                        gUnk_0200000C = ((obj->unkC0[2] >> 11) << 8) | 2;
                        obj->unkA2 = 0x1D40;
                        REG_BUF_DISPCNT = 0x1D40;
                    }
                    else
                    {
                        obj->unkA2 = 0x1940;
                        REG_BUF_DISPCNT = 0x1940;
                    }
                    obj->unkB0 = 0;
                }
                else
                {
                    if (obj->unkAF & 2)
                    {
                        gUnk_0200000C = ((obj->unkC0[2] >> 11) << 8) | 2;
                        obj->unkA2 = 0x1D40;
                        REG_BUF_DISPCNT = 0x1D40;
                    }
                    else
                    {
                        obj->unkA2 = 0x1940;
                        REG_BUF_DISPCNT = 0x1940;
                    }
                    ((struct SaveMenuCursor *)obj->unk2C[0])->y = 0xB4;
                    ((struct SaveMenuCursor *)obj->unk2C[1])->y = 0xB4;
                }
                ((struct SaveMenuCursor *)obj->unk34[0])->y = 0x68;
                ((struct SaveMenuCursor *)obj->unk34[1])->y = 0x68;
                obj->unk67 = 1;
                obj->unk68 = 0;
                obj->unkBC = 0;
                break;
            }
            if (!((struct SaveMenuSpriteFlags *)obj->unk48[0])->b4)
                break;
            sys = gSys;
            ((struct SysBits888 *)&sys[0x88C])->bit0 = 1;
            ((struct SysBits888 *)&sys[0x88A])->bit5 = 1;
            ((struct SysBits888 *)&sys[0x88A])->bit3 = 1;
            for (i = 0; i < 5; i++)
            {
                ((struct SaveMenuSpriteFlags *)obj->unk48[i])->b4 = 0;
                ((struct SaveMenuSpriteFlags *)obj->unk48[i])->b1_2 = 1;
            }
        }
        else if (obj->unkA4 == 0xFF)
        {
            struct MenuChild *child;
            struct MenuVtbl *vt;
            u16 zero;
            u8 *sys;

            if (obj->unkB2 == 0)
                break;
            child = obj->child;
            vt = child->vtable;
            vt->step8.fn((u8 *)child + vt->step8.offset);
            frame_update();
            obj->unkBA = eeprom_store_blocks(obj->unkBA, 8);
            zero = 0;
            if (obj->unkBA == 0xFFFF)
            {
                sound_driver_init();
                ((struct SaveFile *)obj->saveFile)->slots[(gUnk_03000D40 << 28) >> 30].index = 0xFF;
                sys = gSys;
                ((struct SysBits888 *)&sys[0x88A])->bit5 = 1;
                ((struct SysBits888 *)&sys[0x88A])->bit3 = 1;
                obj->unk67 = 1;
                obj->unk68 = 0;
                obj->unkBC = zero;
                obj->unkA4 = zero;
                gUnk_02000040 = zero;
                obj->state = 15;
                break;
            }
            if (obj->unkBA == (((gUnk_03000D40 << 28) >> 30) + 1) * 0xDF + 2)
            {
                sound_driver_init();
                obj->unkA4 = zero;
            }
        }
        else
        {
            u8 *sys;

            if (++obj->unkA4 <= 0x2A)
                break;
            obj->unkA4 = 0xFF;
            sound_dma_reset();
            sys = gSys;
            ((struct SysBits888 *)&sys[0x88C])->bit0 = 0;
        }
        break;
    case 15:
        if (((s16 *)obj->unk3C)[1] < 0xC0)
            ((s16 *)obj->unk3C)[1] += 4;
        if (((s16 *)obj->unk40)[1] < 0xC0)
            ((s16 *)obj->unk40)[1] += 4;
        if (((s16 *)obj->unk44)[1] < 0xC0)
            ((s16 *)obj->unk44)[1] += 4;
        if (obj->unkA4 == 0)
        {
            u8 *sys = gSys;

            ((struct SysBits888 *)&sys[0x88C])->bit0 = 1;
        }
        else if (obj->unkA4 == 10)
            set_sound_slot_modes(obj->unk62, obj->unk63, 0x7F);
        if (++obj->unkA4 <= 0xB4)
            break;
        if (!(obj->keys->pressed & 3))
            break;
        obj->row = 0;
        obj->state = 0x12;
        break;
    case 0x12:
        if ((obj->row & 0x7F) == 1)
            sub_0812B658(obj, 0xFFFF);
        else
            sub_0812B658(obj, 0);
        obj->state = 0x13;
        break;
    case 0x13:
    {
        u8 row;
        u8 *sys;

        if (sub_0812B634(obj) != 0)
            break;
        row = obj->row & 0x7F;
        gUnk_02000080 = 0;
        sys = gSys;
        *(u16 *)(sys + 2) = 1;
        ((struct SysKeys78 *)sys)->keyEnable = obj->unkA6;
        ((u8 *)obj->keys)[KEY_REPEAT_DELAY] = obj->unkA8;
        ((u8 *)obj->keys)[KEY_REPEAT_RATE] = obj->unkA9;
        gUnk_03000C78 = (u32)sub_0800063C;
        if (obj != NULL)
            screen_obj_free((struct ScreenObj *)obj, 3);
        if (row == 1)
        {
            dma_stop_and_reset();
            break;
        }
        set_flags_2_3(state);
        break;
    }
    }
}

void set_slot_value(u32 id, s32 value);
u32 table_085213b8(u32 index);
u32 area_table_lookup_081240AC(u16 entry);
u32 stash_sound_slots(u8 *dst, u32 value);
void obj_fill_sprite_entry(void *obj);
void save_slot(u32 mode);
void obj_release_slots(void *sprite);
/* Save menu, one frame. With a row selected it moves the cursor between the choices; on A "Yes" saves the file, sets the window for the save-name box and returns 2. Without a row it moves between the menu rows (2 returns 1 to leave the menu, 0 otherwise). */
u32 save_menu_update(struct SaveMenu *menu)
{
  void *sprite = menu->unk14;
  u32 **fontTables;
  u8 *name;
  u8 *otherName;
  u8 *sys;
  s32 code;
  s32 font;
  u8 ca;
  u8 cb;
  if (menu->row & 0x80)
  {
    if (menu->keys->pressed & 1)
    {
      if (menu->choice != 0)
      {
        set_slot_value(0x61, -1);
        menu->row &= 0x7F;
        menu->cursor->y = menu->rowY[menu->row];
        menu->unk67 = 1;
        menu->unk68 = 0;
        menu->unkBC = 0;
      }
      else
      {
        fontTables = (u32 **) table_085213b8(3);
        {
          s32 valid = menu->saveFile[6];
          register u32 bits asm("r2") = gUnk_03000D40 << 28;
          if ((valid >> (bits >> 30)) & 1)
          {
            menu->unkBA = (((gUnk_03000D40 << 28) >> 30) * 0xDF) + 2;
          }
        }
        obj_fill_sprite_entry(sprite);
        save_slot(0);
        sys = gSys;
        ((struct SysBits888 *) (&sys[0x88A]))->bit5 = 0;
        ((struct SysBits888 *) (&sys[0x88A]))->bit3 = 0;
        if (save_area_entry(menu->saveFile) == 0x113)
        {
          menu->unkAF |= 2;
        }
        name = (u8 *) area_table_lookup_081240AC(save_area_entry(menu->saveFile));
        menu->width1 = 0;
        menu->width2 = 0;
        if (name != NULL)
        {
          while ((*name) != 0)
          {
            do
            {
              code = *(name++);
            }
            while (code == 0xFF);
            font = 0xFF - code;
            if (font == 0xFF)
            {
              break;
            }
            if (font > 1)
            {
              font = 0;
            }
            else
            {
              if (fontTables[font] == 0)
              {
                continue;
              }
              code = *(name++);
            }
            if ((font == 0) && (code == ' '))
            {
              menu->width1 += 2;
            }
            else
            {
              s32 next = menu->width1 + 1;
              menu->width1 = next + ((fontTables[font][(code / 8) + 1] >> ((code & 7) << 2)) & 0xF);
            }
          }

          menu->width2 = menu->width1;
          while ((*name) != 0)
          {
            do
            {
              code = *(name++);
            }
            while (code == 0xFF);
            font = 0xFF - code;
            if (font == 0xFF)
            {
              break;
            }
            if (font > 1)
            {
              font = 0;
            }
            else
            {
              if (fontTables[font] == 0)
              {
                continue;
              }
              code = *(name++);
            }
            if ((font == 0) && (code == ' '))
            {
              menu->width2 += 2;
            }
            else
            {
              s32 next = menu->width2 + 1;
              menu->width2 = next + ((fontTables[font][(code / 8) + 1] >> ((code & 7) << 2)) & 0xF);
            }
          }

          menu->width2 += 2;
        }
        if (!(menu->unkB0 & 1))
        {
          otherName = (u8 *) area_table_lookup_081240AC(menu->unk82);
          name = (u8 *) area_table_lookup_081240AC(save_area_entry(menu->saveFile));
          if ((otherName != NULL) && (name != NULL))
          {
            if (otherName == name)
            {
              menu->unkB0 = 0;
            }
            else
            {
              while (((*name) != 0) || ((*otherName) != 0))
              {
                do
                {
                  ca = *(name++);
                }
                while (ca == 0xFF);
                do
                {
                  cb = *(otherName++);
                }
                while (cb == 0xFF);
                if ((ca == 0) && (cb == 0))
                {
                  menu->unkB0 |= 2;
                  break;
                }
                if (ca != cb)
                {
                  menu->unkB0 |= 4;
                  break;
                }
              }

            }
          }
        }
        menu->choice = 0x80;
        menu->unkA4 = 1;
        menu->unk62 = stash_sound_slots(menu->unk63, 0x1E);
        obj_release_slots(menu->cursor);
        menu->unkB3 = 2;
        menu->unk67 = 1;
        menu->unk68 = 1;
        menu->unkBC = 0;
        if (menu->unkB0 & 1)
        {
          if (menu->unk82 == 0xFFFF)
          {
            menu->unk82 = 0;
            gUnk_02000040 = (0x20 << 8) | (menu->unkB4 + 0x20);
            gUnk_02000044 = 0x8090;
            REG_WIN0H = (0x20 << 8) | (menu->unkB4 + 0x20);
            REG_WIN0V = 0x8090;
          }
          else
          {
            gUnk_02000040 = (0x20 << 8) | (menu->width2 + 0x20);
            gUnk_02000044 = 0x8090;
            REG_WIN0H = (0x20 << 8) | (menu->width2 + 0x20);
            REG_WIN0V = 0x8090;
          }
          {
            register vu16 *win asm("r1") = (vu16 *) (&gUnk_02000048);
            *win = 0x1E;
            win++;
            *win = 0x1F;
          }
          menu->unkB8 = 1;
          menu->unkB2 = 1;
        }
        else
          if (menu->unkB0 & 6)
        {
          gUnk_02000040 = ((menu->unkB4 + 0x20) << 8) | (menu->unkB4 + 0x20);
          {
            register vu16 *win asm("r1") = (vu16 *) (&gUnk_02000044);
            *win = 0x8090;
            win += 2;
            *win = 0x1E;
            win++;
            *win = 0x1F;
          }
          *menu->unk40 = menu->unkB4 + 0x20;
          menu->unkB8 = 5;
        }
        else
        {
          *menu->unk3C = menu->width2 + 0x28;
          menu->unkB8 = 1;
          menu->unkB2 = 1;
        }
        set_slot_value(0x60, -1);
        return 2;
      }
    }
    else
      if (menu->keys->pressed & 2)
    {
      set_slot_value(0x61, -1);
      menu->row &= 0x7F;
      menu->cursor->y = menu->rowY[menu->row];
      menu->unk67 = 1;
      menu->unk68 = 0;
      menu->unkBC = 0;
    }
    else
      if (menu->keys->pressed & 0x40)
    {
      if (menu->choice == 0)
      {
        menu->choice = 1;
      }
      else
      {
        menu->choice--;
      }
      menu->cursor->y = (menu->choice * 13) + 0x56;
      set_slot_value(0x5F, -1);
    }
    else
      if (menu->keys->pressed & 0x80)
    {
      if (menu->choice == 1)
      {
        menu->choice = 0;
      }
      else
      {
        menu->choice++;
      }
      menu->cursor->y = (menu->choice * 13) + 0x56;
      set_slot_value(0x5F, -1);
    }
  }
  else
  {
    if (menu->keys->pressed & 2)
    {
      set_slot_value(0x61, -1);
      menu->row = 2;
      return 1;
    }
    if (menu->keys->pressed & 1)
    {
      if (menu->row == 2)
      {
        set_slot_value(0x61, -1);
        return 1;
      }
      menu->row |= 0x80;
      menu->choice = 1;
      menu->cursor->y = (menu->choice * 13) + 0x56;
      menu->unk67 = 1;
      menu->unk68 = 0;
      menu->unkBC = 0;
      set_slot_value(0x60, -1);
    }
    else
      if (menu->keys->pressed & 0x40)
    {
      if (menu->row == 0)
      {
        menu->row = 2;
      }
      else
      {
        menu->row--;
      }
      menu->cursor->y = menu->rowY[menu->row];
      set_slot_value(0x5F, -1);
    }
    else
      if (menu->keys->pressed & 0x80)
    {
      if (menu->row == 2)
      {
        menu->row = 0;
      }
      else
      {
        menu->row++;
      }
              menu->cursor->y = menu->rowY[menu->row];
        set_slot_value(0x5F, -1);
      }
    }
    return 0;
}

/* A sprite object from create_obj_de4 (see code_081272CC.c). */
struct SpriteObj
{
    u16 attr0;
    u16 attr1;
    u8 filler4[0xA];
    u16 attr2;
    u8 unk10;
    u8 filler11;
    u8 unk12;
    u8 filler13[0xC];
    u8 unk1F;
    u8 filler20[9];
    u8 unk29;
};

struct Bits1F
{
    u8 f0 : 2;
    u8 f2 : 2;
    u8 f4 : 2;
    u8 f6 : 2;
} __attribute__((packed));

struct Bits10
{
    u8 b0 : 1;
    u8 b1_5 : 5;
    u8 b6_7 : 2;
} __attribute__((packed));

struct Bits12
{
    u8 b0 : 1;
    u8 b1_2 : 2;
    u8 b3 : 1;
    u8 b4 : 1;
    u8 b5_7 : 3;
} __attribute__((packed));

struct Bits29
{
    u8 b0 : 1;
    u8 b1 : 1;
    u8 b2_4 : 3;
    u8 b5 : 1;
    u8 b6_7 : 2;
} __attribute__((packed));

static inline struct Bits1F *bits1F(void *p)
{
    return (struct Bits1F *)&((struct SpriteObj *)p)->unk1F;
}

static inline struct Bits10 *bits10(void *p)
{
    return (struct Bits10 *)&((struct SpriteObj *)p)->unk10;
}

static inline struct Bits12 *bits12(void *p)
{
    return (struct Bits12 *)&((struct SpriteObj *)p)->unk12;
}

static inline struct Bits29 *bits29(void *p)
{
    return (struct Bits29 *)&((struct SpriteObj *)p)->unk29;
}

/* Byte 0x208 of the save menu's state (obj->unk14): bit 2 picks the shown row of gUnk_03000FF8. */
struct SaveStateBits208
{
    u8 b0_1 : 2;
    u8 row : 1;
    u8 rest : 5;
} __attribute__((packed));

/* A ROM table entry (rom_table_ptr): bits 0-8 are the object's tile count. */
struct RomTableEntry
{
    u32 tiles : 9;
    u32 rest : 23;
};

/* Five sprite coordinates (the save menu's four slot markers use the first four). */
struct Quint
{
    u32 w[5];
};

struct ObjList
{
    u8 filler0[0x3C];
    void *unk3C;
};

extern const struct Quint gRomTmplA;
extern const struct Quint gRomTmplB;
extern u8 gUnk_0203FFB8[];
extern u32 gUnk_03000D48;

void *create_obj_de4(u32 a, u32 b, u32 c, s32 d, s32 e, s32 f, s32 g);
void obj_load_record(void *obj, u32 a, s32 b, u32 c, u32 d);
void sprite_update_cd0(void *sprite);
u32 find_or_alloc_obj_slots(u32 a, u32 b, u32 c, u32 d, u32 e, void *f, s32 g);
u32 *rom_table_ptr(u32 bank, u32 index);
void update_obj_list(void);
void obj_list_pass_0a8c(void);


extern struct SaveMenuSprite *gSaveMenuSprites;
extern struct SaveMenuSprite *gUnk_03000FF8;
/* Save menu screen setup: creates the cursor sprite, the four-part frame sprites from the ROM
   templates, the two save slot previews (ROM art when the slot has a save, a blank otherwise), then
   updates the object list and runs the screen's pass. */
void screen_setup_sprites(struct SaveMenu *obj)
{
    u8 *saveState;
    struct Quint tmplA;
    struct Quint tmplB;
    s32 i;

    saveState = obj->unk14;
    tmplA = gRomTmplA;
    tmplB = gRomTmplB;
    find_or_alloc_obj_slots(5, 0x6003, 0, 0, 0, (u8 *)obj + 0x60, -1);

    obj->cursor = create_obj_de4(5, 0x6005, 0, -1, -1, -1, -1);
    obj_load_record(obj->cursor, 0, -1, 0, 0);
    sprite_update_cd0(obj->cursor);
    ((struct SpriteObj *)obj->cursor)->attr0 = 0x24;
    ((struct SpriteObj *)obj->cursor)->attr1 = obj->rowY[obj->row];
    bits1F(obj->cursor)->f0 = 0;
    bits1F(obj->cursor)->f2 = 0;
    bits1F(obj->cursor)->f4 = 0;
    bits1F(obj->cursor)->f6 = 0;
    ((struct SpriteObj *)obj->cursor)->attr2 = 0xEFFF;
    bits10(obj->cursor)->b1_5 = 0;
    bits29(obj->cursor)->b1 = 0;
    bits29(obj->cursor)->b5 = 0;

    obj->unk3C = create_obj_de4(5, 0x6005, 0, -1, -1, -1, -1);
    obj_load_record(obj->unk3C, 1, -1, 0, 0);
    sprite_update_cd0(obj->unk3C);
    ((struct SpriteObj *)obj->unk3C)->attr0 = 0x20;
    ((struct SpriteObj *)obj->unk3C)->attr1 = 0xC0;
    ((struct SpriteObj *)obj->unk3C)->attr2 = 0xEFFF;
    bits1F(obj->unk3C)->f0 = 0;
    bits1F(obj->unk3C)->f2 = 0;
    bits1F(obj->unk3C)->f4 = 0;
    bits1F(obj->unk3C)->f6 = 0;
    bits10(obj->unk3C)->b1_5 = 0;
    bits29(obj->unk3C)->b1 = 0;
    bits29(obj->unk3C)->b5 = 0;
    bits12(obj->unk3C)->b4 = 1;

    obj->unk40 = create_obj_de4(5, 0x6005, 0, -1, -1, -1, -1);
    obj_load_record(obj->unk40, 7, -1, 0, 0);
    sprite_update_cd0(obj->unk40);
    ((struct SpriteObj *)obj->unk40)->attr0 = 0x20;
    ((struct SpriteObj *)obj->unk40)->attr1 = 0xC0;
    ((struct SpriteObj *)obj->unk40)->attr2 = 0xEFFF;
    bits1F(obj->unk40)->f0 = 0;
    bits1F(obj->unk40)->f2 = 0;
    bits1F(obj->unk40)->f4 = 0;
    bits1F(obj->unk40)->f6 = 0;
    bits10(obj->unk40)->b1_5 = 0;
    bits29(obj->unk40)->b1 = 0;
    bits29(obj->unk40)->b5 = 0;
    bits12(obj->unk40)->b4 = 1;

    obj->unk44 = create_obj_de4(5, 0x6005, 0, -1, -1, -1, -1);
    obj_load_record(obj->unk44, 8, -1, 0, 0);
    sprite_update_cd0(obj->unk44);
    ((struct SpriteObj *)obj->unk44)->attr0 = 0x20;
    ((struct SpriteObj *)obj->unk44)->attr1 = 0xC0;
    ((struct SpriteObj *)obj->unk44)->attr2 = 0xEFFF;
    bits1F(obj->unk44)->f0 = 0;
    bits1F(obj->unk44)->f2 = 0;
    bits1F(obj->unk44)->f4 = 0;
    bits1F(obj->unk44)->f6 = 0;
    bits10(obj->unk44)->b1_5 = 0;
    bits29(obj->unk44)->b1 = 0;
    bits29(obj->unk44)->b5 = 0;
    bits12(obj->unk44)->b4 = 1;

    for (i = 0; i < 4; i++)
    {
        obj->unk48[i] = create_obj_de4(5, 0x6005, 0, -1, -1, -1, -1);
        obj_load_record(obj->unk48[i], i + 2, -1, 0, 0);
        sprite_update_cd0(obj->unk48[i]);
        ((struct SpriteObj *)obj->unk48[i])->attr0 = tmplA.w[i];
        ((struct SpriteObj *)obj->unk48[i])->attr1 = tmplB.w[i];
        ((struct SpriteObj *)obj->unk48[i])->attr2 = 0xEFFF;
        if (i == 0)
        {
            bits1F(obj->unk48[i])->f0 = 0;
            bits1F(obj->unk48[i])->f2 = 0;
            bits1F(obj->unk48[i])->f4 = 0;
            bits1F(obj->unk48[i])->f6 = 0;
        }
        else
        {
            bits1F(obj->unk48[i])->f0 = 1;
            bits1F(obj->unk48[i])->f2 = 1;
            bits1F(obj->unk48[i])->f4 = 1;
            bits1F(obj->unk48[i])->f6 = 1;
        }
        bits10(obj->unk48[i])->b1_5 = 0;
        bits29(obj->unk48[i])->b1 = 0;
        bits29(obj->unk48[i])->b5 = 0;
        bits12(obj->unk48[i])->b4 = 1;
        bits12(obj->unk48[i])->b1_2 = 1;
    }

    if (!(obj->unkB0 & 1))
    {
        s32 k;

        for (k = 0; k < 2; k++)
        {
            if (obj->unk70[k].kind != 0 && (obj->unk88 == 2 || obj->unk88 == k))
            {
                find_or_alloc_obj_slots(0, ((struct RomTableEntry *)rom_table_ptr(0, obj->unk70[k].kind))->tiles, 0, 0, 0, (u8 *)obj + 0x60, -1);
                obj->unk2C[k] = create_obj_de4(0, obj->unk70[k].kind, 1, -1, -1, -1, -1);
                obj_load_record(obj->unk2C[k], obj->unk70[k].record, -1, 0, 0);
                obj_load_record(obj->unk2C[k], obj->unk70[k].record, obj->unk70[k].frame, 0, 0);
                sprite_update_cd0(obj->unk2C[k]);
                ((struct SpriteObj *)obj->unk2C[k])->attr0 = 0xBC - k * 0x28;
                ((struct SpriteObj *)obj->unk2C[k])->attr1 = 0x68;
                ((struct SpriteObj *)obj->unk2C[k])->attr2 = 0xEFFF;
                bits1F(obj->unk2C[k])->f0 = 3;
                bits1F(obj->unk2C[k])->f2 = 3;
                bits1F(obj->unk2C[k])->f4 = 3;
                bits1F(obj->unk2C[k])->f6 = 3;
                bits10(obj->unk2C[k])->b1_5 = 0;
                bits29(obj->unk2C[k])->b1 = 0;
                bits29(obj->unk2C[k])->b5 = 0;
                bits12(obj->unk2C[k])->b4 = 1;
                bits12(obj->unk2C[k])->b1_2 = 1;
            }
            else
            {
                find_or_alloc_obj_slots(5, 0x6002, 0, 0, 0, (u8 *)obj + 0x60, -1);
                obj->unk2C[k] = create_obj_de4(5, 0x6006, 0, -1, -1, -1, -1);
                obj_load_record(obj->unk2C[k], k, -1, 0, 0);
                sprite_update_cd0(obj->unk2C[k]);
                ((struct SpriteObj *)obj->unk2C[k])->attr0 = 0xBC - k * 0x28;
                ((struct SpriteObj *)obj->unk2C[k])->attr1 = 0x68;
                ((struct SpriteObj *)obj->unk2C[k])->attr2 = 0xEFFF;
                bits1F(obj->unk2C[k])->f0 = 3;
                bits1F(obj->unk2C[k])->f2 = 3;
                bits1F(obj->unk2C[k])->f4 = 3;
                bits1F(obj->unk2C[k])->f6 = 3;
                bits10(obj->unk2C[k])->b1_5 = 0;
                bits29(obj->unk2C[k])->b1 = 0;
                bits29(obj->unk2C[k])->b5 = 0;
            }
        }
    }

    {
        s32 k;

        for (k = 0; k < 2; k++)
        {
            if (gUnk_03000FF8[k].kind == 0
                || ((saveState[0x208] & 0x50) == 0 && ((struct SaveStateBits208 *)&saveState[0x208])->row != k))
            {
                find_or_alloc_obj_slots(5, 0x6002, 0, 0, 0, (u8 *)obj + 0x60, -1);
                obj->unk34[k] = create_obj_de4(5, 0x6006, 0, -1, -1, -1, -1);
                obj_load_record(obj->unk34[k], k, -1, 0, 0);
                sprite_update_cd0(obj->unk34[k]);
                ((struct SpriteObj *)obj->unk34[k])->attr0 = 0xBC - k * 0x28;
                ((struct SpriteObj *)obj->unk34[k])->attr1 = 0xB4;
                ((struct SpriteObj *)obj->unk34[k])->attr2 = 0xEFFF;
                bits1F(obj->unk34[k])->f0 = 3;
                bits1F(obj->unk34[k])->f2 = 3;
                bits1F(obj->unk34[k])->f4 = 3;
                bits1F(obj->unk34[k])->f6 = 3;
                bits10(obj->unk34[k])->b1_5 = 0;
                bits29(obj->unk34[k])->b1 = 0;
                bits29(obj->unk34[k])->b5 = 0;
            }
            else
            {
                find_or_alloc_obj_slots(0, ((struct RomTableEntry *)rom_table_ptr(0, gUnk_03000FF8[k].kind))->tiles, 0, 0, 0, (u8 *)obj + 0x60, -1);
                obj->unk34[k] = create_obj_de4(0, gUnk_03000FF8[k].kind, 1, -1, -1, -1, -1);
                obj_load_record(obj->unk34[k], gUnk_03000FF8[k].record, -1, 0, 0);
                obj_load_record(obj->unk34[k], gUnk_03000FF8[k].record, gUnk_03000FF8[k].frame, 0, 0);
                sprite_update_cd0(obj->unk34[k]);
                ((struct SpriteObj *)obj->unk34[k])->attr0 = 0xBC - k * 0x28;
                ((struct SpriteObj *)obj->unk34[k])->attr1 = 0xB4;
                ((struct SpriteObj *)obj->unk34[k])->attr2 = 0xEFFF;
                bits1F(obj->unk34[k])->f0 = 3;
                bits1F(obj->unk34[k])->f2 = 3;
                bits1F(obj->unk34[k])->f4 = 3;
                bits1F(obj->unk34[k])->f6 = 3;
                bits10(obj->unk34[k])->b1_5 = 0;
                bits29(obj->unk34[k])->b1 = 0;
                bits29(obj->unk34[k])->b5 = 0;
                bits12(obj->unk34[k])->b4 = 1;
                bits12(obj->unk34[k])->b1_2 = 1;
            }
        }
    }
    update_obj_list();
    obj_list_pass_0a8c();
    ((void (*)(void *, void *))gUnk_03000D48)(((struct ObjList *)gUnk_0203FFB8)->unk3C,
        (u8 *)((struct ObjList *)gUnk_0203FFB8)->unk3C + 0xA14);
}
