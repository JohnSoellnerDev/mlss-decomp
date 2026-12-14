#include "global.h"
#include "ram_routines.h"

struct Rec
{
    u16 x;
    u16 y;
    u16 w4;
    u16 h6;
    u8 unk8;
    u8 filler9[8];
    u8 flags11;
    u8 flags12;
    u8 filler13[0x78 - 0x13];
    u16 count78;
    u16 extra7A;
    u8 filler7C[2];
    u8 flags7E;
};

struct Bits7E
{
    u8 lo3 : 3;
    u8 mid3 : 3;
    u8 hi2 : 2;
};

struct StreamObj
{
    u8 filler0[4];
    void (*state)();
    struct Rec *rec;
    u16 *stream;
    s16 unk10;
    s16 unk12;
    s16 unk14;
    s16 unk16;
    u8 filler18[0x5C - 0x18];
    u32 unk5C;
    u32 unk60;
};

struct PosObj
{
    u8 filler0[4];
    s32 x;
    s32 y;
    s32 z;
    s16 vx;
    s16 vy;
    s16 vz;
    u16 bounce;
};

struct FallParams
{
    u8 filler0[4];
    u16 gravity;
    s16 limit;
};

struct ScrollObj
{
    u8 filler0[0x10];
    u16 posX;
    u16 speedX;
    u16 speedY;
    u8 filler16[2];
    u16 posY;
};

struct OwnerObj
{
    u8 filler0[4];
    void *unk4;
    void *unk8;
    void *unkC;
};

struct CellObj
{
    u8 filler0[0x18];
    const u8 *vtable;
    u32 *unk1C;
    u16 unk20;
    u16 unk22;
    u8 unk24;
    u8 unk25;
    u16 unk26;
    u16 unk28;
};

/* A shadow OAM entry (gSys + 0x80, bank picked by gSys[0x888] bit 3); attr3 holds one affine parameter. */
struct CellOamEntry
{
    u16 attr0;
    u16 attr1;
    u32 attr2 : 16;
    u32 affine : 16;
};

extern const u8 gUnk_083910F0[];
extern const u16 gDeltaTable[];
extern const u8 gCellVtable[];
extern u16 gUnk_02000018;
extern u16 gUnk_0200001A;
extern u16 gUnk_0200000C;
extern u8 *gWorld;
extern u8 *gWorkBuf;
extern u8 gSys[];
extern u8 gPaletteGrayPink[];
extern u8 gUnk_02000180[];
extern const u32 gTileBlock5x2Table[];
void dma_copy_or_queue(void *src, void *dst, u32 len, u32 unit, u32 flags);
extern void fx_spawn_list_step();
extern void fx_script_step();
void run_command_stream(struct StreamObj *obj);
void display_pause(void);
void heap_free(void *p);
void heap_free_b(void *p);
void task_remove(void *node, u32 kind);
void task_insert(void *node, u8 kind, u32 data);
void sprite_entry_update(u32 handle);
u32 spawn_obj_by_id(u16 id, s16 x, u32 c, u32 d);
void obj_release_node(struct Rec *rec);
void write_entry_offsets_camera(struct Rec *rec, s16 a, s16 b, s16 d, u32 e);
void sprite_set_action(void *obj, u32 a, u32 b, u32 c);
void effect_spawn_at(u16 cmd, s16 b, s16 c, s16 d, void *owner);
void release_or_update_rec(struct StreamObj *obj);

/* One frame of a falling object: moves it by its velocity and adds gravity to its fall speed vy. Once it
 * reaches the ground (y >= 0), a fall slower than params->limit ends the bounce (bounce = 0); a faster
 * one bounces back up at 3/4 of its speed, plus the limit, and y is set back to the ground. */
void fall_and_bounce(struct PosObj *obj, struct FallParams *params)
{
    s32 y;
    s32 vy;
    u16 limit;

    obj->x += obj->vx;
    y = obj->y + obj->vy;
    obj->y = y;
    obj->z += obj->vz;
    {
        register u32 gravity asm("r0") = params->gravity;
        vy = gravity + (u16)obj->vy;
    }
    obj->vy = vy;
    if (y >= 0)
    {
        s32 fall_speed = (s16)vy;
        limit = params->limit;
        if (fall_speed < params->limit)
        {
            obj->bounce = 0;
        }
        else
        {
            obj->vy = limit + (-obj->vy * 3) / 4;
            obj->y = 0;
        }
    }
}

/* Z-axis step of a falling object: moves z by vz. The bounce ends (bounce = 0) when z goes
 * past -32768 while rising (vz < 0), or past params->limit << 8 while falling. */
void advance_z(struct PosObj *obj, struct FallParams *params)
{
    obj->z += obj->vz;
    if (obj->vz < 0)
    {
        if (obj->z < -32768)
            obj->bounce = 0;
    }
    else if ((params->limit << 8) < obj->z)
    {
        obj->bounce = 0;
    }
}

