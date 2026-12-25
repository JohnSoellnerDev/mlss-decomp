#ifndef GUARD_STRUCT_BRO_ACTION_H
#define GUARD_STRUCT_BRO_ACTION_H

/* What a bro is doing on the map (FieldObj.action). During a technique of both, the two have the same action
 * and the comments say what the one behind (Room.back) does. The steps of a technique follow each other, so
 * the code often just counts up.
 *
 * _BLOCKED: he ran into something on the way and falls back. _BACK: he walks up to the one in front again. */
enum BroAction
{
    ACTION_STAND, /* these four: other objects, too */
    ACTION_WALK,
    ACTION_RISE,
    ACTION_FALL,
    BRO_SWIM,

    /* alone */
    BRO_HAMMER_SWING,
    BRO_HAMMER_STOP_HIGH, /* the hammer has stopped, before it was down */
    BRO_HAMMER_STOP_LOW,  /* or on the ground */
    BRO_HAMMER_HIT_HIGH,  /* the same two for the frame in which it hits an object */
    BRO_HAMMER_HIT_LOW,
    BRO_HAND_CHARGE, /* while the button is held */
    BRO_HAND_THROW,
    BRO_HAND_FLAME,
    BRO_APPROACH, /* comes near enough for the hammer or his hand */
    BRO_ACTION_0E,
    BRO_BLINK, /* a battle has begun in the middle of a technique, which is dropped */

    /* high jump (Luigi behind) */
    BRO_HIGH_JUMP_ON_UP, /* jumps on Mario's head */
    BRO_HIGH_JUMP_ON_DOWN,
    BRO_HIGH_JUMP_BLOCKED_UP,
    BRO_HIGH_JUMP_BLOCKED_DOWN,
    BRO_HIGH_JUMP_SPRING, /* pressing him together: the button now throws both up */
    BRO_HIGH_JUMP_MISSED, /* the button came at the wrong moment, he will only hop */

    BRO_HIGH_JUMP_LEAVE,  /* he will jump off */
    BRO_HIGH_JUMP_HOP_UP, /* hops on Mario's head */
    BRO_HIGH_JUMP_HOP_DOWN,
    BRO_HIGH_JUMP_FLY_UP, /* both in the air */
    BRO_HIGH_JUMP_FLY_DOWN,
    BRO_HIGH_JUMP_OFF_UP, /* jumps off */
    BRO_HIGH_JUMP_OFF_DOWN,

    /* spin jump (Mario behind) */
    BRO_SPIN_ON_UP,
    BRO_SPIN_ON_DOWN,
    BRO_SPIN_BLOCKED_UP,
    BRO_SPIN_BLOCKED_DOWN,
    BRO_SPIN_READY, /* stands on Luigi */
    BRO_SPIN_LIFT,  /* both turn and go up a little */
    BRO_SPIN_FLY,
    BRO_SPIN_FALL,
    BRO_SPIN_OFF_UP,
    BRO_SPIN_OFF_DOWN,

    BRO_SPIN_TO_PEG, /* pulled to a peg that they can turn on */
    BRO_SPIN_ON_PEG,
    BRO_SPIN_FROM_PEG, /* shot off by the d-pad */
    BRO_SPIN_TO_WHIRL, /* pulled into a whirlwind */
    BRO_SPIN_WHIRL_UP,
    BRO_SPIN_WHIRL_GLIDE, /* coming down slowly */

    /* Mario full of water, Luigi behind */
    BRO_ACTION_2D,
    BRO_SPRAY_ON_UP, /* Luigi jumps on him, */
    BRO_SPRAY_ON_DOWN,
    BRO_SPRAY_BLOCKED_UP,
    BRO_SPRAY_BLOCKED_DOWN,

    BRO_SPRAY_PRESS,
    BRO_SPRAY_OUT, /* and all the water comes out */
    BRO_SPRAY_STRETCH,
    BRO_SPRAY_OFF_UP,
    BRO_SPRAY_OFF_DOWN,

    BRO_SPIT_SWING, /* a hammer on the back: one shot */
    BRO_SPIT_PAUSE,
    BRO_SPIT_BACK,
    BRO_SPIT_ALL, /* gets rid of it */

    /* Luigi under the ground, Mario behind */
    BRO_BURY_SWING,
    BRO_BURY_PAUSE,
    BRO_BURY_BACK,
    BRO_DIG_OUT, /* Luigi comes out */
    BRO_DIG_OUT_JUMP,
    BRO_BURIED_JUMP_ON_UP, /* the spin jump: Mario jumps where Luigi is and back */
    BRO_BURIED_JUMP_ON_DOWN,
    BRO_BURIED_JUMP_BLOCKED_UP,
    BRO_BURIED_JUMP_BLOCKED_DOWN,
    BRO_BURIED_JUMP_OFF_UP,
    BRO_BURIED_JUMP_OFF_DOWN,

