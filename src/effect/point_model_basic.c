/* Effects 197 to 216: what enemies lose when they are hit, light balls, smoke. The functions that start
 * effects 40 to 216 follow. */

#include "global.h"
#include "effect/point_model.h"
#include "effect/point_model_steps.h"
#include "effect/point_model_basic.h"
#include "effect/particle_points.h"
#include "effect/point_model_accel_tilt.h"
#include "effect/point_model_bounce_rise.h"
#include "effect/point_model_bounce_turn.h"
#include "effect/point_model_drift_fixed.h"
#include "effect/point_model_drift_grow.h"
#include "effect/point_model_drift_hop.h"
#include "effect/point_model_glide_sink.h"
#include "effect/point_model_height_turn.h"
#include "effect/point_model_jump_spring.h"
#include "effect/point_model_quarter_turn.h"
#include "effect/point_model_shrink_oam.h"
#include "effect/point_model_spring_bounce.h"
#include "effect/point_model_swing_spin.h"
#include "effect/point_model_tilt_zoom.h"
#include "effect/point_model_zoom_accel.h"
#include "effect/point_model_zoom_fall.h"

extern const u32 gFxWhiteDiscGrowStart[];
extern const u32 gFxBigStarRing5SpreadStart[];
extern const u32 gFxSmallStarRing5SpinStart[];
extern const u32 gFxSmallStarRing6SpinNearStart[];
extern const u32 gFxSmallStarRing6SpinMidStart[];
extern const u32 gFxSmallStarRing6SpinFarStart[];
extern const u32 gFxSmallStarRing6SpinFarthestStart[];
extern const u32 gFxPurpleRockSpray6Start[];
extern const u32 gFxPurpleRockSpray10Start[];
extern const u32 gFxRockRing4BounceHighStart[];
extern const u32 gFxRockRing4BounceLowStart[];
extern const u32 gFxOrbRing4RiseStart[];
extern const u32 gFxOrbRing4TurnStart[];
extern const u32 gFxOrbRing4SinkRightStart[];
extern const u32 gFxOrbRing4RiseLeftStart[];
extern const u32 gFxSmokeHoop8DriftLargeStart[];
extern const u32 gFxSmokeHoop8DriftMediumStart[];
extern const u32 gFxSmokeHoop8DriftSmallStart[];
extern const u32 gFxDustHoop8SpreadFastStart[];
extern const u32 gFxDustHoop8SpreadStart[];
extern const u32 gFxSpeckSpray5Start[];
extern const u32 gFxHotRockSpray5Start[];
extern const u32 gFxSpeckHoop8SpreadShortStart[];
extern const u32 gFxSpeckHoop8SpreadMediumStart[];
extern const u32 gFxSpeckHoop8SpreadLongStart[];
extern const u32 gFxSmokePairSpreadStart[];
extern const u32 gFxSmokePairSpreadSmallStart[];
extern const u32 gFxSmokePairSpreadWideStart[];
extern const u32 gFxSmokePairSpreadWiderStart[];
extern const u32 gFxSmokeCircle8HighFastStart[];
extern const u32 gFxDarkSmokeCircle8HighStart[];
extern const u32 gFxSmokeCircle8HighStart[];
extern const u32 gFxSmokeCircle8HighSmallStart[];
extern const u32 gFxSmokeCircle8HighSlowStart[];
extern const u32 gFxSunburstShrinkStart[];
extern const u32 gFxSmokeTrailSmallStart[];
extern const u32 gFxSmokeTrailLargeStart[];
extern const u32 gFxDustDriftLeftStart[];
extern const u32 gFxDustDriftRightStart[];
extern const u32 gFxSmokeDriftLeftStart[];
extern const u32 gFxSmokeDriftRightStart[];
extern const u32 gFxDustSlideLeftStart[];
extern const u32 gFxSmokeHoldStart[];
extern const u32 gFxHotRockSpray5HighStart[];
extern const u32 gFxHotRockSpray5LowStart[];
extern const u32 gFxSpeckRing4GatherStart[];
extern const u32 gFxDustRing8SpreadLargeStart[];
extern const u32 gFxSpeckCircle8GatherStart[];
extern const u32 gFxGreenSplinterSpray9Start[];
extern const u32 gFxPurpleSplinterSpray9Start[];
extern const u32 gFxDustRing4SpreadStart[];
extern const u32 gFxSmokeRing4SpreadStart[];
extern const u32 gFxDustRing8SpreadStart[];
extern const u32 gFxDustRing12SpreadStart[];
extern const u32 gFxDustRing12BurstStart[];
extern const u32 gFxSmokeSinkLeftStart[];
extern const u32 gFxSmokeSinkRightStart[];
extern const u32 gFxSmallStarSpray5Start[];
extern const u32 gFxPinkSmokeRing4SpreadStart[];
extern const u32 gFxWigglerWalkStart[];
extern const u32 gFxGlintShrinkStart[];
extern const u32 gFxSandBallGrowStart[];
extern const u32 gFxSandoonJumpStart[];
extern const u32 gFxSandoonLandTurnedStart[];
extern const u32 gFxSandoonTurnOverStart[];
extern const u32 gFxSandoonJumpTurnedStart[];
extern const u32 gFxSandoonLandStart[];
extern const u32 gFxSandoonTurnBackStart[];
extern const u32 gFxSmokeRing8SwirlSmallStart[];
extern const u32 gFxSmokeRing8SwirlMediumStart[];
extern const u32 gFxSmokeRing8SwirlLargeStart[];
extern const u32 gFxSmallStarRing6HopStart[];
extern const u32 gFxSmallStarCircle8GatherStart[];
extern const u32 gFxSmallStarCircle8PulseStart[];
extern const u32 gFxSmallStarRing8PulseStart[];
extern const u32 gFxSmallStarCircle10SpreadStart[];
extern const u32 gFxSmallStarRing10SpreadStart[];
extern const u32 gFxSmallStarCircle8ImplodeStart[];
extern const u32 gFxSmallStarRing8ImplodeStart[];
extern const u32 gFxSmallStarRing8HopStart[];
extern const u32 gFxSmallStarPairSpiralUpStart[];
extern const u32 gFxSmallFlameBall10TumbleStart[];
extern const u32 gFxFlameBall8TumbleStart[];
extern const u32 gFxFlameBall8TumbleLargeStart[];
extern const u32 gFxSmallStarBall8TumbleStart[];
extern const u32 gFxFlamePairOrbit16Start[];
extern const u32 gFxFlamePairOrbit32Start[];
extern const u32 gFxFlamePairOrbit48Start[];
extern const u32 gFxFlamePairOrbit64Start[];
extern const u32 gFxFlamePairOrbit80Start[];
extern const u32 gFxFlameFlyGrowStart[];
extern const u32 gFxFlameHopGrowStart[];
extern const u32 gFxLeafRing3SpiralUpStart[];
extern const u32 gFxLeafRing3SwirlUpStart[];
extern const u32 gFxCoinDropBounceStart[];
extern const u32 gFxCoinTossBounceStart[];
extern const u32 gFxBlueCoinBounceAwayStart[];
extern const u32 gFxCoinBounceAwayStart[];
extern const u32 gFxCoinSpray10BounceStart[];
extern const u32 gFxCoinTossBounceShortStart[];
extern const u32 gFxBatRing3SwirlUpFastStart[];
extern const u32 gFxBatRing3SwirlUp1Start[];
extern const u32 gFxBatRing3SwirlUp2Start[];
extern const u32 gFxBatRing3SwirlUp3Start[];
extern const u32 gFxBatRing12SwirlUpStart[];
extern const u32 gFxPinkOrbChargeStart[];
extern const u32 gFxPinkOrbBurstStart[];
extern const u32 gFxSmallStarCircle4SpreadStart[];
extern const u32 gFxBubbleRiseLargeStart[];
extern const u32 gFxBubbleRiseMediumStart[];
extern const u32 gFxBubbleRiseSmallStart[];
extern const u32 gFxBubbleDropLargeStart[];
extern const u32 gFxBubbleDropMediumStart[];
extern const u32 gFxBubbleDropSmallStart[];
extern const u32 gFxSmokeCircle8SpreadStart[];
extern const u32 gFxSmokeCircle4SpreadStart[];
extern const u32 gFxDustCircle8SpreadStart[];
extern const u32 gFxDustCircle4SpreadStart[];
extern const u32 gFxLeafFlutterStart[];
extern const u32 gFxLeafSwingStart[];
extern const u32 gFxSmallStarRing5SpinSideStart[];
extern const u32 gFxSmallStarRing5SpinSlantedStart[];
extern const u32 gFxSmallStarRing5SpinUprightStart[];
extern const u32 gFxSmallStarHoop5SpinStart[];
extern const u32 gFxWandBounceAwayStart[];
extern const u32 gFxWingFallRightStart[];
extern const u32 gFxWingFallLeftStart[];
extern const u32 gFxBubbleSpoutLargeStart[];
extern const u32 gFxBubbleSpoutMediumStart[];
extern const u32 gFxBubbleSpoutSmallStart[];
extern const u32 gFxHeartRiseStart[];
extern const u32 gFxClubBounceAwayStart[];
extern const u32 gFxHammerBounceAwayStart[];
extern const u32 gFxGoldHammerBounceAwayStart[];
extern const u32 gFxBeanieSuckedInStart[];
extern const u32 gFxSpeckRing5ConvergeStart[];
extern const u32 gFxFireballFlyUp1Start[];
extern const u32 gFxFireballFlyUp2Start[];
extern const u32 gFxPurpleFireballFlyUpStart[];
extern const u32 gFxRedOhoJeeBounceStart[];
extern const u32 gFxBlueOhoJeeBounceStart[];
extern const u32 gFxBeanieKnockedUpStart[];
extern const u32 gFxFlameDriftShrinkStart[];
extern const u32 gFxDarkSmokeDriftRightStart[];
extern const u32 gFxSmokePairSpreadFarStart[];
extern const u32 gFxDustPairSpreadFarStart[];
extern const u32 gFxFlameSinkGrowStart[];
extern const u32 gFxSmallStarDriftSpinStart[];
extern const u32 gFxStarClusterSpinStart[];
extern const u32 gFxBigStarCircle6SpinFastStart[];
extern const u32 gFxBigStarCircle6SpinSlowStart[];
extern const u32 gFxBrownSpeckRing5ConvergeStart[];
extern const u32 gFxFireBurstGrowStart[];
extern const u32 gFxWhiteSpeckRing5SpinUpStart[];
extern const u32 gFxGoombaKnockedOffStart[];
extern const u32 gFxSpinyKnockedOffStart[];
extern const u32 gFxMaceBounceAwayStart[];
extern const u32 gFxSunburstFlatGrowStart[];
extern const u32 gFxCrownDropStart[];
extern const u32 gFxCrownBounceAwayStart[];
extern const u32 gFxSmokeCircle6SpreadStart[];
extern const u32 gFxBigStarCircle6SpinStart[];
extern const u32 gFxBlueOrbChargeStart[];
extern const u32 gFxDustRing10SwirlStart[];
extern const u32 gFxLilacSmokeCircle8SpreadStart[];
extern const u32 gFxLilacSmokeCircle4SpreadStart[];
extern const u32 gFxLilacSmokeCircle6SpreadStart[];
extern const u32 gFxCrossFlashSpinShrinkStart[];

