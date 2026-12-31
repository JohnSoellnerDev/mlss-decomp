#ifndef GUARD_STRUCT_SCRIPT_H
#define GUARD_STRUCT_SCRIPT_H

#include "global.h"
#include "struct/game_vars.h"
#include "struct/task.h"

struct Room;
struct TextLayer;

/* ScriptThread.caller: the game itself started the script */
#define NO_CALLER 0xFF

/* What the scripts give in place of the number of an object or a battle slot */
#define SCRIPT_OWN_OBJECT 0x3F /* the one whose script it is */
#define SCRIPT_ANY_OBJECT 0x3F

/* ScriptThread.flags: a thread runs while SCRIPT_RUNNING is set and it waits for nothing. */
enum ScriptThreadFlags
{
    SCRIPT_RUNNING = 0x0001,
    SCRIPT_WAIT_MOVE = 0x0002,     /* until its object's scripted move (menu: tween) ends */
    SCRIPT_PAUSED = 0x0004,        /* until the script it called ends */
    SCRIPT_RESUME_CALLER = 0x0008, /* unpause thread `caller` when the script ends */
    SCRIPT_WAIT_TIMER = 0x0010,    /* until waitTimer runs out (ScriptCommands::thread_count_wait) */
    SCRIPT_WAIT_ANIM = 0x0020,     /* until its object's animation has played waitTimer times */
    SCRIPT_WAIT_MOTION = 0x0040,   /* until its object's motion ends */
    SCRIPT_SUSPENDED = 0x0080,     /* its object is held: no wait counts down */
    SCRIPT_WAIT_SCROLL = 0x0100    /* until the camera has scrolled to its target */
};

/* Script variables 0-15 belong to the thread, 16-52 to the running task's state (vars), 53-60 to the
 * save block. */
#define SCRIPT_STATE_VARS 37
#define VAR_TEXT_NUMBER   52 /* the number that a text inserts */

/* One script thread. Script addresses are kept as words, as the commands hold them. */
struct ScriptThread
{
    u32 pc;
    u32 end;    /* the script is over when pc gets here */
    u32 nextPc; /* script queued behind this one, 0: none */
    u32 nextEnd;
    u32 returnPc; /* set by a call command */
    u32 cmdStart; /* the command being run: pc = cmdStart runs it again next frame */

    s32 vars[16];
    s32 loopCounters[16]; /* loopDepth of them are in use */
    u32 switchValue;      /* the value the case commands compare with */
    s32 waitTimer;

    u16 flags; /* enum ScriptThreadFlags */
    u16 nextFlags;
    u8 caller; /* the thread that started this one, or NO_CALLER */
    u8 nextCaller;
    u8 loopDepth;
    u8 command;
};

/* A speed in the arguments of a command: whole pixels per frame, or ARG_FRACTION | n for n/16 */
#define ARG_FRACTION      0x40
#define ARG_FRACTION_MASK 0xF

/* The commands that the scripts of the field, the menus and the battle share */
class ScriptCommands
{
public:
    u32 cmd_text_box(struct TextLayer *text, void *unused, s32 *args);
    u32 cmd_screen_timer(void *unused1, s32 *args);
    u32 cmd_change_bro_stats(void *unused1, s32 *args);
    u32 cmd_set_bros_attack(void *unused, s32 *args);
    u32 cmd_change_goods(struct ScriptThread *thread, s32 *args, s32 *vars);
    u32 cmd_set_var_goods(struct ScriptThread *thread, s32 *args, s32 *vars);
    u32 cmd_loop_next(struct ScriptThread *thread, struct LoopNextCmd *cmd);
    u32 cmd_end(struct ScriptThread *thread);
    u8 cmd_return(struct ScriptThread *thread);
    u32 cmd_branch_or_call(struct ScriptThread *thread, s32 *record);
    u32 cmd_wait(struct ScriptThread *thread, s32 *count);
    u32 cmd_text_box_at(struct TextLayer *text, void *unused, struct TextBoxCmd *cmd);
    u32 cmd_wait_text(struct TextLayer *text, struct ScriptThread *thread, s32 *args);
    u32 cmd_close_text(struct TextLayer *text, void *unused, s32 *slotArg);
    u32 cmd_text_pause(struct TextLayer *text, struct ScriptThread *thread, s32 *args);
    u32 cmd_set_cancel_choice(void *unused, s32 *args);
    u32 cmd_music(struct ScriptThread *thread, s32 *args);
    u32 cmd_music_with_volume(void *unused, s32 *args);
    u32 cmd_sound(struct ScriptThread *thread, s32 *args);
    u32 cmd_set_sound_volume(void *unused, s32 *rec);
    u32 cmd_branch_if_text_open(struct TextLayer *text, struct ScriptThread *thread, s32 *args);
    u32 cmd_branch_if_choice(struct ScriptThread *thread, s32 *args);
    u32 cmd_set_var_choice(struct ScriptThread *thread, s16 *varIndex, s32 *vars);
    u32 cmd_hide_emote(struct Emotes *table, void *unused, s32 *id);
    u32 cmd_wait_emote(struct Emotes *table, struct ScriptThread *thread, s32 *id);
    u32 cmd_set_timer_time(void *unused, s32 *args);
    u32 cmd_set_timer_direction(void *unused, s32 *args);
    u32 cmd_set_timer_pos(void *unused, s32 *args);
    u32 cmd_set_var_timer(struct ScriptThread *thread, s32 *args, s32 *vars);
    u32 cmd_set_var_bro_stat(struct ScriptThread *thread, s32 *args, s32 *vars);
    u32 cmd_set_var(struct ScriptThread *thread, struct SetVarCmd *cmd, s32 *vars, u32 *localFlags,
                    u32 *threadFlags);
    u32 cmd_branch_if(struct ScriptThread *thread, struct BranchIfCmd *cmd);
    u32 cmd_press_keys(void *unused, s32 *src);
    u32 cmd_turn_dpad(void *unused, u8 *mode);
    u32 cmd_menu_block_keys(void *unused, s32 *src);
    u32 cmd_set_var_keys(struct ScriptThread *thread, struct SetVarKeysCmd *cmd, s32 *vars);
    u32 cmd_set_var_keys_fired(struct ScriptThread *thread, struct VarCmd *cmd, s32 *vars);
    u32 cmd_branch_if_keys(struct ScriptThread *thread, struct BranchIfKeysCmd *cmd);
    u32 cmd_branch_if_keys_fired(struct ScriptThread *thread, struct BranchIfKeysCmd *cmd);
    u32 cmd_set_key_sounds(void *unused, u16 *rec);
    u32 cmd_set_var_random(struct ScriptThread *thread, struct VarCmd *cmd, s32 *vars);
    u32 cmd_branch_random(struct ScriptThread *thread, s32 *table);
    u32 cmd_loop_start(struct ScriptThread *thread, s32 *src);
    u32 cmd_switch(struct ScriptThread *thread, s32 *value);
    u32 cmd_loop_leave(struct ScriptThread *thread);
    u32 cmd_case(struct ScriptThread *thread, struct CaseCmd *cmd);
    u32 cmd_system(void *unused, s32 *mode_ptr);
    u32 cmd_rumble(void *unused, s32 *rec);
    u32 cmd_set_var_language(struct ScriptThread *thread, struct VarCmd *cmd, s32 *vars);
    u8 compare(u8 op, s32 a, s32 b);
    void thread_count_wait(struct ScriptThread *thread);
    void direction_offset(s32 *args, s32 *outX, s32 *outY, s32 *outZ);
    u8 direction_octant(s32 from_x, s32 from_y, s32 to_x, s32 to_y);
    bool thread_wait_for_anim(struct ScriptThread *thread, struct Sprite *sprite, u8 wait, u8 flip);
    void thread_start_script(struct ScriptThread *thread, u32 pc, u32 end, u16 flags, u8 caller);
    void thread_queue_script(struct ScriptThread *thread, u32 pc, u32 end, u16 flags, u8 caller);
    void thread_clear_queued(struct ScriptThread *thread, struct ScriptThread *caller);
    void thread_set_script(struct ScriptThread *thread, u32 pc, u32 end, u16 flags, u8 caller);
    void thread_set_queued(struct ScriptThread *thread, u32 pc, u32 end, u16 flags, u8 caller);
};