    /* Luigi in a barrel, Mario behind */
    BRO_BARREL_ENTER, /* Luigi has come up below it */
    BRO_BARREL_ENTER_JUMP,
    BRO_BARREL_BREAK, /* Luigi breaks out */
    BRO_BARREL_SWING, /* Mario breaks it */
    BRO_BARREL_PAUSE,
    BRO_BARREL_BACK,
    BRO_ACTION_4C,

    BRO_BARREL_HAND_CHARGE, /* Firebrand does nothing */
    BRO_BARREL_HAND_THROW,
    BRO_BARREL_HAND_FLAME,
    BRO_BARREL_HAND_BACK,

    BRO_BARREL_MOUNT_UP, /* Mario jumps on it */
    BRO_BARREL_MOUNT_DOWN,
    BRO_BARREL_BLOCKED_UP,
    BRO_BARREL_BLOCKED_DOWN,
    BRO_BARREL_RIDE, /* stands on it */
    BRO_BARREL_DISMOUNT_UP,
    BRO_BARREL_DISMOUNT_DOWN,
    BRO_BARREL_BATTLE, /* it breaks below Mario because a battle begins */

    /* mini Mario, Luigi behind */
    BRO_SHRINK_SWING,
    BRO_SHRINK_PAUSE,
    BRO_SHRINK_BACK,

    BRO_GROW_SWING,   /* the next hammer makes him tall again: */
    BRO_GROW_FLAT,    /* he gets wide, */
    BRO_GROW_STRETCH, /* then high */
    BRO_GROW_SETTLE,
    BRO_GROW_BACK,

    BRO_MINI_HAND_CHARGE, /* Thunderhand does nothing */
    BRO_MINI_HAND_THROW,
    BRO_MINI_HAND_FLAME,
    BRO_MINI_HAND_BACK,

    BRO_MINI_JUMP, /* Luigi jumps on him; each knock costs Luigi an HP and gives a coin */
    BRO_MINI_JUMP_BLOCKED_UP,
    BRO_MINI_JUMP_BLOCKED_DOWN,
    BRO_MINI_JUMP_LAND,
    BRO_MINI_JUMP_OFF_UP,
    BRO_MINI_JUMP_OFF_DOWN,
    BRO_MINI_BATTLE, /* gets tall because a battle begins */

    /* dash: Mario burns Luigi, who runs off with him */
    BRO_DASH_CHARGE,
    BRO_DASH_THROW,
    BRO_DASH_FLAME,
    BRO_DASH_SPEED_UP,
    BRO_DASH_RUN,
    BRO_DASH_SLOW_DOWN,
    BRO_DASH_CRASH, /* into a wall or a rock */
    BRO_DASH_CRASH_PAUSE,
    BRO_DASH_FALL,
    BRO_DASH_LANDED,
    BRO_DASH_BACK,

    /* Luigi electrifies Mario: both make the same steps for a while */
    BRO_SYNC_CHARGE,
    BRO_SYNC_THROW,
    BRO_SYNC_FLAME,
    BRO_SYNC_STAND,
    BRO_SYNC_WALK,
    BRO_SYNC_FALL,   /* over an edge; it ends the technique */
    BRO_SYNC_FOLLOW, /* goes after the one who falls */
    BRO_SYNC_LANDED,
    BRO_SYNC_BACK,

    /* Before a technique is learned the other one only gets hurt, turns round and complains.
     * Mario's hammer on Luigi: */
    BRO_SQUASH_LUIGI_SWING,
    BRO_SQUASH_LUIGI_PAUSE,
    BRO_SQUASH_LUIGI_LIFT,
    BRO_SQUASH_LUIGI_RECOVER,
    BRO_SQUASH_LUIGI_WAIT,
    BRO_SQUASH_LUIGI_TURN,
    BRO_SQUASH_LUIGI_COMPLAIN,
    BRO_SQUASH_LUIGI_BACK,

    /* Luigi's hammer on Mario */
    BRO_SQUASH_MARIO_SWING,
    BRO_SQUASH_MARIO_PAUSE,
    BRO_SQUASH_MARIO_LIFT,
    BRO_SQUASH_MARIO_RECOVER,
    BRO_SQUASH_MARIO_WAIT,
    BRO_SQUASH_MARIO_TURN,
    BRO_SQUASH_MARIO_COMPLAIN,
    BRO_SQUASH_MARIO_BACK,