/* An enemy that was hit flies off in an arc, upside down. */
static inline void point_knocked_off(struct PointModel *obj)
{
    u32 *data = obj->data;
    s32 offsetY = *data++;
    s32 speedY = *data++;
    s32 offsetX = *data++;
    s32 speedX = *data++;
    struct Sprite *sprite = obj->sprite;

    MODEL_DRAW(obj, sprite, data, 1, {
        y += offsetY;
        x += offsetX;
    });
    offsetY += speedY;
    speedY += 0x40;
    offsetX += speedX;
    sprite->scaleY = -0x100;
    data = obj->data;
    *data++ = offsetY;
    *data++ = speedY;
    *data++ = offsetX;
    *data = speedX;
}

void fx_white_speck_ring5_spin_up(struct PointModel *obj)
{
    u32 *data = obj->data;
    s32 zoom = *data++;
    s32 zoomSpeed = *data++;
    s32 spin = *data++;
    s32 offsetY = *data++;
    s32 speedY = *data++;

    MODEL_DRAW(obj, obj->sprite, data, 5, {
        MODEL_SCALE(x, y, z, zoom);
        MODEL_ROTATE(z, x, spin);
        MODEL_ROTATE(y, z, 12);
        y += offsetY;
    });
    zoom += zoomSpeed;
    spin += 8;
    offsetY -= speedY;
    data = obj->data;
    *data++ = zoom;
    *data++ = zoomSpeed;
    *data++ = spin;
    *data++ = offsetY;
    *data = speedY;
}

void fx_goomba_knocked_off(struct PointModel *obj)
{
    point_knocked_off(obj);
}

void fx_spiny_knocked_off(struct PointModel *obj)
{
    point_knocked_off(obj);
}

void fx_mace_bounce_away(struct PointModel *obj)
{
    point_bounce_away(obj, 16);
}

void fx_sunburst_flat_grow(struct PointModel *obj)
{
    u32 *data = obj->data;
    s32 size = *data++;
    struct Sprite *sprite = obj->sprite;

    MODEL_DRAW_ONE(obj, sprite, data);
    size += 0x20;
    sprite->scaleX = size;
    sprite->scaleY = size - 0xC0;
    data = obj->data;
    *data = size;
}

void fx_light_ball_half_1(struct PointModel *obj)
{
    point_draw_sized(obj, 0, 0x80);
}

void fx_light_ball_half_2(struct PointModel *obj)
{
    point_draw_sized(obj, 0, 0x80);
}

void fx_light_ball_1(struct PointModel *obj)
{
    point_draw(obj);
}

void fx_light_ball_2(struct PointModel *obj)
{
    point_draw(obj);
}

void fx_light_ball_3(struct PointModel *obj)
{
    point_draw(obj);
}

void fx_crown_drop(struct PointModel *obj)
{
    u32 *data = obj->data;
    s32 offsetY = *data++;
    s32 speedY = *data++;

    MODEL_DRAW_ONE_AT(obj, obj->sprite, data, 0, offsetY);
    offsetY += speedY;
    if (offsetY > 0)
    {
        offsetY = 0;
    }
    speedY += 0x40;
    data = obj->data;
    *data++ = offsetY;
    *data = speedY;
}