/* Moves and resizes the record of obj by two tracks of gDeltaTable, as used by fx_tick_move_records.
   offsetTrack (if not 0) is a key index of (dx, dy): the record moves by it, backwards in x when
   flags11 bit 6 is set. sizeTrack (if not 0) is a key index of (w, h): the record takes that size. */
void move_record_by_table(struct StreamObj *obj, u32 offsetTrack, u32 sizeTrack)
{
    struct Rec *rec = obj->rec;
    if (rec == 0)
    {
        return;
    }
    if (offsetTrack != 0)
    {
        const u16 *offset = &gDeltaTable[offsetTrack];
        if (rec->flags11 & 0x40)
        {
            rec->x = rec->x - offset[0];
        }
        else
        {
            rec->x = rec->x + offset[0];
        }
        rec->y = rec->y + offset[1];
    }
    if (sizeTrack != 0)
    {
        const u16 *size = &gDeltaTable[sizeTrack];
        rec->w4 = size[0];
        rec->h6 = size[1];
    }
}

/* Spawns the object named by the stream (stream[0] = id, stream[1] = signed argument), updates its
 * sprite, keeps it in obj->rec, and hands obj to release_or_update_rec, which it runs at once. */
void start_obj_from_stream(struct StreamObj *obj)
{
    u32 handle = spawn_obj_by_id(obj->stream[0], (s16)obj->stream[1], 2, 1);
    sprite_entry_update(handle);
    obj->rec = (struct Rec *)handle;
    obj->state = release_or_update_rec;
    release_or_update_rec(obj);
}

/* Reads the next word of the object's stream into unk10, moves the stream past it, and switches to
 * fx_spawn_list_step, which it runs at once. */
void start_stream_state_fe29(struct StreamObj *obj)
{
    u16 *stream = obj->stream;
    obj->unk10 = *stream;
    obj->stream = stream + 1;
    obj->state = fx_spawn_list_step;
    obj->state(obj);
}

/* Reads the first word of the object's stream as its wait timer (unk10), steps the stream past it, and
 * switches to run_command_stream, which it runs at once. */
void start_stream_state_232d(struct StreamObj *obj)
{
    u16 *stream = obj->stream;
    obj->unk10 = *stream;
    obj->stream = stream + 1;
    obj->state = run_command_stream;
    obj->state(obj);
}

/* Reads the next halfword of the object's script stream into unk10, advances the stream, and switches
 * the object to fx_script_step, which runs at once. */
void start_stream_state_faed(struct StreamObj *obj)
{
    u16 *stream = obj->stream;
    obj->unk10 = *stream;
    obj->stream = stream + 1;
    obj->state = fx_script_step;
    obj->state(obj);
}

/* Takes the record's pending sprite change (its image in count78 and action in extra7A) and clears
   both, together with the stream object's two counters at +0x5C and +0x60. If a change was pending and
   the record's busy flags (0x38) are set, it starts that action on the record's sprite and clears
   the flag's middle bits. */
void flush_pending_count(struct StreamObj *obj, struct Rec *rec)
{
    u32 image = rec->count78;
    u32 action = rec->extra7A;
    rec->count78 = 0;
    rec->extra7A = 0;
    obj->unk5C = 0;
    obj->unk60 = 0;
    if (image != 0 && (rec->flags7E & 0x38) != 0)
    {
        sprite_set_action(&rec->unk8, action, image, 0);
        ((struct Bits7E *)&rec->flags7E)->mid3 = 0;
    }
}

/* Counts obj->unk10 down one per call while it is above 0. When it reaches 0, pauses the display
 * and clears the state (obj->state = 0). */
void count_down_then_stop(struct StreamObj *obj)
{
    u16 timer = obj->unk10;
    if ((s16)obj->unk10 > 0)
    {
        obj->unk10 = timer - 1;
    }
    else
    {
        display_pause();
        obj->state = 0;
    }
}

/* Stores the s16 entry at index of the table gUnk_083910F0 in *value and returns the address just past
 * that entry (the entry's address plus 2). */
u32 load_table_value(s32 *value, u32 index)
{
    const u8 *table = gUnk_083910F0;
    u32 offset = index << 1;
    *value = *(s16 *)(table + offset);
    table += 2;
    return offset + (u32)table;
}

/* Moves the scroll by its speed (8.8 fixed point), then copies the whole-pixel part of the position
 * into the BG2 scroll shadows: gUnk_02000018 (BG2HOFS) and gUnk_0200001A (BG2VOFS). */
void update_scroll_shadows(struct ScrollObj *obj)
{
    s32 px;
    s32 py;
    s32 hofs;
    s32 vofs;
    obj->posX = obj->posX + obj->speedX;
    obj->posY = obj->posY + obj->speedY;
    px = (s16)obj->posX;
    if (px < 0)
    {
        px += 0xFF;
    }
    hofs = px >> 8;
    gUnk_02000018 = hofs;
    py = (s16)obj->posY;
    if (py < 0)
    {
        py += 0xFF;
    }
    vofs = py >> 8;
    gUnk_0200001A = vofs;
}