/* The task the field's scripts run in; its parent is the room. */
class ScriptTask : public Task, public ScriptCommands
{
public:
    ScriptTask(u8 prio, const char *tag);
    ~ScriptTask();
    void update_objects();
    void count_anim(struct FieldObj *obj, struct ScriptThread *thread);
    void start_on_free(struct FieldObj *obj, u8 mode, u32 pc);
    bool next_command(struct FieldObj *obj, struct ScriptThread *thread);
    s8 run_command(struct FieldObj *obj, struct ScriptThread *thread, s32 *args);
    s8 cmd_start_object_script(struct FieldObj *own, struct ScriptThread *thread, s32 *args, u8 caller);
    s8 cmd_start_thread(struct ScriptThread *unused, s32 *args);
    s8 cmd_stop_thread(struct ScriptThread *thread, s32 *args);
    s8 cmd_set_object_flag(struct Enemy *obj, void *unused, s32 *args);
    s8 cmd_set_object_value(struct FieldObj *obj, void *unused, s32 *args);
    s8 cmd_entry_set_flag(void *unused, s32 *args);
    s8 cmd_entry_set_value(void *unused, s32 *args);
    s8 cmd_set_camera_target(void *unused1, s32 *args);
    s8 cmd_entry_show_frame(void *unused, s32 *args);
    u32 cmd_play_sprite_anim_then_idle(struct FieldObj *obj, struct ScriptThread *thread, s32 *args);
    u32 cmd_entry_play_sprite_anim_then_idle(void *unused1, struct EntryPlaySpriteCmd *args);
    s8 cmd_set_party_sprite(void *unused, s32 *args);
    s8 cmd_block_keys(struct FieldObj *obj, struct ScriptThread *thread, s32 *args);
    s8 cmd_branch_if_entry(struct ScriptThread *thread, s32 *args);
    s8 cmd_swing_to_point(struct FieldObj *obj, struct ScriptThread *thread, struct SwingToPointCmd *args);
    s8 cmd_swing_to_entry(struct FieldObj *obj, struct ScriptThread *thread, struct SwingToEntryCmd *args);
    s8 cmd_turn_object(struct FieldObj *obj, struct ScriptThread *thread, s32 *args);
    s8 cmd_set_wander_area(struct FieldObj *obj, void *unused2, s32 *args);
    s8 cmd_set_path_point(struct FieldObj *obj, void *unused2, struct PathPointCmd *args);
    s8 cmd_set_orbit_sectors(struct Enemy *obj, struct ScriptThread *thread, s32 *args);
    s8 cmd_set_behaviour_value(struct Enemy *obj, void *unused2, s32 *args);
    s8 cmd_set_behaviour_values(struct Enemy *obj, void *unused2, s32 *args);
    s8 cmd_set_behaviour(struct FieldObj *obj, void *unused2, s32 *args);
    s8 cmd_set_behaviour_and_sensor(struct Enemy *obj, void *unused2, s32 *args);
    s8 cmd_scroll_to_entry(struct ScriptThread *thread, struct ScrollToEntryCmd *args);
    s8 cmd_start_motion(struct FieldObj *obj, void *unused2, s32 *args);
    s8 cmd_start_shake(void *unused1, s32 *args);
    s8 cmd_show_speech_box(void *unused, s32 *args);
    s8 cmd_show_emote(void *unused, s32 *args);
    s8 cmd_bros_formation(struct ScriptThread *thread, s32 *args);
    s8 cmd_branch_if_bros(struct ScriptThread *thread, s32 *args);
    s8 cmd_set_enemy_defeated(void *unused1, s32 *args);
    s8 cmd_set_object_or_room_flag(void *unused, s32 *args);
    s8 cmd_set_var_room_value(struct ScriptThread *thread, s32 *args, s32 *vars);
    s8 cmd_set_var_object_property(struct ScriptThread *thread, struct ObjectPropCmd *cmd, s32 *vars);
    s8 cmd_set_watch_rect(void *unused1, s32 *args);
    s8 cmd_set_watch_box(void *unused1, s32 *args);
    s8 cmd_start_watch(struct FieldObj *obj, struct ScriptThread *thread, s32 *args);
    bool run_thread(struct FieldObj *obj, struct ScriptThread *thread);
    void check_scroll(void *unused, struct ScriptThread *thread);
    void check_move(struct FieldObj *obj, struct ScriptThread *thread);
    void check_jump(struct FieldObj *obj, struct ScriptThread *thread);
    void thread_start_queued(struct ScriptThread *thread);
    bool obj_move_is_free(struct FieldObj *obj);
    s8 cmd_pause_object_script(struct ScriptThread *unused, s32 *args);
    s8 cmd_wait_object_script(struct FieldObj *objRef, struct ScriptThread *thread, s32 *rec, u8 caller,
                              u16 count);
    s8 cmd_stop_object_script(struct ScriptThread *unused, s32 *args);
    s8 cmd_allow_second_event(void *unused1, s32 *args);
    s8 cmd_branch_if_thread_runs(struct ScriptThread *thread, s32 *args);
    s8 cmd_set_var_thread_runs(struct ScriptThread *thread, s32 *args, s32 *vars);
    s8 cmd_branch_if_last_script(struct ScriptThread *thread, s32 *args);
    s8 cmd_branch(struct ScriptThread *thread, s32 *src);
    s8 cmd_set_move_stops(struct FieldObj *obj, struct ScriptThread *thread, s32 *args);
    s8 cmd_set_palette_slot(struct FieldObj *obj, void *unused, s32 *args);
    s8 cmd_flip_object(struct FieldObj *obj, void *unused, s32 *args);
    s8 cmd_use_up_block(struct FieldObj *obj, void *unused2, s32 *kind);
    u32 cmd_play_sprite_anim(struct FieldObj *obj, struct ScriptThread *thread, s32 *args);
    s8 cmd_show_sprite_anim(struct FieldObj *obj, struct ScriptThread *thread, s32 *args);
    u32 cmd_play_anim(struct FieldObj *obj, struct ScriptThread *thread, s32 *args);
    s8 cmd_show_anim(struct FieldObj *obj, void *unused2, s32 *args);
    s8 cmd_set_leader(void *unused, s32 *args);
    s8 cmd_entry_restore_sprite(void *unused, s32 *args);
    s8 cmd_entry_set_state(void *unused, s32 *args);
    u32 cmd_entry_play_sprite_anim(void *unused, struct EntryChangeSpriteCmd *args);
    s8 cmd_entry_show_sprite_anim(void *unused, s32 *args);
    u32 cmd_entry_play_anim(void *unused, s32 *args);
    s8 cmd_entry_show_anim(void *unused, s32 *args);
    u32 cmd_play_anim_then_idle(struct FieldObj *obj, struct ScriptThread *thread, s32 *args);
    u32 cmd_entry_play_anim_then_idle(void *unused, s32 *args);
    s8 cmd_set_palette_anim(struct FieldObj *obj, void *unused2, u16 *args);
    s8 cmd_control_palette_anim(struct FieldObj *obj, void *unused2, s32 *args);
    s8 cmd_entry_set_palette_anim(void *unused, s32 *args);
    s8 cmd_entry_control_palette_anim(void *unused, s32 *args);
    s8 cmd_move_object(struct FieldObj *obj, struct ScriptThread *thread, s32 *args);
    s8 cmd_move_in_direction(struct FieldObj *obj, struct ScriptThread *thread, s32 *args);
    s8 cmd_move_to_entry(struct FieldObj *obj, struct ScriptThread *thread, s32 *args);
    s8 cmd_place_at_point(struct FieldObj *obj, void *unused2, struct PlaceArgs *args);
    s8 cmd_place_at_entry(struct FieldObj *obj, void *unused2, s32 *args);
    s8 cmd_move_beside_entry(struct FieldObj *obj, struct ScriptThread *thread, s32 *args);
    s8 cmd_jump(struct FieldObj *obj, struct ScriptThread *thread, s32 *args);
    s8 cmd_branch_if_jumping(struct FieldObj *obj, struct ScriptThread *thread, s32 *args);
    s8 cmd_branch_if_entry_jumping(struct ScriptThread *thread, s32 *args);
    s8 cmd_tween_scale(struct FieldObj *obj, void *unused2, s32 *args);
    s8 cmd_tween_rotation(struct FieldObj *obj, void *unused2, s32 *args);
    s8 cmd_control_tweens(struct FieldObj *obj, struct ScriptThread *thread, s32 *args);
    s8 cmd_set_wander_lengths(struct Enemy *obj, void *unused2, s32 *args);
    s8 cmd_set_move_points(struct Enemy *obj, void *unused2, s32 *args);
    s8 cmd_change_room_cells(void *unused, struct ChangeRoomArgs *args);
    s8 cmd_change_room(void *unused, struct ChangeRoomArgs *args);
    s8 cmd_scroll_camera(struct ScriptThread *thread, s32 *args);
    s8 cmd_set_layer_speeds(void *unused, s32 *args);
    s8 cmd_scroll_to_leader(struct ScriptThread *thread, s32 *args);
    s8 cmd_wait_motion(struct FieldObj *obj, struct ScriptThread *thread);
    s8 cmd_change_map(void *unused, u16 *args);
    s8 cmd_start_map_animation(void *unused, u16 *args);
    s8 cmd_start_map_palette_anim(void *unused, u8 *args);
    s8 cmd_stop_map_palette_anim(void *unused, u8 *args);
    s8 cmd_stop_shake(void *unused1, s32 *args);
    s8 cmd_wait_shake(struct ScriptThread *thread, s32 *args);
    s8 cmd_set_map_change_flag(void *unused1, s32 *args);
    s8 cmd_set_camera_centered(void *unused, s32 *args);
    s8 cmd_fade_screen(void *unused, s32 *args);
    s8 cmd_fade_palettes(void *unused, s32 *args);
    s8 cmd_fade_palettes_to_colour(void *unused, s32 *args);
    s8 cmd_wait_fade(struct ScriptThread *thread);
    s8 cmd_control_fade(void *unused, s32 *args);
    s8 cmd_open_menu(void *unused, s32 *args);
    s8 cmd_end_game(void *unused, s32 *args);
    s8 cmd_branch_if_inventory_empty(struct ScriptThread *thread, s32 *args);
    s8 cmd_allow_switch(void *unused, s32 *args);
    s8 cmd_wait_bros_together(struct ScriptThread *thread, s32 *args);
    s8 cmd_control_spin(struct ScriptThread *thread, s32 *args);
    s8 cmd_control_pair(void *unused, s32 *args);
    s8 cmd_set_pair_move(void *unused, s32 *args);
    s8 cmd_room_display(void *unused, s32 *args);
    s8 cmd_wait_room_transition(struct ScriptThread *thread);
    s8 cmd_wait_bros_action(struct ScriptThread *thread);
    s8 cmd_revive_enemies(void *unused, s32 *args);
    s8 cmd_set_var_direction(struct ScriptThread *thread, struct VarDirCmd *cmd, s32 *vars);
    s8 cmd_set_var_map_cell(struct ScriptThread *thread, s32 *args, s32 *vars);
    s8 cmd_set_var_contact_keys(struct ScriptThread *thread, s32 *args, s32 *vars);
    s8 cmd_set_watch_object(void *unused, s32 *args);
    s8 cmd_stop_watch(struct FieldObj *obj, struct ScriptThread *thread, s32 *args);
    s8 cmd_branch_if_condition(struct FieldObj *obj, struct ScriptThread *thread, s32 *args);
    void wait_for_move(struct FieldObj *obj, struct ScriptThread *thread, u32 unused);
};

