/* The heroes' attacks, the enemies with theirs, and the battles */

#include "global.h"
#include "battle/actor.h"
#include "battle/bros/bounce_bros.h"
#include "battle/bros/chopper_bros.h"
#include "battle/bros/cyclone_bros.h"
#include "battle/bros/fire_bros.h"
#include "battle/bros/knockback_bros.h"
#include "battle/bros/solo_hammer.h"
#include "battle/bros/solo_hand.h"
#include "battle/bros/solo_jump.h"
#include "battle/bros/splash_bros.h"
#include "battle/bros/swing_bros.h"
#include "battle/bros/thunder_bros.h"
#include "battle/enemies/anuboo.h"
#include "battle/enemies/birdo_and_popple.h"
#include "battle/enemies/blooper.h"
#include "battle/enemies/bob_omb.h"
#include "battle/enemies/boo.h"
#include "battle/enemies/boomerang_bro.h"
#include "battle/enemies/bowletta.h"
#include "battle/enemies/cackletta.h"
#include "battle/enemies/cackletta_soul.h"
#include "battle/enemies/cackletta_soul_hands.h"
#include "battle/enemies/cheep_cheep.h"
#include "battle/enemies/chomp_bro.h"
#include "battle/enemies/chuck_guy.h"
#include "battle/enemies/chuckolator.h"
#include "battle/enemies/clumph.h"
#include "battle/enemies/dry_bones.h"
#include "battle/enemies/early_bosses.h"
#include "battle/enemies/eeker.h"
#include "battle/enemies/fawful.h"
#include "battle/enemies/fawful_laser.h"
#include "battle/enemies/final_battle.h"
#include "battle/enemies/fuzzbush.h"
#include "battle/enemies/glurp.h"
#include "battle/enemies/gold_beanie.h"
#include "battle/enemies/goomba_and_others.h"
#include "battle/enemies/goomdiver.h"
#include "battle/enemies/gritty_goomba.h"
#include "battle/enemies/gunner_guy.h"
#include "battle/enemies/hammer_bro.h"
#include "battle/enemies/hermie.h"
#include "battle/enemies/ice_snifit.h"
#include "battle/enemies/jojora.h"
#include "battle/enemies/jojora_friends.h"
#include "battle/enemies/koopaling_fire.h"
#include "battle/enemies/koopaling_shell.h"
#include "battle/enemies/koopalings.h"
#include "battle/enemies/lakipea.h"
#include "battle/enemies/laser_snifit.h"
#include "battle/enemies/limbo_bro.h"
#include "battle/enemies/magikoopa.h"
#include "battle/enemies/malibut.h"
#include "battle/enemies/mecha_blooper.h"
#include "battle/enemies/mecha_chomp.h"
#include "battle/enemies/mom_piranha.h"
#include "battle/enemies/oho_jee.h"
#include "battle/enemies/oucher_glass.h"
#include "battle/enemies/parabeanie.h"
#include "battle/enemies/pestnut.h"
#include "battle/enemies/piranha_bean.h"
#include "battle/enemies/piranha_plant.h"
#include "battle/enemies/popple.h"
#include "battle/enemies/queen_bean.h"
#include "battle/enemies/queen_bean_punch.h"
#include "battle/enemies/rookie.h"
#include "battle/enemies/rookie_and_popple.h"
#include "battle/enemies/sand_cheep.h"
#include "battle/enemies/sniper_bill.h"
#include "battle/enemies/spiky_snifit.h"
#include "battle/enemies/spiny.h"
#include "battle/enemies/starkiss.h"
#include "battle/enemies/super_fly.h"
#include "battle/enemies/sworm.h"
#include "battle/enemies/tanoomba.h"
#include "battle/enemies/troopea.h"
#include "battle/enemies/trunkle.h"
#include "battle/enemies/virus.h"
#include "battle/enemies/wiggler.h"
#include "battle/enemies/yo_bro.h"
#include "struct/battle_params.h"
#include "struct/bros_attack.h"
#include "struct/enemy_id.h"
#include "struct/items.h"
#include "struct/part_template.h"

u16 gHeroPoseSprites[2][6][3] = {
#include "data/battle/battle_data/gHeroPoseSprites.inc"
};

/* the setups of the enemies, and the reaction codes of their attacks (Attack.codes) */
#include "data/battle/battle_data/gMarioSetup_refs.inc"

BodySetup gMarioSetup = {
#include "data/battle/battle_data/gMarioSetup.inc"
};

BodySetup gLuigiSetup = {
#include "data/battle/battle_data/gLuigiSetup.inc"
};

/* the reaction codes of the attacks of the heroes */
#include "data/battle/battle_data/gItemEffects_refs.inc"

u16 gItemEffects[] = {
#include "data/battle/battle_data/gItemEffects.inc"
};

u16 gItemSpriteList[] = {
#include "data/battle/battle_data/gItemSpriteList.inc"
};

/* the attacks of each enemy, and the texts of the Bros. Attacks */
#include "data/battle/battle_data/gMarioSoloAttacks_refs.inc"

Attack gMarioSoloAttacks[] = {
#include "data/battle/battle_data/gMarioSoloAttacks.inc"
};

BrosAttack gMarioBrosAttacks[] = {
#include "data/battle/battle_data/gMarioBrosAttacks.inc"
};

Attack gLuigiSoloAttacks[] = {
#include "data/battle/battle_data/gLuigiSoloAttacks.inc"
};

BrosAttack gLuigiBrosAttacks[] = {
#include "data/battle/battle_data/gLuigiBrosAttacks.inc"
};

/* the names of the enemies, and the sprites that each may load */
#include "data/battle/battle_data/gPartTemplates_refs.inc"

PartTemplate gPartTemplates[] = {
#include "data/battle/battle_data/gPartTemplates.inc"
};

BattlePlace gBattleLayouts[][6] = {
#include "data/battle/battle_data/gBattleLayouts.inc"
};

#include "data/battle/battle_data/gBattles_refs.inc"

BattleEntry gBattles[] = {
#include "data/battle/battle_data/gBattles.inc"
};

BattleGfxSizes gBattleGfxSizes[] = {
#include "data/battle/battle_data/gBattleGfxSizes.inc"
};