/* Loads the window 0 registers (WIN0H/WIN0V) from the work buffer: the world's bank bit picks one of the
 * two 640-byte halves, and one word from that half is DMA3-copied into the window registers, then
 * copied again by the CPU. */
void dma_win0_from_buffer(u32 arg0, u32 arg1, u32 arg2, u32 arg3)
{
 vu32 *dma;
 u32 base, world;
 vu32 *win0;
 typeof(gWorld) *worldPtr = &gWorld;
 typeof(gWorkBuf) *buf;
 (*(void (**)(void))(*worldPtr + 0x260))();
 dma = (vu32 *)0x040000B0;
 ((vu16 *)dma)[5] &= 0xC5FF;
 ((vu16 *)dma)[5] &= 0x7FFF;
 ((vu16 *)dma)[5];
 buf = &gWorkBuf;
 world = (u32)*worldPtr;
 {
 u32 bank = *(u8 *)(world + 11);
 u32 offset;
 bank <<= 26;
 bank >>= 31;
 offset = bank * 640 + 0x3ef0;
 base = (u32)*buf;
 dma[0] = base + offset;
 }
 win0 = (vu32 *)0x04000040;
 dma[1] = (u32)win0;
 dma[2] = 0xA6600001;
 dma[2];
 {
 u32 bank = *(u8 *)(world + 11);
 bank <<= 26;
 bank >>= 31;
 *win0 = *(u32 *)(bank * 640 + base + 0x3ef0);
 }
}

/* Each frame, a stream object writes its record's entry offsets from its stream values. Once the record's
   flags12 bit 3 is set, it releases the record's node and stops the stream object (state 0). */
void release_or_update_rec(struct StreamObj *obj)
{
    struct Rec *rec = obj->rec;
    u32 doneFlag = rec->flags12 & 8;
    if (doneFlag == 0)
    {
        write_entry_offsets_camera(rec, obj->unk12, obj->unk14, obj->unk16, doneFlag);
    }
    else
    {
        obj_release_node(rec);
        obj->state = 0;
    }
}

/* Plays the effect command stream: while the wait counter is 0, spawns the effect of the next (effect id,
 * wait) pair at the object's position and loads its wait. A negative wait ends the stream (state 0);
 * otherwise the wait counts down one frame. */
void run_command_stream(struct StreamObj *obj)
{
    if ((s16)obj->unk10 == 0)
    {
        u16 *cmd;
        do
        {
            cmd = obj->stream;
            effect_spawn_at(cmd[0], obj->unk12, obj->unk14, obj->unk16, obj->rec);
            obj->unk10 = cmd[1];
            obj->stream = cmd + 2;
        } while (obj->unk10 == 0);
    }
    {
        u16 timer = obj->unk10;
        if ((s16)obj->unk10 < 0)
        {
            obj->state = 0;
        }
        else
        {
            obj->unk10 = timer - 1;
        }
    }
}

/* A model vertex: its source position (src) and the position sub_080E2DE8 works out from it */
struct ModelEntryA
{
    s32 e0;
    s32 e1;
    s32 e2;
    s32 *src;
};

/* A model triangle: its three vertices and its tile */
struct ModelEntryB
{
    s32 *p0;
    s32 *p1;
    s32 *p2;
    u16 tile;
    u16 pad;
};

struct SpinModel
{
    u16 countA;                 /* vertices in tableA */
    u16 countB;                 /* triangles in tableB */
    struct ModelEntryA *tableA;
    u8 b8;
    u8 b9;
    u8 filler0A[2];
    struct ModelEntryB *tableB;
    s32 k16;
    s32 k14;
    s32 k18;
    s32 scale1c;
    s32 scale20;
    s32 off24;
    s32 off28;
    s32 off2c;
};

/* The model unknown_thumb_080e237c builds: SpinModel's two tables with more view parameters */
struct ViewModel
{
    u16 countA;                 /* vertices in tableA */
    u16 countB;                 /* triangles in tableB */
    struct ModelEntryA *tableA;
    struct ModelEntryB *tableB;
    u16 unkC;
    u8 unkE;
    u8 unkF;
    s32 unk10;
    s32 unk14;
    s32 unk18;
    s32 scale1c;
    s32 scale20;
    s32 off24;
    s32 off28;
    s32 unk2C;
    s32 unk30;
    s32 unk34;
    s32 unk38;
    u8 unk3C;
    u8 unk3D;
};

extern const u8 gTagObj3A[];
extern const u8 gTagObj3B[];
void *heap_alloc_raw(u32 pool, u32 size, const u8 *tag);

/* Adds v to the list of distinct vertices (*count of them so far) unless it is in it already. */
static inline void model_add_vertex(s32 **verts, s32 *v, s32 *count)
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

#include "model_vertex.h"
#include "model_oam.h"