/* Runs the field's scripts */
class FieldScript : public virtual ScriptTask
{
public:
    FieldScript(u8 prio, const char *tag);
    ~FieldScript();
    virtual void run();
    void update_sprites();
    void start_room(u32 pc);
    void start_object_event(u8 index, u32 pc, u8 dir, u8 contact, u8 turns, u16 scriptId);
    void init_text(u16 screenOfs, u16 charOfs);
    void reset();
    void update_waits();
    void step_shake();
    void step_motions();
    void clear_text_box();
    void start_event(u32 pc, u8 arg, u16 scriptId);
    void restart_object(u8 idx, u32 pc);
    void init_sprites(u16 timerTile, u8 timerPalette);
    void free_text();
};

/* Runs the side thread */
class SideScript : public virtual ScriptTask
{
public:
    SideScript(u8 prio, const char *tag);
    ~SideScript();
    virtual void run();
    void update_waits();
};

/* One of the four motions that move a point toward a target (positions in 1/0x100 pixels). */
struct MotionSlot
{
    s32 x;
    s32 y;
    s32 xBase; /* x rounded down to a whole pixel, at most 0xFF behind it */
    s32 yBase;
    s16 xLim; /* target, in pixels */
    s16 yLim;

    s32 vx;
    s32 vy;
    u8 owner; /* what started it, see enum FieldThreadId */
    u8 filler1D[0x20 - 0x1D];
};