/* The floor is 8 pixels above the enemy's position. */
void fx_crown_bounce_away(struct PointModel *obj)
{
    u32 *data = obj->data;
    s32 offsetX = *data++;
    s32 speedX = *data++;
    s32 offsetY = *data++;
    s32 speedY = *data++;
    s32 rebound = *data++;
    s32 turn = *data++;
    struct Sprite *sprite = obj->sprite;

    MODEL_DRAW_ONE_AT(obj, sprite, data, offsetX, offsetY);
    offsetX += speedX;
    offsetY += speedY;
    speedY += 0x20;
    if (offsetY > -0x800)
    {
        offsetY = -0x800;
        MODEL_REBOUND(speedY, rebound, 1);
    }
    turn += 6;
    MODEL_TURN_SPRITE(obj, sprite, turn);
    data = obj->data;
    *data++ = offsetX;
    *data++ = speedX;
    *data++ = offsetY;
    *data++ = speedY;
    *data++ = rebound;
    *data = turn;
}

void fx_smoke_circle6_spread(struct PointModel *obj)
{
    MODEL_SPREAD_SIZED(obj, 6, 64, 8, 0x200);
}

void fx_big_star_circle6_spin(struct PointModel *obj)
{
    MODEL_SPREAD_GROWING(obj);
}

void fx_blue_orb_charge(struct PointModel *obj)
{
    point_charge(obj);
}

void fx_dust_ring10_swirl(struct PointModel *obj)
{
    u32 *data = obj->data;
    s32 zoom = *data++;
    s32 zoomSpeed = *data++;
    s32 spin = *data++;

    MODEL_DRAW(obj, obj->sprite, data, 10, {
        MODEL_SCALE(x, y, z, zoom);
        MODEL_ROTATE(z, x, spin);
        MODEL_ROTATE(y, z, 12);
    });
    zoom += zoomSpeed;
    spin += 2;
    data = obj->data;
    *data++ = zoom;
    *data++ = zoomSpeed;
    *data = spin;
}

void fx_lilac_smoke_circle8_spread(struct PointModel *obj)
{
    MODEL_SPREAD_SIZED(obj, 8, 64, 8, 0x200);
}

void fx_lilac_smoke_circle4_spread(struct PointModel *obj)
{
    MODEL_SPREAD_DIAGONAL(obj);
}

void fx_lilac_smoke_circle6_spread(struct PointModel *obj)
{
    MODEL_SPREAD_SIZED(obj, 6, 64, 8, 0x200);
}

void fx_cross_flash_spin_shrink(struct PointModel *obj)
{
    u32 *data = obj->data;
    s32 turn = *data++;
    s32 size = *data++;
    struct Sprite *sprite = obj->sprite;

    MODEL_DRAW_ONE(obj, sprite, data);
    turn += 0x10;
    MODEL_TURN_SPRITE(obj, sprite, turn);
    size -= 8;
    MODEL_SIZE_SPRITE(sprite, size);
    data = obj->data;
    *data++ = turn;
    *data = size;
}

void spawn_fx_cross_flash_spin_shrink(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 32, fx_cross_flash_spin_shrink, FX_SPRITE_CROSS_FLASH, 0, 0, 1, mirrored,
                      mirrored, gFxCrossFlashSpinShrinkStart, 2);
}

void spawn_fx_lilac_smoke_circle6_spread(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 0, fx_lilac_smoke_circle6_spread, FX_SPRITE_LILAC_SMOKE, 1, 0, 6, mirrored, 0,
                      gFxLilacSmokeCircle6SpreadStart, 2);
}

void spawn_fx_lilac_smoke_circle4_spread(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 0, fx_lilac_smoke_circle4_spread, FX_SPRITE_LILAC_SMOKE, 1, 0, 4, mirrored, 0,
                      gFxLilacSmokeCircle4SpreadStart, 2);
}

void spawn_fx_lilac_smoke_circle8_spread(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 0, fx_lilac_smoke_circle8_spread, FX_SPRITE_LILAC_SMOKE, 1, 0, 8, mirrored, 0,
                      gFxLilacSmokeCircle8SpreadStart, 2);
}

void spawn_fx_dust_ring10_swirl(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 0, fx_dust_ring10_swirl, FX_SPRITE_DUST, 5, 0, 10, mirrored, 0,
                      gFxDustRing10SwirlStart, 3);
}

void spawn_fx_blue_orb_charge(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 141, fx_blue_orb_charge, FX_SPRITE_BLUE_ORB, 1, 0, 1, mirrored, mirrored,
                      gFxBlueOrbChargeStart, 2);
}

void spawn_fx_big_star_circle6_spin(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 34, fx_big_star_circle6_spin, FX_SPRITE_RED_STAR, 0, 0, 6, mirrored, mirrored,
                      gFxBigStarCircle6SpinStart, 4);
}

void spawn_fx_smoke_circle6_spread(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 0, fx_smoke_circle6_spread, FX_SPRITE_SMOKE, 1, 0, 6, mirrored, 0,
                      gFxSmokeCircle6SpreadStart, 2);
}

void spawn_fx_crown_bounce_away(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 151, fx_crown_bounce_away, FX_SPRITE_CROWN, 0, 0, 1, mirrored, mirrored,
                      gFxCrownBounceAwayStart, 6);
}

void spawn_fx_crown_drop(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 34, fx_crown_drop, FX_SPRITE_CROWN, 0, 0, 1, mirrored, mirrored,
                      gFxCrownDropStart, 2);
}

void spawn_fx_light_ball_3(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 0, fx_light_ball_3, FX_SPRITE_LIGHT_BALL_3, 0, 0, 1, mirrored, mirrored, NULL,
                      0);
}

void spawn_fx_light_ball_2(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 0, fx_light_ball_2, FX_SPRITE_LIGHT_BALL_2, 0, 0, 1, mirrored, mirrored, NULL,
                      0);
}

void spawn_fx_light_ball_1(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 0, fx_light_ball_1, FX_SPRITE_LIGHT_BALL_1, 0, 0, 1, mirrored, mirrored, NULL,
                      0);
}

void spawn_fx_light_ball_half_2(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 0, fx_light_ball_half_2, FX_SPRITE_LIGHT_BALL_2, 0, 0, 1, mirrored, mirrored,
                      NULL, 0);
}

void spawn_fx_light_ball_half_1(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 0, fx_light_ball_half_1, FX_SPRITE_LIGHT_BALL_1, 0, 0, 1, mirrored, mirrored,
                      NULL, 0);
}

void spawn_fx_sunburst_flat_grow(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 9, fx_sunburst_flat_grow, FX_SPRITE_SUNBURST, 1, 0, 1, mirrored, mirrored,
                      gFxSunburstFlatGrowStart, 1);
}

void spawn_fx_mace_bounce_away(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 101, fx_mace_bounce_away, FX_SPRITE_MACE, 0, 0, 1, mirrored, mirrored,
                      gFxMaceBounceAwayStart, 6);
}

void spawn_fx_spiny_knocked_off(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 121, fx_spiny_knocked_off, FX_SPRITE_SPINY, 1, 0, 1, mirrored, mirrored,
                      gFxSpinyKnockedOffStart, 4);
}

void spawn_fx_goomba_knocked_off(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 121, fx_goomba_knocked_off, FX_SPRITE_GOOMBA, 1, 0, 1, mirrored, mirrored,
                      gFxGoombaKnockedOffStart, 4);
}

void spawn_fx_white_speck_ring5_spin_up(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 33, fx_white_speck_ring5_spin_up, FX_SPRITE_WHITE_SPECK, 0, 0, 5, mirrored,
                      mirrored, gFxWhiteSpeckRing5SpinUpStart, 5);
}

void spawn_fx_fire_burst_grow(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 21, fx_fire_burst_grow, FX_SPRITE_FIRE_BURST, 0, 0, 1, mirrored, mirrored,
                      gFxFireBurstGrowStart, 2);
}