struct ViewModel *unknown_thumb_080e237c(struct ViewModel *model, struct ModelEntryB *tris, s32 count, u32 unkC, u32 unkE, u32 unkF)
{
    s32 *verts[32];
    s32 n;
    s32 i;
    s32 j;

    n = 0;
    for (i = 0; i < count; i++)
    {
        model_add_vertex(verts, tris[i].p0, &n);
        model_add_vertex(verts, tris[i].p1, &n);
        model_add_vertex(verts, tris[i].p2, &n);
    }
    model->tableA = heap_alloc_raw(1, n << 4, gTagObj3A);
    model->tableB = heap_alloc_raw(1, count << 4, gTagObj3A);
    model->countB = count;
    model->countA = n;
    model->unkC = unkC;
    model->unkE = unkE;
    model->unkF = unkF;
    model->unk10 = 0;
    model->unk14 = 0;
    model->unk18 = 0;
    model->scale1c = 0x100;
    model->scale20 = 0x100;
    model->off24 = 0x7800;
    model->off28 = 0x5000;
    model->unk2C = 0;
    model->unk30 = 0;
    model->unk34 = 0xA000;
    model->unk38 = 0xA000;
    model->unk3C = 0x10;
    model->unk3D = 0xF0;
    for (j = 0; j < n; j++)
        model->tableA[j].src = verts[j];
    for (j = 0; j < count; j++)
    {
        model->tableB[j].p0 = (s32 *)&model->tableA[model_find_vertex(verts, tris[j].p0)];
        model->tableB[j].p1 = (s32 *)&model->tableA[model_find_vertex(verts, tris[j].p1)];
        model->tableB[j].p2 = (s32 *)&model->tableA[model_find_vertex(verts, tris[j].p2)];
        model->tableB[j].tile = tris->tile;
    }
    return model;
}