/* How a command starts a script in another thread: the numbers are bits */
enum ScriptStart
{
    START_HERE = 0,     /* the script follows here; this thread goes on behind it */
    START_AND_WAIT = 1, /* this thread waits for its end */
    START_AT_ADDRESS = 2,
    START_QUEUED = 4 /* it comes later if the other thread runs one */
};

/* Which thread a script gets (ScriptTask::cmd_start_thread, ScriptWatch.mode) */
enum ScriptPlace
{
    PLACE_ROOM,
    PLACE_SIDE,
    PLACE_EVENT_1, /* the second one if it is busy */
    PLACE_EVENT_2, /* if scripts may overlap */
    PLACE_OBJECT /* (ScriptWatch) that of the object; any higher number: the first one of all that is free */
};

#define WATCH_BRO (-1) /* WatchBox.entry: the bro picked by ScriptWatch.useLeader */

/* A box a watch checks, and what has to be in it */
struct WatchBox
{
    /* left, right, front and back (its edges, or how far it reaches from the object); above, below */
    s16 box[6];
    s8 entry; /* a field object's entry index, or WATCH_BRO */
    u8 fillerD[3];
};

/* After `delay` frames, when gScriptConditions[kind] returns `expect` for it, `script` is started
 * (ScriptTask::start_on_free) and the watch is turned off. */
struct ScriptWatch
{
    struct FieldObj *obj;
    u32 script;

    u8 delay;
    u8 kind;
    u8 mode; /* on which thread, see ScriptTask::start_on_free */
    u8 expect    : 1;
    u8 useLeader : 1; /* for WATCH_BRO: the leading bro, else the active one (Room::find_able_bro) */
    u8           : 6;
    struct WatchBox boxes[2];
};

/* Script threads of the field. An object's own thread has the id FIELD_THREAD_OBJECT + its entry index. */
enum FieldThreadId
{
    FIELD_THREAD_ROOM,
    FIELD_THREAD_EVENT_1,
    FIELD_THREAD_EVENT_2, /* only while eventsOverlap is set */
    FIELD_THREAD_SIDE,    /* a script beside the others, in a task of its own (Room.sideScript) */
    FIELD_THREAD_OBJECT
};

/* ScriptThread.flags of the field's scripts */
#define FIELD_SCRIPT_THEN_IDLE   0x0200 /* with SCRIPT_WAIT_ANIM: the object goes back to state 0 after it */
#define FIELD_SCRIPT_BEHAVE      0x0400 /* the object does what its ai.state says */
#define FIELD_SCRIPT_ENEMY_MOVES 0x0800 /* the enemy is on its way (enemy_check_move) */