void spawn_fx_brown_speck_ring5_converge(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 33, fx_brown_speck_ring5_converge, FX_SPRITE_BROWN_SPECK, 0, 0, 5, mirrored,
                      mirrored, gFxBrownSpeckRing5ConvergeStart, 5);
}

void spawn_fx_big_star_circle6_spin_slow(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 34, fx_big_star_circle6_spin_slow, FX_SPRITE_BIG_STAR_2, 0, 0, 6, mirrored,
                      mirrored, gFxBigStarCircle6SpinSlowStart, 4);
}

void spawn_fx_big_star_circle6_spin_fast(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 25, fx_big_star_circle6_spin_fast, FX_SPRITE_BIG_STAR_2, 0, 0, 6, mirrored,
                      mirrored, gFxBigStarCircle6SpinFastStart, 4);
}

void spawn_fx_star_cluster_spin(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 69, fx_star_cluster_spin, FX_SPRITE_STAR_CLUSTER, 0, 0, 1, mirrored, mirrored,
                      gFxStarClusterSpinStart, 4);
}

void spawn_fx_small_star_drift_spin(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 26, fx_small_star_drift_spin, FX_SPRITE_SMALL_STAR, 0, 0, 1, mirrored, 0,
                      gFxSmallStarDriftSpinStart, 7);
}

void spawn_fx_flame_sink_grow(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 20, fx_flame_sink_grow, FX_SPRITE_FLAME, 1, 0, 1, mirrored, 0,
                      gFxFlameSinkGrowStart, 5);
}

void spawn_fx_dust_pair_spread_far(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 0, fx_dust_pair_spread_far, FX_SPRITE_DUST, 0, 0, 2, mirrored, 0,
                      gFxDustPairSpreadFarStart, 2);
}

void spawn_fx_smoke_pair_spread_far(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 0, fx_smoke_pair_spread_far, FX_SPRITE_SMOKE, 0, 0, 2, mirrored, 0,
                      gFxSmokePairSpreadFarStart, 2);
}

void spawn_fx_dark_smoke_drift_right(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 0, fx_dark_smoke_drift_right, FX_SPRITE_DARK_SMOKE, 0, 0, 1, mirrored, 0,
                      gFxDarkSmokeDriftRightStart, 4);
}

void spawn_fx_flame_drift_shrink(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 17, fx_flame_drift_shrink, FX_SPRITE_FLAME, 1, 0, 1, mirrored, 0,
                      gFxFlameDriftShrinkStart, 5);
}

void spawn_fx_beanie_knocked_up(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 41, fx_beanie_knocked_up, FX_SPRITE_BEANIE, 1, 0, 1, mirrored, mirrored,
                      gFxBeanieKnockedUpStart, 5);
}

void spawn_fx_blue_oho_jee_bounce(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 61, fx_blue_oho_jee_bounce, FX_SPRITE_BLUE_OHO_JEE, 8, 0, 1, mirrored,
                      mirrored, gFxBlueOhoJeeBounceStart, 6);
}

void spawn_fx_red_oho_jee_bounce(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 61, fx_red_oho_jee_bounce, FX_SPRITE_RED_OHO_JEE, 8, 0, 1, mirrored, mirrored,
                      gFxRedOhoJeeBounceStart, 6);
}

void spawn_fx_purple_fireball_fly_up(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 9, fx_purple_fireball_fly_up, FX_SPRITE_PURPLE_FIREBALL, 1, 0, 5, mirrored,
                      mirrored, gFxPurpleFireballFlyUpStart, 2);
}

void spawn_fx_fireball_fly_up_2(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 9, fx_fireball_fly_up_2, FX_SPRITE_FIREBALL_2, 1, 0, 5, mirrored, mirrored,
                      gFxFireballFlyUp2Start, 2);
}

void spawn_fx_fireball_fly_up_1(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 9, fx_fireball_fly_up_1, FX_SPRITE_FIREBALL_1, 1, 0, 5, mirrored, mirrored,
                      gFxFireballFlyUp1Start, 2);
}

void spawn_fx_speck_ring5_converge(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 21, fx_speck_ring5_converge, FX_SPRITE_SPECK, 0, 0, 5, mirrored, mirrored,
                      gFxSpeckRing5ConvergeStart, 5);
}

void spawn_fx_beanie_sucked_in(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 21, fx_beanie_sucked_in, FX_SPRITE_BEANIE_FLAT, 46, 0, 1, mirrored, mirrored,
                      gFxBeanieSuckedInStart, 6);
}

void spawn_fx_gold_hammer_bounce_away(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 101, fx_gold_hammer_bounce_away, FX_SPRITE_GOLD_HAMMER, 0, 0, 1, mirrored,
                      mirrored, gFxGoldHammerBounceAwayStart, 6);
}

void spawn_fx_hammer_bounce_away(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 101, fx_hammer_bounce_away, FX_SPRITE_HAMMER, 0, 0, 1, mirrored, mirrored,
                      gFxHammerBounceAwayStart, 6);
}

void spawn_fx_club_bounce_away(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 101, fx_club_bounce_away, FX_SPRITE_CLUB, 0, 0, 1, mirrored, mirrored,
                      gFxClubBounceAwayStart, 6);
}

void spawn_fx_heart_rise(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 31, fx_heart_rise, FX_SPRITE_HEART, 0, 0, 1, mirrored, 0, gFxHeartRiseStart,
                      2);
}

void spawn_fx_bubble_spout_small(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 26, fx_bubble_spout_small, FX_SPRITE_BUBBLE, 0, 0, 1, mirrored, 0,
                      gFxBubbleSpoutSmallStart, 2);
}

void spawn_fx_bubble_spout_medium(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 26, fx_bubble_spout_medium, FX_SPRITE_BUBBLE, 0, 0, 1, mirrored, 0,
                      gFxBubbleSpoutMediumStart, 2);
}

void spawn_fx_bubble_spout_large(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 26, fx_bubble_spout_large, FX_SPRITE_BUBBLE, 0, 0, 1, mirrored, 0,
                      gFxBubbleSpoutLargeStart, 2);
}

void spawn_fx_wing_fall_left(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 51, fx_wing_fall_left, FX_SPRITE_WING, 0, 0, 1, mirrored, mirrored,
                      gFxWingFallLeftStart, 5);
}

void spawn_fx_wing_fall_right(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 51, fx_wing_fall_right, FX_SPRITE_WING, 0, 0, 1, mirrored, mirrored,
                      gFxWingFallRightStart, 5);
}

void spawn_fx_wand_bounce_away(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 101, fx_wand_bounce_away, FX_SPRITE_WAND, 0, 0, 1, mirrored, mirrored,
                      gFxWandBounceAwayStart, 6);
}

void spawn_fx_small_star_hoop5_spin(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 34, fx_small_star_hoop5_spin, FX_SPRITE_SMALL_STAR, 0, 0, 5, mirrored,
                      mirrored, gFxSmallStarHoop5SpinStart, 5);
}

void spawn_fx_small_star_ring5_spin_upright(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 34, fx_small_star_ring5_spin_upright, FX_SPRITE_SMALL_STAR, 0, 0, 5, mirrored,
                      mirrored, gFxSmallStarRing5SpinUprightStart, 5);
}

void spawn_fx_small_star_ring5_spin_slanted(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 34, fx_small_star_ring5_spin_slanted, FX_SPRITE_SMALL_STAR, 0, 0, 5, mirrored,
                      mirrored, gFxSmallStarRing5SpinSlantedStart, 5);
}

