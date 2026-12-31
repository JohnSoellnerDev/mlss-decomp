#ifndef GUARD_STRUCT_SENSOR_H
#define GUARD_STRUCT_SENSOR_H

#include "global.h"

/* What the field enemies watch, in the ROM (FieldObjAi.sensor): one struct per kind of behaviour. Nearly all
 * of them start with the enemy's home. */

/* In 16 px tiles of the map, or how far something reaches to each side */
struct TileBox
{
    s16 left;
    s16 top;
    s16 right;
    s16 bottom;
} __attribute__((packed, aligned(2)));

struct TileReach
{
    s8 left;
    s8 top;
    s8 right;
    s8 bottom;
} __attribute__((packed));

/* DiveParams, BlooperParams and the enemies of field/enemies/blooper_sand_cheep.cpp */
struct DiveSensor
{
    struct TileBox home;
    u16 dropHeight; /* above the bro (or the ground) at the end of a drop, pixels */
    u16 flyHeight;
    u8 fillerC[4];
    struct TileBox reach; /* a bro in here is gone for */
};

/* HuntParams, BeanieParams */
struct HuntSensor
{
    struct TileBox home;
    struct TileBox zone;     /* a bro in here is gone for */
    struct TileBox nextZone; /* the same once it has moved to next */
    s16 nextX;
    s16 nextY;
    s16 nextFloor;
};

/* TroopeaParams and the enemies that guard (gritty_goomba_start_hop) */
struct GuardSensor
{
    struct TileBox home;
    u16 hasZone;
    struct TileBox zone; /* a bro in here is gone for */
} __attribute__((packed, aligned(2)));

/* ParatroopeaParams */
struct ParatroopeaSensor
{
    struct TileBox home;
    u16 hasZone;
    u16 onGround; /* 1: starts on the ground */
};

/* SharpeaParams */
struct SharpeaSensor
{
    struct TileBox home;
    u16 hasBarriers;
    s8 sibling; /* the enemy it jumps off, counted from its own entry */
    u8 barrierCount;
    struct TileBox barriers[1]; /* it does not go in there; as many as barrierCount says */
} __attribute__((packed, aligned(2)));

/* LakipeaParams */
struct LakipeaSensor
{
    u8 others; /* enemies of the group behind the first one */
    u8 barrierCount;
    struct TileBox barriers[1];
} __attribute__((packed, aligned(2)));

/* VirusParams */
struct VirusSensor
{
    struct TileBox home;
    u8 oneSided; /* 0: sees a bro on any side */
    u8 sides;    /* bit 0: below it, 1: left, 2: above, 3: any */
};

/* SandCheepParams */
struct SandCheepSensor
{
    struct TileBox home;
    s16 strikes;
    struct TileReach strikeReach;
};

/* GunnerGuyParams and what follows its owner (gunner_guy_start) */
struct GunnerGuySensor
{
    struct TileBox home;
    s8 flipX;
    s8 kind;
};

/* GlurpParams */
struct GlurpSensor
{
    struct TileBox home;
    struct TileBox reach; /* to each side of the enemy */
    struct TileBox zone;  /* it comes up once a bro is in here */
};

/* BooParams */
struct BooSensor
{
    struct TileBox home;
    struct TileBox reach; /* to each side of the enemy */
    struct TileBox nearReach;
    u16 minHeight; /* of the bro, pixels */
    u16 maxHeight;
};

/* Where enemy_load_box, enemy_load_box_mirrored and enemy_load_box_oriented find a box (with its offset
 * there) and the type of its edges */
#define BOX_U8        0x1
#define BOX_U16       0x2
#define BOX_S8        0x4
#define BOX_S16       0x8
#define BOX_IN_PARAMS 0x10
#define BOX_IN_SENSOR 0x20

/* Where a box is in the sensor, in bytes */
enum SensorBox
{
    SENSOR_HOME = 0, /* in nearly all of them */
    GUARD_ZONE = 10,
    SHARPEA_BARRIERS = 12,
    LAKIPEA_BARRIERS = 2,
    SAND_CHEEP_STRIKE_REACH = 10,
    GLURP_REACH = 8,
    GLURP_ZONE = 16,
    BOO_REACH = 8,
    BOO_NEAR_REACH = 16
};

#endif /* GUARD_STRUCT_SENSOR_H */