/* Script variables the field sets */
#define FIELD_VAR_LEAD_HERO     46 /* which bro leads */
#define FIELD_VAR_TEXT_ITEM     50 /* the item whose name a text inserts */
#define FIELD_VAR_START_ARG     47 /* the object an event script was started for */
#define FIELD_VAR_CAMERA_TARGET 48 /* entry index of the object the camera follows */
#define FIELD_VAR_TOUCH         49 /* from where the bro touched the object: enum Dir8, or as follows */
#define TOUCH_CONTACT           7  /* plus OBJ_ABOVE or OBJ_BELOW: that is where the bro is */
#define FIELD_VAR_OBJECT        51 /* entry index of the object whose thread runs */

/* How the screen shakes (FieldScriptState.shakeMode) */
enum ShakeMode
{
    SHAKE_OFF,
    SHAKE_SETTLE, /* stops once the offset is back within one step of 0 */
    SHAKE_ON
};

/* State of the field's scripts (gFieldScript). */
struct FieldScriptState
{
    struct ScriptThread threads[4]; /* enum FieldThreadId */

    struct MotionSlot motions[4];
    struct ScriptWatch watches[8];
    struct ScriptWatch query; /* what ScriptTask::cmd_branch_if_condition asks for */

    u16 *mapBuf; /* tile map of the text layer */
    s32 vars[SCRIPT_STATE_VARS];
    u8 heldObj[2];     /* the object that waits while event thread 1, 2 runs */
    u8 heldHeading[2]; /* and the heading it goes back to */
    u8 curThread;      /* enum FieldThreadId */
    s8 watchDelay;     /* frames until the watches are looked at */
    u16 watchMask;     /* bit i: watches[i] is on */
    u16 scriptId;      /* the last script an object started */
    u32 heldMask;      /* bit i: heldObj[i] is set */
    u16 keys[3];       /* the keys that are blocked: [0] for everything, [1] by one thread */

    u16 eventsOverlap : 1; /* event thread 2 takes a script while thread 1 runs */
    u16 keysSet       : 1;
    u16 keysForAll    : 1; /* keys[0] is in use */
    u16 keysThread    : 3; /* the thread that set keys[1] */
    u16 brosMarked    : 2; /* bit i: a script changed what bro i collides with, so that stays */
    u16               : 1;
    u16 motionMask    : 4; /* bit i: motions[i] runs */
    u16 unused55B_5   : 2; /* only cleared */
    u16               : 1;
    u8 filler55C;

    s8 shakeStep;          /* the scene swings between -shakeAmp and shakeAmp */
    u16 shakeCount    : 6; /* swings left */
    u16 shakeAmp      : 7;
    u16 shakeMode     : 2; /* enum ShakeMode */
    u16 shakeVertical : 1;
};

/* Script variable the menu scripts set: the sprite whose thread runs */
#define MENU_VAR_SLOT 51

/* What MenuScript::mode returns */
enum MenuScriptMode
{
    MENU_SCRIPT_OVER,
    MENU_SCRIPT_RETURNED, /* the script gave the screen back with cmd_menu_return */
    MENU_SCRIPT_RUNNING
};

/* State of the menu scripts: the main thread and one per sprite of the screen (struct TweenEntry). */
struct MenuScriptState
{
    struct ScriptThread threads[13];

    struct Sprite *sprites[32]; /* made by MenuScript::cmd_load_sprite to have their graphics unpacked */
    s32 vars[SCRIPT_STATE_VARS];
    u32 localFlags;
    u8 curThread;
    u8 mode;            /* enum MenuScriptMode */
    u8 spriteAdded : 1; /* one of them was made this frame */
    u8 spriteCount : 7;
    u8 usesTweens  : 1; /* the screen's 12 sprites belong to the script */
    u8 unused      : 7;
    u8 filler9A4[4];
};

/* A menu script task (MenuScript()); its parent is the menu screen. */
class MenuScript : public Task, public ScriptCommands
{
public:
    struct Emotes *emotes; /* the sprites shown over the text box */
    struct MenuScriptState *state;
    struct TextLayer *text;

    MenuScript(u32 prio, const char *tag);
    ~MenuScript();
    virtual void run();
    void speech_box_at(s32 x, s32 y, u32 text);
    struct TileHeap *init_text(u8 layer, u8 pal, u32 vramAddr, u32 textSize, u16 *gfx, u16 bgArg,
                               u32 timerTile, u8 timerPalette, u8 keepTweens);
    void update_waits();
    void reset();
    void close_text();
    void start(u32 pc);
    void clear();
    void freeze();
    void stop();
    u8 mode();
    void step_move(struct ScriptThread *thread, u8 slot);
    void count_anim(struct ScriptThread *thread, u8 index);
    void clear_threads();
    void free_sprites();
    bool run_thread(struct ScriptThread *thread);
    void menu_slot_save_sprite(u8 index);
    void menu_slot_restore_sprite(u8 idx);
    bool next_command(struct ScriptThread *thread);
    s8 run_command(struct ScriptThread *thread, s32 *args);
    u32 cmd_menu_start_slot_script(struct ScriptThread *thread, s32 *args, u8 caller);
    u32 cmd_own_set_shown(void *unused, s32 *args);
    u32 cmd_menu_own_set_value(void *unused, s32 *args);
    u32 cmd_menu_slot_set_value(void *unused, s32 *args);
    u32 cmd_menu_slot_play_sprite_anim(struct ScriptThread *thread, s32 *args);
    u32 cmd_menu_own_move(struct ScriptThread *thread, struct TweenMoveCmd *args);
    u32 cmd_menu_own_set_position(void *unused, struct TweenPlaceCmd *args);
    u32 cmd_speech_box(struct TextLayer *unused1, void *unused2, s32 *args);
    u32 cmd_own_show_emote(void *unused, s32 *args);
    u32 cmd_menu_pause_slot_script(void *unused, s32 *args);
    u32 cmd_menu_wait_slot_script(struct ScriptThread *thread, s32 *args, u8 caller);
    u32 cmd_slot_set_shown(void *unused, s32 *args);
    u32 cmd_menu_stop_slot_script(void *unused, s32 *args);
    u32 cmd_start_side_script(void *unused, s32 *args);
    u32 cmd_menu_own_play_sprite_anim(struct ScriptThread *thread, s32 *args);
    u32 cmd_menu_own_show_sprite_anim(void *unused, s32 *args);
    u32 cmd_menu_own_play_anim(struct ScriptThread *thread, s32 *args);
    u32 cmd_menu_own_show_anim(void *unused, s32 *args);
    u32 cmd_menu_slot_show_sprite_anim(void *unused, s32 *args);
    u32 cmd_menu_slot_play_anim(struct ScriptThread *thread, s32 *args);
    u32 cmd_menu_slot_show_anim(void *unused, s32 *args);
    u32 cmd_menu_slot_show_frame(void *unused, s32 *args);
    u32 cmd_load_sprite(void *unused, s32 *args);
    u32 cmd_menu_wait_unpacking(struct ScriptThread *thread);
    u32 cmd_menu_return(struct ScriptThread *thread, s32 *args);
    u32 cmd_show_cursor(void *unused, s32 *args);
    u32 cmd_menu_own_move_in_direction(struct ScriptThread *thread, s32 *args);
    u32 cmd_wait_and_resume(struct ScriptThread *thread);
    u32 cmd_fade(void *unused, s32 *args);
    u32 cmd_menu_wait_fade(struct ScriptThread *thread);
};