void spawn_fx_small_star_ring5_spin_side(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 34, fx_small_star_ring5_spin_side, FX_SPRITE_SMALL_STAR, 0, 0, 5, mirrored,
                      mirrored, gFxSmallStarRing5SpinSideStart, 5);
}

void spawn_fx_leaf_swing(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 81, fx_leaf_swing, FX_SPRITE_LEAF, 0, 0, 1, mirrored, mirrored,
                      gFxLeafSwingStart, 4);
}

void spawn_fx_leaf_flutter(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 81, fx_leaf_flutter, FX_SPRITE_LEAF, 1, 0, 1, mirrored, mirrored,
                      gFxLeafFlutterStart, 4);
}

void spawn_fx_dust_circle4_spread(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 0, fx_dust_circle4_spread, FX_SPRITE_DUST, 1, 0, 4, mirrored, 0,
                      gFxDustCircle4SpreadStart, 2);
}

void spawn_fx_dust_circle8_spread(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 0, fx_dust_circle8_spread, FX_SPRITE_DUST, 1, 0, 8, mirrored, 0,
                      gFxDustCircle8SpreadStart, 2);
}

void spawn_fx_smoke_circle4_spread(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 0, fx_smoke_circle4_spread, FX_SPRITE_SMOKE, 1, 0, 4, mirrored, 0,
                      gFxSmokeCircle4SpreadStart, 2);
}

void spawn_fx_smoke_circle8_spread(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 0, fx_smoke_circle8_spread, FX_SPRITE_SMOKE, 1, 0, 8, mirrored, 0,
                      gFxSmokeCircle8SpreadStart, 2);
}

void spawn_fx_bubble_drop_small(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 41, fx_bubble_drop_small, FX_SPRITE_BUBBLE, 0, 0, 1, mirrored, mirrored,
                      gFxBubbleDropSmallStart, 2);
}

void spawn_fx_bubble_drop_medium(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 36, fx_bubble_drop_medium, FX_SPRITE_BUBBLE, 0, 0, 1, mirrored, mirrored,
                      gFxBubbleDropMediumStart, 2);
}

void spawn_fx_bubble_drop_large(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 32, fx_bubble_drop_large, FX_SPRITE_BUBBLE, 0, 0, 1, mirrored, mirrored,
                      gFxBubbleDropLargeStart, 2);
}

void spawn_fx_bubble_rise_small(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 26, fx_bubble_rise_small, FX_SPRITE_BUBBLE, 0, 0, 1, mirrored, 0,
                      gFxBubbleRiseSmallStart, 2);
}

void spawn_fx_bubble_rise_medium(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 26, fx_bubble_rise_medium, FX_SPRITE_BUBBLE, 0, 0, 1, mirrored, 0,
                      gFxBubbleRiseMediumStart, 2);
}

void spawn_fx_bubble_rise_large(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 26, fx_bubble_rise_large, FX_SPRITE_BUBBLE, 0, 0, 1, mirrored, 0,
                      gFxBubbleRiseLargeStart, 2);
}

void spawn_fx_small_star_circle4_spread(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 21, fx_small_star_circle4_spread, FX_SPRITE_SMALL_STAR, 0, 0, 4, mirrored,
                      mirrored, gFxSmallStarCircle4SpreadStart, 2);
}

void spawn_fx_pink_orb_burst(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 5, fx_pink_orb_burst, FX_SPRITE_PINK_ORB, 0, 0, 1, mirrored, mirrored,
                      gFxPinkOrbBurstStart, 1);
}

void spawn_fx_pink_orb_charge(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 141, fx_pink_orb_charge, FX_SPRITE_PINK_ORB, 1, 0, 1, mirrored, mirrored,
                      gFxPinkOrbChargeStart, 2);
}

void spawn_fx_bat_ring12_swirl_up(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 71, fx_bat_ring12_swirl_up, FX_SPRITE_BAT, 0, 0, 12, mirrored, mirrored,
                      gFxBatRing12SwirlUpStart, 4);
}

void spawn_fx_bat_ring3_swirl_up_3(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 71, fx_bat_ring3_swirl_up_3, FX_SPRITE_BAT, 0, 0, 3, mirrored, mirrored,
                      gFxBatRing3SwirlUp3Start, 4);
}

void spawn_fx_bat_ring3_swirl_up_2(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 71, fx_bat_ring3_swirl_up_2, FX_SPRITE_BAT, 0, 0, 3, mirrored, mirrored,
                      gFxBatRing3SwirlUp2Start, 4);
}

void spawn_fx_bat_ring3_swirl_up_1(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 71, fx_bat_ring3_swirl_up_1, FX_SPRITE_BAT, 0, 0, 3, mirrored, mirrored,
                      gFxBatRing3SwirlUp1Start, 4);
}

void spawn_fx_bat_ring3_swirl_up_fast(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 71, fx_bat_ring3_swirl_up_fast, FX_SPRITE_BAT, 0, 0, 3, mirrored, mirrored,
                      gFxBatRing3SwirlUpFastStart, 4);
}

void spawn_fx_coin_toss_bounce_short(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 41, fx_coin_toss_bounce_short, FX_SPRITE_COIN, 0, 0, 1, mirrored, mirrored,
                      gFxCoinTossBounceShortStart, 3);
}

void spawn_fx_coin_spray10_bounce(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 151, fx_coin_spray10_bounce, FX_SPRITE_COIN, 0, 0, 10, mirrored, mirrored,
                      gFxCoinSpray10BounceStart, 5);
}

void spawn_fx_coin_bounce_away(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 131, fx_coin_bounce_away, FX_SPRITE_COIN, 0, 0, 1, mirrored, mirrored,
                      gFxCoinBounceAwayStart, 5);
}

void spawn_fx_blue_coin_bounce_away(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 131, fx_blue_coin_bounce_away, FX_SPRITE_BLUE_COIN, 0, 0, 1, mirrored,
                      mirrored, gFxBlueCoinBounceAwayStart, 5);
}

void spawn_fx_coin_toss_bounce(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 151, fx_coin_toss_bounce, FX_SPRITE_COIN, 0, 0, 1, mirrored, mirrored,
                      gFxCoinTossBounceStart, 3);
}

void spawn_fx_coin_drop_bounce(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 151, fx_coin_drop_bounce, FX_SPRITE_COIN, 0, 0, 1, mirrored, mirrored,
                      gFxCoinDropBounceStart, 3);
}

void spawn_fx_leaf_ring3_swirl_up(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 71, fx_leaf_ring3_swirl_up, FX_SPRITE_LEAF, 0, 0, 3, mirrored, mirrored,
                      gFxLeafRing3SwirlUpStart, 4);
}

void spawn_fx_leaf_ring3_spiral_up(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 181, fx_leaf_ring3_spiral_up, FX_SPRITE_LEAF, 0, 0, 3, mirrored, mirrored,
                      gFxLeafRing3SpiralUpStart, 3);
}

void spawn_fx_flame_hop_grow(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 67, fx_flame_hop_grow, FX_SPRITE_FLAME, 0, 0, 1, mirrored, mirrored,
                      gFxFlameHopGrowStart, 4);
}

void spawn_fx_flame_fly_grow(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 37, fx_flame_fly_grow, FX_SPRITE_FLAME, 0, 0, 1, mirrored, mirrored,
                      gFxFlameFlyGrowStart, 2);
}