    /* Firebrand on Luigi */
    BRO_BURN_LUIGI_CHARGE,
    BRO_BURN_LUIGI_THROW,
    BRO_BURN_LUIGI_FLAME,
    BRO_BURN_LUIGI_JUMP,
    BRO_BURN_LUIGI_WAIT,
    BRO_BURN_LUIGI_TURN,
    BRO_BURN_LUIGI_COMPLAIN,
    BRO_BURN_LUIGI_BACK,

    /* Thunderhand on Mario */
    BRO_ZAP_MARIO_CHARGE,
    BRO_ZAP_MARIO_THROW,
    BRO_ZAP_MARIO_FLAME,
    BRO_ZAP_MARIO_JUMP,
    BRO_ZAP_MARIO_WAIT,
    BRO_ZAP_MARIO_TURN,
    BRO_ZAP_MARIO_COMPLAIN,
    BRO_ZAP_MARIO_BACK,

    /* surfing: Luigi is the board */
    BRO_SURF_READY,
    BRO_SURF_SET_OUT,
    BRO_SURF_LIE_DOWN,
    BRO_SURF_PUSH_OFF,
    BRO_SURF,
    BRO_SURF_RISE,
    BRO_SURF_FALL,
    BRO_SURF_SPLASH,
    BRO_SURF_TO_WHIRLPOOL,
    BRO_SURF_WHIRL,
    BRO_SURF_SINK,
    BRO_SURF_ASHORE,

    BRO_SURF_OFF_UP, /* Mario jumps down, */
    BRO_SURF_OFF_DOWN,
    BRO_SURF_LIFT_HEAD,
    BRO_SURF_PULL_UP, /* helps him up */
    BRO_SURF_SHAKE_OFF,
    BRO_SURF_BACK,
    BRO_SURF_STOP /* the script goes on */
};

#define ACTION_IN(obj, first, last) ((obj)->action >= (first) && (obj)->action <= (last))

/* What a bro's button does (BroButtonState.action) */
enum BroButton
{
    BUTTON_JUMP,
    BUTTON_HAMMER,
    BUTTON_HAND,
    BUTTON_SPIN_JUMP,
    BUTTON_HIGH_JUMP,
    BUTTON_TALK,
    BUTTON_LOOK,

    BUTTON_MOUNT_BARREL,
    BUTTON_DIG_OUT,
    BUTTON_DISMOUNT_BARREL,
    BUTTON_BREAK_BARREL,
    BUTTON_SURF_RIDE,
    BUTTON_SURF_JUMP,
    BUTTON_NONE
};

/* The list of actions the switch button goes through (BroButtonState.actionSet). Most techniques have
 * none. */
enum BroActionSet
{
    ACTIONS_NORMAL,
    ACTIONS_TALK,
    ACTIONS_LOOK,
    ACTIONS_HIGH_JUMP,
    ACTIONS_SPIN_JUMP,
    ACTIONS_WATER,

    ACTIONS_UNDERGROUND,
    ACTIONS_UNDERGROUND_TALK,
    ACTIONS_UNDERGROUND_NONE,
    ACTIONS_BARREL,
    ACTIONS_BARREL_RIDE,
    ACTIONS_MINI,

    ACTIONS_DASH,
    ACTIONS_SYNC,
    ACTIONS_SQUASH_LUIGI,
    ACTIONS_SQUASH_MARIO,
    ACTIONS_BURN_LUIGI,
    ACTIONS_ZAP_MARIO,
    ACTIONS_SURF_READY,
    ACTIONS_SURF
};

/* What a bro is doing, as the scripts get to know it (FieldObj.u.bro.doing) */
enum BroDoing
{
    DOING_NOTHING,
    DOING_JUMP,
    DOING_SPIN_READY,
    DOING_SPIN,
    DOING_SPIN_FALL,
    DOING_SPIN_FROM_PEG,
    DOING_HIGH_JUMP,
    DOING_HAMMER,
    DOING_HAMMER_USED, /* the swing has hit something */
    DOING_FIREBRAND,
    DOING_THUNDERHAND,
    DOING_MINI, /* and the same as Mini Mario */

    DOING_MINI_HAMMER,
    DOING_MINI_HAMMER_USED,
    DOING_MINI_FIREBRAND,
    DOING_MINI_JUMP,
    DOING_BURIED,
    DOING_DIG_OUT,
    DOING_BARREL,

    DOING_DASH = 0x15,
    DOING_SYNC,
    DOING_FULL_OF_WATER,
    DOING_SPRAY,
    DOING_SPIT, /* the water has hit something */
    DOING_SPIT_ALL,
    DOING_HAND_CHARGE,
    DOING_DASH_SPEED_UP,
    DOING_DASH_SLOW_DOWN
};

#endif /* GUARD_STRUCT_BRO_ACTION_H */