/* A thread of the battle scripts: the thread, its own flag variables, and the script it goes back to
 * when the one that interrupted it ends (BattleScript::interrupt_part). */
struct BattleThread
{
    struct ScriptThread thread;

    u32 localFlags;
    u32 savedReturnPc;
    u32 savedCmdStart;
    s32 savedLoopCounters[16];
    u32 savedSwitchValue;
    s32 savedWaitTimer;
    u8 savedLoopDepth;

    u8 slot       : 4; /* the battle slot it belongs to */
    u8 linkedSlot : 4; /* the slot BATTLE_SCRIPT_WAIT_SLOT waits for */
    u16 level     : 3;
    u16           : 13;
};

/* ScriptThread.flags of the battle scripts */
/* until the enemy's attack is over (BATTLE_EVENT_ENEMY_ATTACK_OVER) */
#define BATTLE_SCRIPT_WAIT_ATTACK 0x0200
#define BATTLE_SCRIPT_HOLD        0x0400 /* with a scroll: nothing else runs in the thread meanwhile */
#define BATTLE_SCRIPT_WAIT_SLOT   0x0800 /* until linkedSlot's animation wait is over */
#define BATTLE_SCRIPT_WAIT_LEVEL  0x1000 /* until no other part runs at its level */

/* What keeps a thread busy: all flags but SCRIPT_RESUME_CALLER and BATTLE_SCRIPT_WAIT_LEVEL */
#define BATTLE_SCRIPT_BUSY 0xFF7

/* Thread numbers (curThread): 0 is main, then come parts and slots */
#define BATTLE_THREAD_PARTS 1
#define BATTLE_THREAD_SLOTS 7

/* Script variables the battle sets */
#define BATTLE_VAR_SLOT         47 /* the slot of the part whose thread runs */
#define BATTLE_VAR_ENEMIES_LEFT 48
#define BATTLE_VAR_49           49 /* never set */
#define BATTLE_VAR_FLAGS        50 /* flags the scripts wait for */
#define BATTLE_VAR_OWN_SLOT     51 /* the slot whose thread runs */

/* Bits of BATTLE_VAR_FLAGS: what happens in the battle. Most of them are set for one frame. */
#define BATTLE_EVENT_BEGUN           0x1  /* the screen has faded in */
#define BATTLE_EVENT_BRO_TURN        0x2  /* the bro whose turn it is can choose */
#define BATTLE_EVENT_BRO_CHOSE       0x4  /* his attack or item is loaded */
#define BATTLE_EVENT_ACTION          0x8  /* as long as an attack or item of the bros runs */
#define BATTLE_EVENT_CLOSED          0x10 /* the bros have their stats back, the battle is left */
#define BATTLE_EVENT_ENEMY_HIT       0x20 /* by a bro in his turn */
#define BATTLE_EVENT_BRO_ACTION_OVER 0x80

#define BATTLE_EVENT_ENEMY_TURN        0x100 /* the enemy's script starts */
#define BATTLE_EVENT_ENEMY_ATTACK      0x200 /* as long as the attack of an enemy runs; set by the scripts */
#define BATTLE_EVENT_ENEMY_COUNTERED   0x800 /* by a bro in the enemy's turn */
#define BATTLE_EVENT_ENEMY_GONE        0x2000
#define BATTLE_EVENT_ENEMY_ATTACK_OVER 0x4000
#define BATTLE_EVENT_BRO_HIT           0x10000
#define BATTLE_EVENT_BRO_READY         0x40000 /* after his attack or dodge */
#define BATTLE_EVENT_BRO_DOWN          0x80000

#define BATTLE_EVENT_ROUND_OVER      0x100000
#define BATTLE_EVENT_LOST            0x200000
#define BATTLE_EVENT_WON             0x400000
#define BATTLE_EVENT_ENEMY_TURN_OVER 0x4000000
#define BATTLE_EVENT_FLED            0x20000000

/* a moment in an attack or a dodge at which a script can stop to explain it */
#define BATTLE_EVENT_CUE 0x40000000

/* State of the battle scripts. */
struct BattleScriptState
{
    struct BattleThread main;
    struct BattleThread parts[6];
    struct BattleThread slots[16]; /* one per battle slot */
    s32 vars[SCRIPT_STATE_VARS];
    u32 localFlags;
    u32 flagsToClear; /* bits of the flag variable that are cleared after this frame */
    u8 curThread;     /* 0: main, 1-6: parts, 7-22: slots */