void spawn_fx_flame_pair_orbit_80(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 161, fx_flame_pair_orbit_80, FX_SPRITE_FLAME, 0, 0, 2, mirrored, mirrored,
                      gFxFlamePairOrbit80Start, 3);
}

void spawn_fx_flame_pair_orbit_64(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 161, fx_flame_pair_orbit_64, FX_SPRITE_FLAME, 0, 0, 2, mirrored, mirrored,
                      gFxFlamePairOrbit64Start, 3);
}

void spawn_fx_flame_pair_orbit_48(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 161, fx_flame_pair_orbit_48, FX_SPRITE_FLAME, 0, 0, 2, mirrored, mirrored,
                      gFxFlamePairOrbit48Start, 3);
}

void spawn_fx_flame_pair_orbit_32(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 161, fx_flame_pair_orbit_32, FX_SPRITE_FLAME, 0, 0, 2, mirrored, mirrored,
                      gFxFlamePairOrbit32Start, 3);
}

void spawn_fx_flame_pair_orbit_16(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 161, fx_flame_pair_orbit_16, FX_SPRITE_FLAME, 0, 0, 2, mirrored, mirrored,
                      gFxFlamePairOrbit16Start, 3);
}

void spawn_fx_small_star_ball8_tumble(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 241, fx_small_star_ball8_tumble, FX_SPRITE_SMALL_STAR, 0, 0, 8, mirrored,
                      mirrored, gFxSmallStarBall8TumbleStart, 1);
}

void spawn_fx_flame_ball8_tumble_large(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 241, fx_flame_ball8_tumble_large, FX_SPRITE_FLAME, 0, 0, 8, mirrored, mirrored,
                      gFxFlameBall8TumbleLargeStart, 1);
}

void spawn_fx_flame_ball8_tumble(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 241, fx_flame_ball8_tumble, FX_SPRITE_FLAME, 0, 0, 8, mirrored, mirrored,
                      gFxFlameBall8TumbleStart, 1);
}

void spawn_fx_small_flame_ball10_tumble(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 241, fx_small_flame_ball10_tumble, FX_SPRITE_SMALL_FLAME, 0, 0, 10, mirrored,
                      mirrored, gFxSmallFlameBall10TumbleStart, 1);
}

void spawn_fx_small_star_pair_spiral_up(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 61, fx_small_star_pair_spiral_up, FX_SPRITE_SMALL_STAR, 0, 0, 2, mirrored,
                      mirrored, gFxSmallStarPairSpiralUpStart, 2);
}

void spawn_fx_small_star_ring8_hop(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 41, fx_small_star_ring8_hop, FX_SPRITE_SMALL_STAR, 0, 0, 8, mirrored, mirrored,
                      gFxSmallStarRing8HopStart, 5);
}

void spawn_fx_small_star_ring8_implode(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 121, fx_small_star_ring8_implode, FX_SPRITE_SMALL_STAR, 0, 0, 8, mirrored,
                      mirrored, gFxSmallStarRing8ImplodeStart, 3);
}

void spawn_fx_small_star_circle8_implode(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 121, fx_small_star_circle8_implode, FX_SPRITE_SMALL_STAR, 0, 0, 8, mirrored,
                      mirrored, gFxSmallStarCircle8ImplodeStart, 3);
}

void spawn_fx_small_star_ring10_spread(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 31, fx_small_star_ring10_spread, FX_SPRITE_SMALL_STAR, 0, 0, 10, mirrored,
                      mirrored, gFxSmallStarRing10SpreadStart, 2);
}

void spawn_fx_small_star_circle10_spread(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 31, fx_small_star_circle10_spread, FX_SPRITE_SMALL_STAR, 0, 0, 10, mirrored,
                      mirrored, gFxSmallStarCircle10SpreadStart, 2);
}

void spawn_fx_small_star_ring8_pulse(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 71, fx_small_star_ring8_pulse, FX_SPRITE_SMALL_STAR, 0, 0, 8, mirrored,
                      mirrored, gFxSmallStarRing8PulseStart, 3);
}

void spawn_fx_small_star_circle8_pulse(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 71, fx_small_star_circle8_pulse, FX_SPRITE_SMALL_STAR, 0, 0, 8, mirrored,
                      mirrored, gFxSmallStarCircle8PulseStart, 3);
}

void spawn_fx_small_star_circle8_gather(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 31, fx_small_star_circle8_gather, FX_SPRITE_SMALL_STAR, 0, 0, 8, mirrored,
                      mirrored, gFxSmallStarCircle8GatherStart, 3);
}

void spawn_fx_small_star_ring6_hop(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 21, fx_small_star_ring6_hop, FX_SPRITE_SMALL_STAR, 0, 0, 6, mirrored, mirrored,
                      gFxSmallStarRing6HopStart, 5);
}

void spawn_fx_smoke_ring8_swirl_large(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 0, fx_smoke_ring8_swirl_large, FX_SPRITE_SMOKE, 0, 0, 8, mirrored, mirrored,
                      gFxSmokeRing8SwirlLargeStart, 3);
}

void spawn_fx_smoke_ring8_swirl_medium(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 0, fx_smoke_ring8_swirl_medium, FX_SPRITE_SMOKE, 0, 0, 8, mirrored, mirrored,
                      gFxSmokeRing8SwirlMediumStart, 3);
}

void spawn_fx_smoke_ring8_swirl_small(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 0, fx_smoke_ring8_swirl_small, FX_SPRITE_SMOKE, 0, 0, 8, mirrored, mirrored,
                      gFxSmokeRing8SwirlSmallStart, 3);
}

void spawn_fx_sandoon_turn_back(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 17, fx_sandoon_turn_back, FX_SPRITE_SANDOON, 1, 0, 1, mirrored, mirrored,
                      gFxSandoonTurnBackStart, 2);
}

void spawn_fx_sandoon_land(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 12, fx_sandoon_land, FX_SPRITE_SANDOON, 0, 0, 1, mirrored, mirrored,
                      gFxSandoonLandStart, 2);
}

void spawn_fx_sandoon_jump_turned(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 12, fx_sandoon_jump_turned, FX_SPRITE_SANDOON, 1, 0, 1, mirrored, mirrored,
                      gFxSandoonJumpTurnedStart, 2);
}

void spawn_fx_sandoon_turn_over(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 17, fx_sandoon_turn_over, FX_SPRITE_SANDOON, 0, 0, 1, mirrored, mirrored,
                      gFxSandoonTurnOverStart, 2);
}

void spawn_fx_sandoon_land_turned(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 12, fx_sandoon_land_turned, FX_SPRITE_SANDOON, 1, 0, 1, mirrored, mirrored,
                      gFxSandoonLandTurnedStart, 2);
}

void spawn_fx_sandoon_jump(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 12, fx_sandoon_jump, FX_SPRITE_SANDOON, 0, 0, 1, mirrored, mirrored,
                      gFxSandoonJumpStart, 2);
}

void spawn_fx_sand_ball_grow(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 65, fx_sand_ball_grow, FX_SPRITE_SAND_BALL, 0, 0, 1, mirrored, mirrored,
                      gFxSandBallGrowStart, 1);
}

void spawn_fx_glint_shrink(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 9, fx_glint_shrink, FX_SPRITE_GLINT_SMALL, 0, 0, 1, mirrored, mirrored,
                      gFxGlintShrinkStart, 1);
}

void spawn_fx_wiggler_walk(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 121, fx_wiggler_walk, FX_SPRITE_WIGGLER, 5, 0, 1, mirrored, mirrored,
                      gFxWigglerWalkStart, 2);
}