/* Projects the model's faces to the screen: rotates and scales the entry table, then for each face that faces the camera writes its affine inverse into the affine slot, lights it, and emits one OAM entry. *slotCounter counts the faces emitted so far. */
void sub_080E2598(struct ViewModel *model, u32 *slotCounter)
{
    struct OamOut *oam;
    s32 i;
    struct ModelEntryA *entry;
    s32 angle;
    u32 slot;
    s32 affIndex;
    s32 tileAttr;
    struct ModelEntryB *face;
    s32 *v0;
    s32 *v1;
    s32 *v2;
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
    u32 page;
    u32 slotAddr;
    vu16 *cell;
    u16 *paletteBuf;
    s32 pos[3];

    paletteBuf = (u16 *)gUnk_02000280;
    oam = *(struct OamOut **)(gModelCtx + 0x38);
    for (i = 0; i < model->countA; i++)
    {
        entry = &model->tableA[i];
        entry->e0 = entry->src[0];
        entry->e1 = entry->src[1];
        entry->e2 = entry->src[2];
        angle = (u8)(model->unk10 / 0x100);
        if (angle != 0)
        {
            s32 t = entry->e1;

            entry->e1 = (t * (gCosineTable[angle] / 0x40) - (gSineTable[angle] / 0x40) * entry->e2) / 0x100;
            entry->e2 = (entry->e2 * (gCosineTable[angle] / 0x40) + t * (gSineTable[angle] / 0x40)) / 0x100;
        }
        angle = (u8)(model->unk14 / 0x100);
        if (angle != 0)
        {
            s32 t = entry->e2;

            entry->e2 = (t * (gCosineTable[angle] / 0x40) - (gSineTable[angle] / 0x40) * entry->e0) / 0x100;
            entry->e0 = (entry->e0 * (gCosineTable[angle] / 0x40) + t * (gSineTable[angle] / 0x40)) / 0x100;
        }
        angle = (u8)(model->unk18 / 0x100);
        if (angle != 0)
        {
            s32 t = entry->e0;

            entry->e0 = (t * (gCosineTable[angle] / 0x40) - (gSineTable[angle] / 0x40) * entry->e1) / 0x100;
            entry->e1 = (entry->e1 * (gCosineTable[angle] / 0x40) + t * (gSineTable[angle] / 0x40)) / 0x100;
        }
        entry->e0 = entry->e0 * model->scale1c / 0x100;
        entry->e1 = entry->e1 * model->scale1c / 0x100;
        entry->e2 = entry->e2 * model->scale20 / 0x100;
    }

    slot = *slotCounter;
    affIndex = slot + model->unkF;
    tileAttr = slot * 16 + model->unkC + (model->unkE << 12) + 0x800;
    for (i = 0; i < model->countB; i++)
    {
        face = &model->tableB[i];
        v0 = face->p0;
        v1 = face->p1;
        v2 = face->p2;
        pos[0] = v0[0];
        pos[1] = -v0[2];
        pos[2] = v0[1];
        v1x = v1[0];
        v1y = -v1[2];
        v2x = v2[0];
        v2y = -v2[2];
        e1x = v1x - pos[0];
        e1y = v1y - pos[1];
        e2x = v2x - pos[0];
        e2y = v2y - pos[1];
        det = (e2y * e1x - e1y * e2x) / 0x100;
        if (det <= 0)
            continue;
        pos[0] = (v1x + v2x) / 0x200 - 0x10;
        pos[1] = (v1y + v2y) / 0x200 - 0x10;
        pos[0] += model->off24 / 0x100;
        pos[1] += model->off28 / 0x100;
        pos[2] = model->unk2C / 0x100;
        offset_three_words_camera(&pos[0], &pos[1], &pos[2], 0);
        if (pos[0] < -0x20 || pos[1] < -0x20 || pos[0] > 0x110 || pos[1] > 0xC0)
            continue;
        invA = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(e2y << 13, det);
        if (invA > 0x7FFF)
            continue;
        if (invA < -0x7FFF)
            continue;
        invB = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)((-e2x) << 13, det);
        if (invB > 0x7FFF)
            continue;
        if (invB < -0x7FFF)
            continue;
        invC = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)((-e1y) << 13, det);
        if (invC > 0x7FFF)
            continue;
        if (invC < -0x7FFF)
            continue;
        invD = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(e1x << 13, det);
        if (invD > 0x7FFF)
            continue;
        if (invD < -0x7FFF)
            continue;
        page = (((u32)gSys[0x888] << 28) >> 31) << 10;
        slotAddr = (affIndex << 5) + (u32)(gSys + 0x80);
        cell = (vu16 *)(page + slotAddr);
        cell[3];
        cell[3] = invA;
        cell[7];
        cell[7] = invB;
        cell[11];
        cell[11] = invC;
        cell[15];
        cell[15] = invD;

        e1x = v1[0] - v0[0];
        e2x = v2[0] - v0[0];
        e1y = v1[1] - v0[1];
        e2y = v2[1] - v0[1];
        z1 = v1[2] + v0[2];
        z2 = v2[2] + v0[2];
        nx = (e1y * z2 - e2y * z1) / 0x8000;
        ny = (z1 * e2x - z2 * e1x) / 0x8000;
        nz = (e1x * e2y - e2x * e1y) / 0x8000;
        lx = (0x7800 - model->unk30) / 0x80;
        ly = (0x5000 - model->unk34) / 0x80;
        lz = (-model->unk38) / 0x80;
        len = (nx * nx + ny * ny + nz * nz) / 0x100;
        len *= (lx * lx + ly * ly + lz * lz) / 0x100;
        dot = nx * lx + ny * ly + nz * lz;
        light = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(dot, MATH_ROUTINE(s32 (*)(s32), iwram_sqrt)(len));
        light = ((light + 0x100) * ((s8)model->unk3C - (s8)model->unk3D)) / 0x200 + (s8)model->unk3D;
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
        paletteBuf[model->unkE * 16 + ++slot] = color;
        oam->a0 = (pos[1] & 0xFF) | 0x100;
        oam->a1 = (s16)((pos[0] & 0x1FF) | 0x8000) | (affIndex << 9);
        affIndex++;
        oam->a2 = tileAttr;
        tileAttr += 0x10;
        oam->a8 = (pos[2] << 14) | 0x80000000;
        oam->a6 = 0;
        oam = oam->next;
    }
    *slotCounter = slot;
    *(u16 *)gSys |= 1 << model->unkE;
    *(struct OamOut **)(gModelCtx + 0x38) = oam;
}

void sub_080E2BB8(struct OwnerObj *obj, u32 flags)
{
    /* Frees the buffers at unk4 and unk8; flags bit 0 also frees obj itself. */
    heap_free(obj->unk4);
    heap_free(obj->unk8);
    if (flags & 1)
    {
        heap_free_b(obj);
    }
}


/*
 * Builds a spinning 3D model from a list of triangles. Collects the distinct vertices of the triangles
 * into a vertex table (tableA) and makes the triangle table (tableB) point at them, so each triangle
 * keeps its tile. Sets the scale to 1.0 (0x100) and the offsets to their defaults. Returns the model.
 */
struct SpinModel *sub_080E2BE0(struct SpinModel *model, struct ModelEntryB *tris, s32 count, u32 b8, u32 b9)
{
    s32 *vertList[32];
    s32 vertCount;
    s32 i;
    s32 j;