    /* how the screen shakes */
    u8 shakeStop     : 2; /* 1: stop when the current swing ends */
    u8 shakeSwings   : 5; /* swings left; 0: until stopped */
    u8 shakeVertical : 1; /* shake along y instead of x */
    s16 shakeAmp     : 5; /* added to the target each frame, negated every swing */
    u16 shakeTimer   : 5; /* frames left in this swing */
    u16 shakePeriod  : 5; /* frames per swing */
};

/* A battle script task (gWorld->cur). */
class BattleScript : public Task, public ScriptCommands
{
public:
    struct TextLayer *texts[2];  /* made by BattleScript::create_text */
    struct BattleEmotes *emotes; /* the sprites shown over the text box */
    struct BattleScriptState *state;
    struct TextLayer *bgText; /* the text BattleScript::init_text_layer gave a BG layer */

    BattleScript(u8 prio, const char *tag);
    ~BattleScript();
    virtual void run();
    void interrupt_part(u8 slot, u32 pc);
    void update_waits();
    void count_anim(struct BattleThread *thread, u8 slot);
    void step_scroll(struct BattleThread *thread);
    void step_shake();
    bool next_command(struct BattleThread *thread);
    s8 run_command(struct BattleThread *thread, s32 *args);
    u32 cmd_start_slot_script(struct ScriptThread *thread, struct SlotStartCmd *cmd, u8 caller);
    u32 cmd_branch_if_hit(struct ScriptThread *thread, s32 *args);
    u32 cmd_own_set_flag(void *unused, s32 *args);
    u32 cmd_own_set_value(void *unused, s32 *args);
    u32 cmd_slot_set_flag(void *unused1, s32 *args);
    u32 cmd_slot_set_value(void *unused, s32 *args);
    u32 cmd_own_move(struct ScriptThread *thread, struct SlotMoveCmd *cmd);
    u32 cmd_own_set_position(void *unused, struct SlotPosCmd *cmd);
    u32 cmd_own_slide_to_stop(void *unused, s32 *args);
    u32 cmd_branch_if_own_still(struct ScriptThread *thread, s32 *args);
    u32 cmd_own_move_to_slot(struct ScriptThread *thread, s16 *args);
    u32 cmd_own_play_sprite_anim(struct ScriptThread *thread, struct OwnPlaySpriteCmd *cmd);
    u32 cmd_own_show_sprite_anim(void *unused, struct OwnShowSpriteCmd *cmd);
    u32 cmd_own_play_anim(struct ScriptThread *thread, struct OwnPlayCmd *cmd);
    u32 cmd_own_show_anim(void *unused, struct OwnShowCmd *cmd);
    u32 cmd_slot_play_sprite_anim(struct BattleThread *thread, struct SlotPlaySpriteCmd *cmd);
    u32 cmd_slot_show_sprite_anim(void *unused, struct SlotShowSpriteCmd *cmd);
    u32 cmd_slot_play_anim(struct BattleThread *thread, struct SlotPlayCmd *cmd);
    u32 cmd_slot_show_anim(void *unused, struct SlotShowCmd *cmd);
    u32 cmd_own_hold_sprite(void *unused, s32 *args);
    u32 cmd_slot_hold_sprite(void *unused, s32 *args);
    u32 cmd_slot_load_palette(struct BattleThread *thread, s32 *args);
    u32 cmd_set_var_distance(struct BattleThread *thread, struct DistanceVarCmd *cmd, s32 *vars);
    u32 cmd_set_var_battle_value(struct BattleThread *thread, struct SourceVarCmd *cmd, s32 *vars);
    u32 cmd_set_var_slot_place(struct BattleThread *thread, s32 *args, s32 *vars);
    u32 cmd_slot_set_stat(void *unused1, s32 *args);
    u32 cmd_slot_effect_or_join(void *unused1, s32 *args);
    u32 cmd_slot_scale_stat(void *unused1, s32 *args);
    void start_main(u32 pc);
    void start_part(u8 idx, u32 pc);
    void clear_slot(u8 idx);
    void set_events(u32 mask);
    u32 cmd_own_attack(struct BattleThread *thread, s32 *args);
    u32 cmd_slot_attack(struct ScriptThread *thread, s32 *args);
    u32 cmd_slot_remove(struct ScriptThread *thread, s32 *args);
    u32 cmd_slot_change_hp(struct ScriptThread *thread, s32 *args);
    u32 cmd_pause_active(void *unused1, s32 *args);
    u32 cmd_slot_set_hit_flags(struct BattleThread *thread, s32 *args);
    u32 cmd_place_part(void *unused1, s32 *args);
    u32 cmd_load_or_swap_parts(void *unused1, s32 *args);
    u32 cmd_own_pass_damage(struct BattleThread *thread, s32 *args);
    u32 cmd_battle_start_shake(void *unused, s32 *args);
    u32 cmd_scroll_in_direction(struct ScriptThread *thread, s32 *args);
    u32 cmd_scroll(struct ScriptThread *thread, s32 *args);
    u32 cmd_open_menu_or_fade(void *unused1, s32 *args);
    u32 cmd_turn(void *unused1, s32 *args);
    u32 cmd_slot_speech_box(struct TextLayer *unused1, void *unused2, s32 *args);
    u32 cmd_battle_show_emote(void *unused, s32 *args);
    void slot_save_anim(s16 idx);
    void slot_restore_anim(s16 idx);
    void slot_set_frame(s16 idx, s32 frameArg);
    void slot_set_speed_or_time(s16 idx, s32 value, u8 isSpeed);
    s32 slot_get_value(s16 slotIdx, s32 field);
    u32 chosen_entry();
    u32 chosen_bros_level();
    void clear_events(u32 mask);
    void raise_events(u32 mask);
    void set_enemies_left(u8 value);
    void set_slot_var(u8 value);
    void set_var_49(u8 value);
    u16 part_flags(u8 idx);
    struct TileHeap *create_text(u8 idx, u32 regionBase, u32 regionSize, u32 recordCount);
    void init_text_layer(u8 idx, u8 layer, u8 pal, u16 *gfx, u16 bgArg, u16 timerTile, u8 timerPalette);
    void check_slot(struct BattleThread *node);
    void check_attack(struct BattleThread *node);
    void check_level(struct BattleThread *node, u8 idx);
    void check_move(struct BattleThread *thread, u8 slot);
    bool run_thread(struct BattleThread *node);
    u32 cmd_pause_slot_script(void *unused, s32 *args);
    u32 cmd_wait_slot_script(struct ScriptThread *thread, s32 *args, u8 caller);
    u32 cmd_stop_slot_script(void *unused, s32 *args);
    u32 cmd_battle_start_thread(struct BattleThread *unused, s32 *args, u8 slot);
    u32 cmd_battle_stop_thread(struct BattleThread *node, s32 *args);
    u32 cmd_battle_branch_if_thread_runs(struct BattleThread *thread, s32 *args);
    u32 cmd_battle_set_var_thread_runs(struct BattleThread *node, s32 *args, s32 *vars);
    u8 cmd_battle_return(struct ScriptThread *thread, s32 *args);
    u32 cmd_branch_if_thread_busy(struct BattleThread *thread, s32 *args);
    u32 cmd_wait_battle(struct BattleThread *thread, s32 *args);
    u32 cmd_own_move_in_direction(struct BattleThread *node, s32 *args);
    u32 cmd_branch_if_slot_still(struct BattleThread *thread, s32 *args);
    u32 cmd_own_place_at_slot(void *unused, s32 *args);
    u32 cmd_own_place_near_slot(void *unused, s32 *args);
    u32 cmd_slot_show_frame(void *unused, struct SlotShowFrameCmd *cmd);
    u32 cmd_pause_battle(void *unused, s32 *args);
    u32 cmd_event(struct ScriptThread *thread, s32 *args);
    u32 cmd_set_var_slot_value(struct BattleThread *thread, struct SlotValueCmd *cmd, s32 *vars);
    u32 cmd_set_var_slot_by_hp(struct BattleThread *thread, struct SlotByHpCmd *cmd, s32 *vars);
    u8 cmd_battle_change_goods(struct ScriptThread *thread, s32 *args, s32 *vars);
    u32 cmd_end_battle(void *unused, s32 *args);
    u32 cmd_display(void *unused, s32 *args);
    u32 cmd_swap_slots(void *unused, s32 *args);
    u32 cmd_block_all_battle_keys(void *unused, s32 *args);
    u32 cmd_block_battle_keys(void *unused, s32 *args);
    u32 cmd_own_wait_attack(struct BattleThread *thread, s32 *args);
    u32 cmd_slot_go_home(void *unused, s32 *args);
    u32 cmd_own_set_hit_status(struct BattleThread *thread, s32 *args);
    u32 cmd_slot_set_hit_status(void *unused, s32 *args);
    u32 cmd_slot_set_targetable(void *unused, s32 *args);
    u32 cmd_init_extra_slot(void *unused1, s32 *args);
    u32 cmd_free_extra_slot(void *unused1, s32 *args);
    u32 cmd_slot_set_home(void *unused1, s32 *args);
    u8 cmd_slot_copy_home(void *unused1, s32 *args);
    u32 cmd_slot_move_tiles(void *unused1, s32 *args);
    u32 cmd_set_bros_level(void *unused1, s32 *args);
    u32 cmd_count_beaten_or_wait(struct BattleThread *thread, s32 *args);
    u32 cmd_set_next_battle(void *unused1, s32 *args);
    u32 cmd_set_last_target(void *unused1, s32 *args);
    u32 cmd_wait_unpacking(struct ScriptThread *thread);
    u32 cmd_noop(void *unused1, s32 *args);
    u32 cmd_slot_replace_beaten(void *rec, s32 *args);
    u32 cmd_slot_spawn_effect(void *unused1, s32 *args);
    u32 cmd_battle_stop_shake(void *unused);
    u32 cmd_battle_wait_shake(struct ScriptThread *thread);
    u32 cmd_fade_background(void *unused1, struct BattleFadeCmd *cmd);
    u32 cmd_battle_fade_palettes(void *unused1, struct BattleFadeCmd *cmd);
    u32 cmd_battle_wait_fade(struct ScriptThread *thread);
    u32 cmd_battle_control_fade(void *unused1, s32 *args);
    u32 cmd_battle_hide_emote(void *unused1, s32 *key);
    u32 cmd_battle_wait_emote(struct ScriptThread *thread, s32 *key);
    void slot_screen_pos(s16 idx, s32 *outX, s32 *outY, s32 *outZ);
    void slot_set_ofs_z(s16 idx, s8 bias);
    void slot_set_flip(s16 idx, s8 flag);
    void slot_set_pos_abs(s16 idx, s32 x, s32 y, s32 z);
    void slot_set_pos_rel(s16 idx, s32 x, s32 y, s32 z);
    void slot_read_pos(s16 idx, s16 *outX, s16 *outY, s16 *outZ);
    u32 slot_find_highest_hp(s32 threshold);
    u32 slot_find_lowest_hp(s32 threshold);
    u32 slot_find_most_hurt(s32 threshold);
};

/* The command tables of each set (enum ScriptCommandSet) */
extern u8 *gScriptHasExtraArg[];
extern u8 *gScriptArgCounts[];
extern u8 *gScriptArgWidths[];
extern u8 *gScriptArgSigned[];
extern u16 *gScriptFirstArgs[];

enum ScriptCommandSet
{
    SCRIPT_COMMANDS_FIELD,
    SCRIPT_COMMANDS_BATTLE,
    SCRIPT_COMMANDS_MENU
};

extern struct FieldScriptState *gFieldScript;

#endif /* GUARD_STRUCT_SCRIPT_H */