void spawn_fx_pink_smoke_ring4_spread(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 0, fx_pink_smoke_ring4_spread, FX_SPRITE_PINK_SMOKE, 5, 0, 4, mirrored, 0,
                      gFxPinkSmokeRing4SpreadStart, 3);
}

void spawn_fx_small_star_spray5(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 19, fx_small_star_spray5, FX_SPRITE_SMALL_STAR, 0, 0, 5, mirrored, mirrored,
                      gFxSmallStarSpray5Start, 6);
}

void spawn_fx_smoke_sink_right(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 0, fx_smoke_sink_right, FX_SPRITE_SMOKE, 5, 0, 1, 0, 0, gFxSmokeSinkRightStart,
                      4);
}

void spawn_fx_smoke_sink_left(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 0, fx_smoke_sink_left, FX_SPRITE_SMOKE, 5, 0, 1, 0, 0, gFxSmokeSinkLeftStart,
                      4);
}

void spawn_fx_dust_ring12_burst(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 0, fx_dust_ring12_burst, FX_SPRITE_DUST, 0, 0, 12, mirrored, 0,
                      gFxDustRing12BurstStart, 2);
}

void spawn_fx_dust_ring12_spread(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 0, fx_dust_ring12_spread, FX_SPRITE_DUST, 1, 0, 12, mirrored, 0,
                      gFxDustRing12SpreadStart, 2);
}

void spawn_fx_dust_ring8_spread(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 0, fx_dust_ring8_spread, FX_SPRITE_DUST, 0, 0, 8, mirrored, 0,
                      gFxDustRing8SpreadStart, 3);
}

void spawn_fx_smoke_ring4_spread(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 0, fx_smoke_ring4_spread, FX_SPRITE_SMOKE, 0, 0, 4, mirrored, 0,
                      gFxSmokeRing4SpreadStart, 3);
}

void spawn_fx_dust_ring4_spread(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 0, fx_dust_ring4_spread, FX_SPRITE_DUST, 0, 0, 4, mirrored, 0,
                      gFxDustRing4SpreadStart, 3);
}

void spawn_fx_purple_splinter_spray9(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 26, fx_purple_splinter_spray9, FX_SPRITE_PURPLE_SPLINTER, 0, 0, 9, mirrored,
                      mirrored, gFxPurpleSplinterSpray9Start, 6);
}

void spawn_fx_green_splinter_spray9(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 26, fx_green_splinter_spray9, FX_SPRITE_GREEN_SPLINTER, 0, 0, 9, mirrored,
                      mirrored, gFxGreenSplinterSpray9Start, 6);
}

void spawn_fx_speck_circle8_gather(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 21, fx_speck_circle8_gather, FX_SPRITE_SPECK, 0, 0, 8, 0, mirrored,
                      gFxSpeckCircle8GatherStart, 3);
}

void spawn_fx_dust_hold_high(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 0, fx_dust_hold_high, FX_SPRITE_DUST, 5, 0, 1, mirrored, 0, NULL, 0);
}

void spawn_fx_smoke_hold_high(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 0, fx_smoke_hold_high, FX_SPRITE_SMOKE, 5, 0, 1, mirrored, 0, NULL, 0);
}

void spawn_fx_dust_ring8_spread_large(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 0, fx_dust_ring8_spread_large, FX_SPRITE_DUST, 1, 0, 8, mirrored, 0,
                      gFxDustRing8SpreadLargeStart, 3);
}

void spawn_fx_speck_ring4_gather(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 23, fx_speck_ring4_gather, FX_SPRITE_SPECK, 0, 0, 4, 0, mirrored,
                      gFxSpeckRing4GatherStart, 4);
}

void spawn_fx_hot_rock_spray5_low(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 19, fx_hot_rock_spray5_low, FX_SPRITE_ROCK_CHIP, 3, 0, 5, mirrored, mirrored,
                      gFxHotRockSpray5LowStart, 6);
}

void spawn_fx_hot_rock_spray5_high(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 19, fx_hot_rock_spray5_high, FX_SPRITE_ROCK_CHIP, 3, 0, 5, mirrored, mirrored,
                      gFxHotRockSpray5HighStart, 6);
}

void spawn_fx_smoke_hold(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 0, fx_smoke_hold, FX_SPRITE_SMOKE, 4, 0, 1, mirrored, 0, gFxSmokeHoldStart, 1);
}

void spawn_fx_dust_slide_left(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 0, fx_dust_slide_left, FX_SPRITE_DUST, 0, 0, 1, mirrored, 0,
                      gFxDustSlideLeftStart, 2);
}

void spawn_fx_smoke_drift_right(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 0, fx_smoke_drift_right, FX_SPRITE_SMOKE, 0, 0, 1, mirrored, 0,
                      gFxSmokeDriftRightStart, 4);
}

void spawn_fx_smoke_drift_left(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 0, fx_smoke_drift_left, FX_SPRITE_SMOKE, 0, 0, 1, mirrored, 0,
                      gFxSmokeDriftLeftStart, 4);
}

void spawn_fx_dust_drift_right(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 0, fx_dust_drift_right, FX_SPRITE_DUST, 0, 0, 1, mirrored, 0,
                      gFxDustDriftRightStart, 4);
}

void spawn_fx_dust_drift_left(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 0, fx_dust_drift_left, FX_SPRITE_DUST, 0, 0, 1, mirrored, 0,
                      gFxDustDriftLeftStart, 4);
}

void spawn_fx_smoke_trail_large(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 0, fx_smoke_trail_large, FX_SPRITE_SMOKE, 1, 0, 1, mirrored, 0,
                      gFxSmokeTrailLargeStart, 1);
}

void spawn_fx_smoke_trail_small(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 0, fx_smoke_trail_small, FX_SPRITE_SMOKE, 1, 0, 1, mirrored, 0,
                      gFxSmokeTrailSmallStart, 1);
}

void spawn_fx_sunburst_shrink(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 12, fx_sunburst_shrink, FX_SPRITE_SUNBURST, 0, 0, 1, mirrored, mirrored,
                      gFxSunburstShrinkStart, 1);
}

void spawn_fx_white_disc_flash(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 3, fx_white_disc_flash, FX_SPRITE_WHITE_DISC_2, 0, 0, 1, mirrored, mirrored,
                      NULL, 0);
}

void spawn_fx_smoke_circle8_high_slow(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 0, fx_smoke_circle8_high_slow, FX_SPRITE_SMOKE, 1, 0, 8, mirrored, 0,
                      gFxSmokeCircle8HighSlowStart, 2);
}

void spawn_fx_smoke_circle8_high_small(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 0, fx_smoke_circle8_high_small, FX_SPRITE_SMOKE, 1, 0, 8, mirrored, 0,
                      gFxSmokeCircle8HighSmallStart, 2);
}

void spawn_fx_smoke_circle8_high(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 0, fx_smoke_circle8_high, FX_SPRITE_SMOKE, 1, 0, 8, mirrored, 0,
                      gFxSmokeCircle8HighStart, 2);
}

void spawn_fx_dark_smoke_circle8_high(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 0, fx_dark_smoke_circle8_high, FX_SPRITE_DARK_SMOKE, 1, 0, 8, mirrored, 0,
                      gFxDarkSmokeCircle8HighStart, 2);
}