    vertCount = 0;
    for (i = 0; i < count; i++)
    {
        model_add_vertex(vertList, tris[i].p0, &vertCount);
        model_add_vertex(vertList, tris[i].p1, &vertCount);
        model_add_vertex(vertList, tris[i].p2, &vertCount);
    }
    model->tableA = heap_alloc_raw(1, vertCount << 4, gTagObj3B);
    model->tableB = heap_alloc_raw(1, count << 4, gTagObj3B);
    model->countB = count;
    model->countA = vertCount;
    model->b8 = b8;
    model->b9 = b9;
    model->k16 = 0;
    model->k14 = 0;
    model->k18 = 0;
    model->scale1c = 0x100;
    model->scale20 = 0x100;
    model->off24 = 0x7800;
    model->off28 = 0x5000;
    model->off2c = 0;
    for (j = 0; j < vertCount; j++)
        model->tableA[j].src = vertList[j];
    for (j = 0; j < count; j++)
    {
        model->tableB[j].p0 = (s32 *)&model->tableA[model_find_vertex(vertList, tris[j].p0)];
        model->tableB[j].p1 = (s32 *)&model->tableA[model_find_vertex(vertList, tris[j].p1)];
        model->tableB[j].p2 = (s32 *)&model->tableA[model_find_vertex(vertList, tris[j].p2)];
        model->tableB[j].tile = tris[j].tile;
    }
    return model;
}


#include "model_oam.h"

void sub_080E2DE8(struct SpinModel *arg, u32 *arg1)
{
    struct OamOut *out;
    s32 i;
    u32 base;
    s32 rotIndex;
    s32 attr2;
    struct ModelEntryB *eb;
    s32 a1;
    s32 b1;
    s32 a2;
    s32 b2;
    s32 det;
    struct ModelEntryA *ea;
    s32 k;
    s32 *p0;
    s32 *p1;
    s32 *p2;
    s32 x1;
    s32 y1;
    s32 x2;
    s32 y2;
    s32 pa;
    s32 pb;
    s32 pc;
    s32 pd;
    u32 page;
    u32 mat;
    vu16 *cell;
    u8 *sys = gSys;
    u8 *mats = gUnk_030003CC;
    s32 pos[3];

    out = *(struct OamOut **)(gModelCtx + 0x38);
    for (i = 0; i < arg->countA; i++)
    {
        ea = &arg->tableA[i];
        ea->e0 = ea->src[0];
        ea->e1 = ea->src[1];
        ea->e2 = ea->src[2];
        k = (u8)(arg->k14 / 0x100);
        if (k != 0)
        {
            s32 t = ea->e2;

            ea->e2 = (t * (gCosineTable[k] / 0x40) - (gSineTable[k] / 0x40) * ea->e0) / 0x100;
            ea->e0 = (ea->e0 * (gCosineTable[k] / 0x40) + t * (gSineTable[k] / 0x40)) / 0x100;
        }
        k = (u8)(arg->k16 / 0x100);
        if (k != 0)
        {
            s32 t = ea->e1;

            ea->e1 = (t * (gCosineTable[k] / 0x40) - ea->e2 * (gSineTable[k] / 0x40)) / 0x100;
            ea->e2 = (ea->e2 * (gCosineTable[k] / 0x40) + t * (gSineTable[k] / 0x40)) / 0x100;
        }
        k = (u8)(arg->k18 / 0x100);
        if (k != 0)
        {
            s32 t = ea->e0;

            ea->e0 = (t * (gCosineTable[k] / 0x40) - ea->e1 * (gSineTable[k] / 0x40)) / 0x100;
            ea->e1 = (ea->e1 * (gCosineTable[k] / 0x40) + t * (gSineTable[k] / 0x40)) / 0x100;
        }
        ea->e0 = ea->e0 * arg->scale1c / 0x100;
        ea->e1 = ea->e1 * arg->scale1c / 0x100;
        ea->e2 = ea->e2 * arg->scale20 / 0x100;
    }

    base = *arg1;
    rotIndex = base + arg->b9;
    attr2 = (arg->b8 << 12) + 0x800;
    for (i = 0; i < arg->countB; i++)
    {
        eb = &arg->tableB[i];
        p0 = eb->p0;
        p1 = eb->p1;
        p2 = eb->p2;
        pos[0] = p0[0];
        pos[1] = -p0[1];
        pos[2] = p0[2];
        x1 = p1[0];
        y1 = -p1[1];
        x2 = p2[0];
        y2 = -p2[1];
        a1 = (((x1 - pos[0]) * 31) << 3) / 0x100;
        b1 = (((y1 - pos[1]) * 31) << 3) / 0x100;
        a2 = (((x2 - pos[0]) * 31) << 3) / 0x100;
        b2 = (((y2 - pos[1]) * 31) << 3) / 0x100;
        det = (b2 * a1 - b1 * a2) / 0x100;
        if (det <= 0)
            continue;
        pos[0] = ((x1 + x2 + 0x100) / 0x200) - 0x10;
        pos[1] = ((y1 + y2 + 0x100) / 0x200) - 0x10;
        pos[0] += (arg->off24 + 0x80) / 0x100;
        pos[1] += (arg->off28 + 0x80) / 0x100;
        pos[2] = (arg->off2c + 0x80) / 0x100;
        offset_three_words_camera(&pos[0], &pos[1], &pos[2], 0);
        if (pos[0] < -0x10 || pos[1] < -0x10 || pos[0] > 0x100 || pos[1] > 0xB0)
            continue;
        pa = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(b2 << 12, det);
        if (pa > 0x7FFF)
            continue;
        if (pa < -0x7FFF)
            continue;
        pb = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)((-a2) << 12, det);
        if (pb > 0x7FFF)
            continue;
        if (pb < -0x7FFF)
            continue;
        pc = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)((-b1) << 12, det);
        if (pc > 0x7FFF)
            continue;
        if (pc < -0x7FFF)
            continue;
        pd = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(a1 << 12, det);
        if (pd > 0x7FFF)
            continue;
        if (pd < -0x7FFF)
            continue;
        page = (((u32)sys[0x888] << 0x1C) >> 0x1F) << 10;
        mat = (rotIndex << 5) + (u32)mats;
        cell = (vu16 *)(page + mat);
        cell[3];
        cell[3] = pa;
        cell[7];
        cell[7] = pb;
        cell[11];
        cell[11] = pc;
        cell[15];
        cell[15] = pd;
        out->a0 = (pos[1] & 0xFF) | 0x300;
        out->a1 = (pos[0] & 0x1FF) | 0x4000;
        out->a1 |= rotIndex << 9;
        rotIndex++;
        out->a2 = attr2 | eb->tile;
        out->a8 = (pos[2] << 14) | 0x80000000;
        out->a6 = 0;
        out = out->next;
    }
    *arg1 = base;
    *(u16 *)gSys |= 1 << arg->b8;
    *(struct OamOut **)(gModelCtx + 0x38) = out;
}