void spawn_fx_smoke_circle8_high_fast(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 0, fx_smoke_circle8_high_fast, FX_SPRITE_SMOKE, 1, 0, 8, mirrored, 0,
                      gFxSmokeCircle8HighFastStart, 2);
}

void spawn_fx_smoke_pair_spread_wider(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 0, fx_smoke_pair_spread_wider, FX_SPRITE_SMOKE, 0, 0, 2, mirrored, mirrored,
                      gFxSmokePairSpreadWiderStart, 2);
}

void spawn_fx_smoke_pair_spread_wide(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 0, fx_smoke_pair_spread_wide, FX_SPRITE_SMOKE, 0, 0, 2, mirrored, mirrored,
                      gFxSmokePairSpreadWideStart, 2);
}

void spawn_fx_smoke_pair_spread_small(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 0, fx_smoke_pair_spread_small, FX_SPRITE_SMOKE, 0, 0, 2, mirrored, 0,
                      gFxSmokePairSpreadSmallStart, 2);
}

void spawn_fx_smoke_pair_spread(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 0, fx_smoke_pair_spread, FX_SPRITE_SMOKE, 0, 0, 2, mirrored, 0,
                      gFxSmokePairSpreadStart, 2);
}

void spawn_fx_speck_hoop8_spread_long(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 21, fx_speck_hoop8_spread_long, FX_SPRITE_SPECK, 0, 0, 8, mirrored, mirrored,
                      gFxSpeckHoop8SpreadLongStart, 2);
}

void spawn_fx_speck_hoop8_spread_medium(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 19, fx_speck_hoop8_spread_medium, FX_SPRITE_SPECK, 0, 0, 8, mirrored, mirrored,
                      gFxSpeckHoop8SpreadMediumStart, 2);
}

void spawn_fx_speck_hoop8_spread_short(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 17, fx_speck_hoop8_spread_short, FX_SPRITE_SPECK, 0, 0, 8, mirrored, mirrored,
                      gFxSpeckHoop8SpreadShortStart, 2);
}

void spawn_fx_hot_rock_spray5(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 19, fx_hot_rock_spray5, FX_SPRITE_ROCK_CHIP, 3, 0, 5, mirrored, mirrored,
                      gFxHotRockSpray5Start, 6);
}

void spawn_fx_speck_spray5(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 19, fx_speck_spray5, FX_SPRITE_SPECK, 0, 0, 5, mirrored, mirrored,
                      gFxSpeckSpray5Start, 4);
}

void spawn_fx_dust_hoop8_spread(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 0, fx_dust_hoop8_spread, FX_SPRITE_DUST, 0, 0, 8, mirrored, 0,
                      gFxDustHoop8SpreadStart, 3);
}

void spawn_fx_dust_hoop8_spread_fast(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 0, fx_dust_hoop8_spread_fast, FX_SPRITE_DUST, 4, 0, 8, mirrored, 0,
                      gFxDustHoop8SpreadFastStart, 3);
}

void spawn_fx_dust_hold(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 0, fx_dust_hold, FX_SPRITE_DUST, 5, 0, 1, mirrored, 0, NULL, 0);
}

void spawn_fx_smoke_hoop8_drift_small(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 0, fx_smoke_hoop8_drift_small, FX_SPRITE_SMOKE, 0, 0, 8, mirrored, 0,
                      gFxSmokeHoop8DriftSmallStart, 3);
}

void spawn_fx_smoke_hoop8_drift_medium(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 0, fx_smoke_hoop8_drift_medium, FX_SPRITE_SMOKE, 0, 0, 8, mirrored, 0,
                      gFxSmokeHoop8DriftMediumStart, 3);
}

void spawn_fx_smoke_hoop8_drift_large(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 0, fx_smoke_hoop8_drift_large, FX_SPRITE_SMOKE, 0, 0, 8, mirrored, 0,
                      gFxSmokeHoop8DriftLargeStart, 3);
}

void spawn_fx_orb_ring4_rise_left(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 15, fx_orb_ring4_rise_left, FX_SPRITE_ORB, 0, 0, 4, 0, mirrored,
                      gFxOrbRing4RiseLeftStart, 3);
}

void spawn_fx_orb_ring4_sink_right(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 15, fx_orb_ring4_sink_right, FX_SPRITE_ORB, 0, 0, 4, 0, mirrored,
                      gFxOrbRing4SinkRightStart, 3);
}

void spawn_fx_orb_ring4_turn(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 19, fx_orb_ring4_turn, FX_SPRITE_ORB, 0, 0, 4, 0, mirrored,
                      gFxOrbRing4TurnStart, 2);
}

void spawn_fx_orb_ring4_rise(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 15, fx_orb_ring4_rise, FX_SPRITE_ORB, 0, 0, 4, 0, mirrored,
                      gFxOrbRing4RiseStart, 2);
}

void spawn_fx_rock_ring4_bounce_low(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 0, fx_rock_ring4_bounce_low, FX_SPRITE_ROCK, 4, 0, 4, mirrored, mirrored,
                      gFxRockRing4BounceLowStart, 7);
}

void spawn_fx_rock_ring4_bounce_high(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 0, fx_rock_ring4_bounce_high, FX_SPRITE_ROCK, 4, 0, 4, mirrored, mirrored,
                      gFxRockRing4BounceHighStart, 7);
}

void spawn_fx_purple_rock_spray10(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 26, fx_purple_rock_spray10, FX_SPRITE_ROCK_CHIP, 0, 0, 10, mirrored, mirrored,
                      gFxPurpleRockSpray10Start, 5);
}

void spawn_fx_purple_rock_spray6(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 16, fx_purple_rock_spray6, FX_SPRITE_ROCK_CHIP, 0, 0, 6, mirrored, mirrored,
                      gFxPurpleRockSpray6Start, 6);
}

void spawn_fx_small_star_ring6_spin_farthest(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 37, fx_small_star_ring6_spin_farthest, FX_SPRITE_SMALL_STAR, 0, 0, 6, mirrored,
                      mirrored, gFxSmallStarRing6SpinFarthestStart, 5);
}

void spawn_fx_small_star_ring6_spin_far(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 27, fx_small_star_ring6_spin_far, FX_SPRITE_SMALL_STAR, 0, 0, 6, mirrored,
                      mirrored, gFxSmallStarRing6SpinFarStart, 5);
}

void spawn_fx_small_star_ring6_spin_mid(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 27, fx_small_star_ring6_spin_mid, FX_SPRITE_SMALL_STAR, 0, 0, 6, mirrored,
                      mirrored, gFxSmallStarRing6SpinMidStart, 5);
}

void spawn_fx_small_star_ring6_spin_near(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 27, fx_small_star_ring6_spin_near, FX_SPRITE_SMALL_STAR, 0, 0, 6, mirrored,
                      mirrored, gFxSmallStarRing6SpinNearStart, 5);
}

void spawn_fx_small_star_ring5_spin(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 34, fx_small_star_ring5_spin, FX_SPRITE_SMALL_STAR, 0, 0, 5, mirrored,
                      mirrored, gFxSmallStarRing5SpinStart, 5);
}

void spawn_fx_big_star_ring5_spread(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 26, fx_big_star_ring5_spread, FX_SPRITE_BIG_STAR, 0, 0, 5, mirrored, mirrored,
                      gFxBigStarRing5SpreadStart, 4);
}

void spawn_fx_white_disc_grow(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 5, fx_white_disc_grow, FX_SPRITE_WHITE_DISC, 0, 0, 1, mirrored, mirrored,
                      gFxWhiteDiscGrowStart, 1);
}