/* Frees the buffers at unk4 and unkC; flags bit 0 also frees obj itself. */
void sub_080E3294(struct OwnerObj *obj, u32 flags)
{
    heap_free(obj->unk4);
    heap_free(obj->unkC);
    if (flags & 1)
    {
        heap_free_b(obj);
    }
}

/* Remaining difference: register allocation only. The cosine/column value c gets r2 instead of
   r4, and in the draw loop c, the cell number n and the column counter sit in r2/r4/r1 instead of
   r4/r1/r2. c takes r2 because q = c - 0x100 is a block-local value in r2. Storing the determinant
   in c as well (the original keeps it in r4 like the cosine) makes c live across the divide calls,
   so it lands in r4, but then nothing prefers r2 any more and n<<9 and the unroll remainder take
   it, which shifts the reload registers of the whole function. The original needs one draw value
   that does not cross a call (column counter, row value, attr2 or a hoisted constant) to prefer
   r2; no C form for that was found. With the determinant in c and an r2 preference forced onto the
   column counter in a patched compiler, every register role matches and only the start of the draw
   branch differs: the original loads gSys and 0x880 into r2/r3, one reload register earlier in
   the round-robin, so its store to *obj->unk1C probably does not take a reload register. Ruled
   out: sharing the draw counters with tween variables, count-down loops, other orders of the
   attr2/yacc/n expressions, gSys used directly, an inline helper for the reset branch, storing 0
   instead of mask, and declaring everything at function scope. The cell writes go through a
   volatile pointer because the original reads each halfword before storing it (dead ldrh), which
   only a volatile access keeps. */
NONMATCH("asm/code_080E2024/spin_cell_grid.s", void spin_cell_grid(struct CellObj *obj))
{
    u8 *sys;
    s32 frame;
    s32 base;
    u32 palette;
    s32 cols;
    s32 rows;
    s32 speed;
    s32 step;
    u8 grid;
    s32 cellW;
    s32 cellH;
    s32 mask;
    s32 k;
    s32 c;
    s32 b;
    s32 i;

    sys = gSys;
    frame = obj->unk20;
    base = obj->unk22;
    grid = obj->unk24;
    palette = ((u32)grid << 28) >> 28;
    cols = grid >> 4;
    rows = ((u32)obj->unk25 << 28) >> 28;
    speed = (s16)obj->unk26;
    step = (s16)obj->unk28;
    cellW = (cols + 0xEF) / cols;
    cellH = (rows + 0x9F) / rows;
    mask = 0;
    if (speed)
    {
        obj->unk20 = frame + 1;
    }
    for (k = 0x21 - (cols + rows); k <= 0x1F; k++)
    {
        s32 t = frame * speed + k * step - (step << 5);

        if (t <= 0)
        {
            volatile struct CellOamEntry *cell = (volatile struct CellOamEntry *)(((((u32)sys[0x888] << 0x1C) >> 0x1F) << 10) + (u32)&sys[(k << 5) + 0x80]);
            s32 pa;
            s32 pd;

            pa = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(0x2000, cellW);
            cell[0].affine = pa;
            cell[1].affine = 0;
            cell[2].affine = 0;
            pd = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(0x2000, cellH);
            cell[3].affine = pd;
            mask |= 1 << k;
        }
        else if (t <= 0x3F)
        {
            volatile struct CellOamEntry *cell;
            s32 q, a, cc, d, det;

            c = gCosineTable[t & 0xFF] / 0x40;
            i = c + 0x100;
            a = (cellW * i) / 2;
            q = c - 0x100;
            cc = (q * cellH) / 2;
            d = (cellW * q) / 2;
            b = (i * cellH) / 2;
            det = (a * b - cc * d) / 0x100;
            b = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)((b * 31) << 8, det);
            d = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)((d * -31) << 8, det);
            cc = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)((cc * -31) << 8, det);
            a = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)((a * 31) << 8, det);
            cell = (volatile struct CellOamEntry *)(((((u32)sys[0x888] << 0x1C) >> 0x1F) << 10) + (u32)&sys[(k << 5) + 0x80]);
            cell[0].affine = b;
            cell[1].affine = d;
            cell[2].affine = cc;
            cell[3].affine = a;
            mask |= 1 << k;
        }
    }
    if (!mask)
    {
        if (obj)
        {
            obj->vtable = gCellVtable;
            if (obj->unk1C != 0)
            {
                *obj->unk1C = mask;
            }
            task_remove(obj, 3);
        }
    }
    else
    {
        u32 attr2;
        s32 yacc;
        s32 n;
        s32 j;

        b = *(s32 *)(sys + 0x880);
        attr2 = palette << 12;
        attr2 |= base;
        for (i = 0, yacc = (cellH - 0x20) / 2; i < rows; i++, yacc += cellH)
        {
            yacc &= 0xFF;
            for (j = 0, c = (cellW - 0x20) / 2; j < cols; j++, c += cellW)
            {
                n = 0x1F - (i + j);
                if ((1 << n) & mask)
                {
                    c &= 0x1FF;
                    ((u16 *)b)[0] = (short)yacc | 0x100;
                    ((u16 *)b)[1] = c | 0x8000 | (n << 9);
                    ((u16 *)b)[2] = attr2;
                    b += 8;
                }
            }
        }
        *(s32 *)(sys + 0x880) = b;
    }
}
END_NONMATCH

/* Resets a cell object to the cell vtable, clears the flag word at unk1C if it has one, and removes the object from task list `kind`. */
void reset_obj_hook(struct CellObj *obj, u32 kind)
{
    obj->vtable = gCellVtable;
    if (obj->unk1C != 0)
    {
        *obj->unk1C = 0;
    }
    task_remove(obj, kind);
}

/* Initialises a cell object: inserts it into the task list, sets its vtable and
   clears its counters, then fills its two header bytes (unk24: 0xC0 | low nibble
   of unk24arg, then 5) and sets unk26 = 3, unk28 = 6. Returns obj. */
struct CellObj *unknown_thumb_080e3738(struct CellObj *obj, u32 kind, u32 data, u32 unk22arg, u32 unk24arg)
{
    u8 *byte;
    task_insert(obj, kind, data);
    obj->vtable = gCellVtable;
    obj->unk20 = 0;
    obj->unk1C = 0;
    obj->unk22 = unk22arg;
    byte = &obj->unk24;
    *byte = (unk24arg & 0xF) | 0xC0;
    byte++;
    *byte = 5;
    obj->unk26 = 3;
    obj->unk28 = 6;
    return obj;
}

// Sets up BG2 as a text layer (tiles at char base 1, tilemap at screen base 30, scrolled down 8
// lines): builds its 32x21 tilemap from gTileBlock5x2Table with every entry in palette bank 8,
// queues the map to VRAM 0x0600F000, loads gPaletteGrayPink into BG palette bank 8 and marks every
// palette for upload.
void sub_080E377C(void)
{
    // the shadows of BG2CNT (gUnk_0200000C), BG2HOFS and BG2VOFS
    register vu16 *bgReg asm("r1");
    s32 i;
    u8 *sys;
    u16 allBanks;
    u8 *work;
    u8 *map;
    u32 off;

    bgReg = &gUnk_0200000C;
    *bgReg = BGCNT_SCREENBASE(30) | BGCNT_CHARBASE(1) | BGCNT_PRIORITY(0);
    bgReg += 6;
    *bgReg = 0;
    bgReg++;
    *bgReg = 8;
    // two tilemap entries per word
    for (i = 0; i < 0x150; i++)
    {
        work = gWorkBuf;
        off = i * 4;
        map = work + 0x5470;
        *(u32 *)(map + off) = gTileBlock5x2Table[i] + (((u32)TILEMAP_PALETTE(8) << 16) | TILEMAP_PALETTE(8));
    }
    dma_copy_or_queue(gWorkBuf + 0x5470, (void *)(VRAM + 0xF000), 0x540, 0x20, 0);
    MEM_ROUTINE(void (*)(u8 *, u8 *, u32), iwram_copy)(gPaletteGrayPink, gUnk_02000180, 0x20);
    sys = gSys;
    allBanks = 0xFFFF;
    *(u16 *)(sys + 2) = allBanks;
    *(s32 *)(sys + 0x884) = -1; /* reload every palette */
}
