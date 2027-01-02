#ifndef GUARD_STRUCT_SCRIPT_H
#define GUARD_STRUCT_SCRIPT_H

#include "global.h"
#include "struct/game_vars.h"
#include "struct/task.h"

struct Emotes;
struct TextLayer;

class BattleEmotes;
class Emotes;
class Enemy;
class FieldObj;
class Room;
class TextLayer;
class TileHeap;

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
    ScriptAddr pc;
    u32 end;           /* the script is over when pc gets here */
    ScriptAddr nextPc; /* script queued behind this one, 0: none */
    u32 nextEnd;
    ScriptAddr returnPc; /* set by a call command */
    ScriptAddr cmdStart; /* the command being run: pc = cmdStart runs it again next frame */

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

/* Flags in the arguments of the commands that move something. Above them is how the last argument is meant,
 * as a speed or as a number of frames: MOVE_BY_SPEED << 1 | FROM_HERE. */
#define FROM_HERE 1 /* the place is a distance from where it is now */
#define IN_TILES  1 /* the numbers are tiles, not pixels */

/* What the commands that pause something do */
enum PauseCmd
{
    PAUSE_START,
    PAUSE_END
};

/* The commands that the scripts of the field, the menus and the battle share */
class ScriptCommands
{
public:
    /* The text box */
    u32 cmd_text_box(TextLayer *text, ScriptThread *thread, s32 *args);
    u32 cmd_text_box_raw(TextLayer *text, ScriptThread *thread, s32 *args);
    u32 cmd_text_box_at(TextLayer *text, ScriptThread *thread, s32 *args);
    u32 cmd_close_text(TextLayer *text, ScriptThread *thread, s32 *slotArg);
    u32 cmd_wait_text(TextLayer *text, ScriptThread *thread, s32 *args);
    u32 cmd_text_pause(TextLayer *text, ScriptThread *thread, s32 *args);
    u32 cmd_branch_if_text_open(TextLayer *text, ScriptThread *thread, s32 *args);

    /* The choices of the text box */
    u32 cmd_set_cancel_choice(TextLayer *text, s32 *args);
    u32 cmd_branch_if_choice(ScriptThread *thread, s32 *args);
    u32 cmd_set_var_choice(ScriptThread *thread, s32 *args, s32 *vars);

    /* The timer on the screen */
    u32 cmd_screen_timer(ScriptThread *thread, s32 *args);
    u32 cmd_set_timer_time(ScriptThread *thread, s32 *args);
    u32 cmd_set_timer_direction(ScriptThread *thread, s32 *args);
    u32 cmd_set_timer_pos(ScriptThread *thread, s32 *args);
    u32 cmd_set_var_timer(ScriptThread *thread, s32 *args, s32 *vars);

    /* The stats and the goods of the bros */
    u32 cmd_change_bro_stats(ScriptThread *thread, s32 *args);
    u32 cmd_set_bros_attack(ScriptThread *thread, s32 *args);
    u32 cmd_set_var_bro_stat(ScriptThread *thread, s32 *args, s32 *vars);
    u32 cmd_change_goods(ScriptThread *thread, s32 *args, s32 *vars);
    u32 cmd_set_var_goods(ScriptThread *thread, s32 *args, s32 *vars);

    /* Music and sounds */
    u32 cmd_music(ScriptThread *thread, s32 *args);
    u32 cmd_music_with_volume(ScriptThread *thread, s32 *args);
    u32 cmd_sound(ScriptThread *thread, s32 *args);
    u32 cmd_set_sound_volume(ScriptThread *thread, s32 *args);
    u32 cmd_set_key_sounds(ScriptThread *thread, s32 *args);

    /* The emotes over the text box */
    u32 cmd_hide_emote(Emotes *table, ScriptThread *thread, s32 *id);
    u32 cmd_wait_emote(Emotes *table, ScriptThread *thread, s32 *id);

    /* Commands that do nothing */
    u32 cmd_none();
    u32 cmd_none_2();

    /* Setting variables */
    u32 cmd_set_var(ScriptThread *thread, s32 *args, s32 *vars, u32 *localFlags, u32 *threadFlags);
    u32 cmd_set_var_random(ScriptThread *thread, s32 *args, s32 *vars);
    u32 cmd_set_var_language(ScriptThread *thread, s32 *args, s32 *vars);

    /* The keys the player presses */
    u32 cmd_press_keys(ScriptThread *thread, s32 *args);
    u32 cmd_turn_dpad(ScriptThread *thread, s32 *args);
    u32 cmd_menu_block_keys(ScriptThread *thread, s32 *src);
    u32 cmd_set_var_keys(ScriptThread *thread, s32 *args, s32 *vars);
    u32 cmd_set_var_keys_fired(ScriptThread *thread, s32 *args, s32 *vars);
    u32 cmd_branch_if_keys(ScriptThread *thread, s32 *args);
    u32 cmd_branch_if_keys_fired(ScriptThread *thread, s32 *args);

    /* Branches and calls */
    u32 cmd_branch_or_call(ScriptThread *thread, s32 *args);
    u32 cmd_branch_if(ScriptThread *thread, s32 *args);
    u32 cmd_branch_random(ScriptThread *thread, s32 *table);
    u8 compare(u8 op, s32 a, s32 b);

    /* Loops and switches */
    u32 cmd_loop_start(ScriptThread *thread, s32 *src);
    u32 cmd_loop_next(ScriptThread *thread, s32 *args);
    u32 cmd_loop_leave(ScriptThread *thread);
    u32 cmd_switch(ScriptThread *thread, s32 *value);
    u32 cmd_case(ScriptThread *thread, s32 *args);

    /* Ending and waiting */
    u32 cmd_end(ScriptThread *thread);
    u8 cmd_return(ScriptThread *thread);
    u32 cmd_wait(ScriptThread *thread, s32 *count);
    void thread_count_wait(ScriptThread *thread);
    bool thread_wait_for_anim(ScriptThread *thread, Sprite *sprite, u8 wait, u8 flip);

    /* Starting and queuing threads */
    void thread_start_script(ScriptThread *thread, ScriptAddr pc, u32 end, u16 flags, u8 caller);
    void thread_queue_script(ScriptThread *thread, ScriptAddr pc, u32 end, u16 flags, u8 caller);
    void thread_clear_queued(ScriptThread *thread, ScriptThread *caller);
    void thread_set_script(ScriptThread *thread, ScriptAddr pc, u32 end, u16 flags, u8 caller);
    void thread_set_queued(ScriptThread *thread, ScriptAddr pc, u32 end, u16 flags, u8 caller);

    /* Directions */
    void direction_offset(s32 *args, s32 *outX, s32 *outY, s32 *outZ);
    u8 direction_octant(s32 from_x, s32 from_y, s32 to_x, s32 to_y);

    /* The system and the controller */
    u32 cmd_system(ScriptThread *thread, s32 *mode_ptr);
    u32 cmd_rumble(ScriptThread *thread, s32 *args);
};

/* The task the field's scripts run in; its parent is the room. */
class ScriptTask : public Task, public ScriptCommands
{
public:
    ScriptTask(u8 prio, const char *tag);
    ~ScriptTask();

    /* Running the scripts */
    void update_objects();
    void count_anim(FieldObj *obj, ScriptThread *thread);
    void start_on_free(FieldObj *obj, u8 mode, ScriptAddr pc);
    bool next_command(FieldObj *obj, ScriptThread *thread);
    s8 run_command(FieldObj *obj, ScriptThread *thread, s32 *args);

    /* Starting and stopping scripts */
    s8 cmd_start_object_script(FieldObj *own, ScriptThread *thread, s32 *args, u8 caller);
    s8 cmd_start_thread(ScriptThread *unused, s32 *args);
    s8 cmd_stop_thread(ScriptThread *thread, s32 *args);
    s8 cmd_pause_object_script(ScriptThread *unused, s32 *args);
    s8 cmd_wait_object_script(FieldObj *objRef, ScriptThread *thread, s32 *args, u8 caller, u16 count);
    s8 cmd_stop_object_script(ScriptThread *unused, s32 *args);
    s8 cmd_allow_second_event(ScriptThread *thread, s32 *args);

    /* Checks that run each frame */
    bool run_thread(FieldObj *obj, ScriptThread *thread);
    void check_scroll(FieldObj *obj, ScriptThread *thread);
    void check_move(FieldObj *obj, ScriptThread *thread);
    void check_jump(FieldObj *obj, ScriptThread *thread);
    void thread_start_queued(ScriptThread *thread);
    bool obj_move_is_free(FieldObj *obj);
    void wait_for_move(FieldObj *obj, ScriptThread *thread, u32 unused);

    /* Branches on the objects */
    s8 cmd_branch_if_entry(ScriptThread *thread, s32 *args);
    s8 cmd_branch_if_jumping(FieldObj *obj, ScriptThread *thread, s32 *args);
    s8 cmd_branch_if_entry_jumping(ScriptThread *thread, s32 *args);
    s8 cmd_branch_if_bros(ScriptThread *thread, s32 *args);

    /* Branches on threads and conditions */
    s8 cmd_branch(ScriptThread *thread, s32 *src);
    s8 cmd_branch_if_thread_runs(ScriptThread *thread, s32 *args);
    s8 cmd_branch_if_last_script(ScriptThread *thread, s32 *args);
    s8 cmd_branch_if_condition(FieldObj *obj, ScriptThread *thread, s32 *args);

    /* Flags and values of the objects */
    s8 cmd_set_object_flag(Enemy *obj, ScriptThread *thread, s32 *args);
    s8 cmd_set_object_value(FieldObj *obj, ScriptThread *thread, s32 *args);
    s8 cmd_entry_set_flag(ScriptThread *thread, s32 *args);
    s8 cmd_entry_set_value(ScriptThread *thread, s32 *args);
    s8 cmd_set_object_or_room_flag(ScriptThread *thread, s32 *args);

    /* Variables from the room and the objects */
    s8 cmd_set_var_room_value(ScriptThread *thread, s32 *args, s32 *vars);
    s8 cmd_set_var_object_property(ScriptThread *thread, s32 *args, s32 *vars);
    s8 cmd_set_var_direction(ScriptThread *thread, s32 *args, s32 *vars);
    s8 cmd_set_var_map_cell(ScriptThread *thread, s32 *args, s32 *vars);
    s8 cmd_set_var_contact_keys(ScriptThread *thread, s32 *args, s32 *vars);
    s8 cmd_set_var_thread_runs(ScriptThread *thread, s32 *args, s32 *vars);

    /* Watches that start a script */
    s8 cmd_set_watch_rect(ScriptThread *thread, s32 *args);
    s8 cmd_set_watch_box(ScriptThread *thread, s32 *args);
    s8 cmd_start_watch(FieldObj *obj, ScriptThread *thread, s32 *args);
    s8 cmd_set_watch_object(ScriptThread *thread, s32 *args);
    s8 cmd_stop_watch(FieldObj *obj, ScriptThread *thread, s32 *args);

    /* The camera */
    s8 cmd_set_camera_target(ScriptThread *thread, s32 *args);
    s8 cmd_scroll_to_entry(ScriptThread *thread, s32 *args);
    s8 cmd_scroll_camera(ScriptThread *thread, s32 *args);
    s8 cmd_scroll_to_leader(ScriptThread *thread, s32 *args);
    s8 cmd_set_camera_centered(ScriptThread *thread, s32 *args);

    /* Shaking the screen */
    s8 cmd_start_shake(ScriptThread *thread, s32 *args);
    s8 cmd_stop_shake(ScriptThread *thread, s32 *args);
    s8 cmd_wait_shake(ScriptThread *thread, s32 *args);

    /* Fades */
    s8 cmd_fade_screen(ScriptThread *thread, s32 *args);
    s8 cmd_fade_palettes(ScriptThread *thread, s32 *args);
    s8 cmd_fade_palettes_to_color(ScriptThread *thread, s32 *args);
    s8 cmd_wait_fade(ScriptThread *thread);
    s8 cmd_control_fade(ScriptThread *thread, s32 *args);

    /* Palettes */
    s8 cmd_set_palette_anim(FieldObj *obj, ScriptThread *thread, s32 *args);
    s8 cmd_control_palette_anim(FieldObj *obj, ScriptThread *thread, s32 *args);
    s8 cmd_entry_set_palette_anim(ScriptThread *thread, s32 *args);
    s8 cmd_entry_control_palette_anim(ScriptThread *thread, s32 *args);
    s8 cmd_set_palette_slot(FieldObj *obj, ScriptThread *thread, s32 *args);

    /* The map */
    s8 cmd_change_map(ScriptThread *thread, s32 *args);
    s8 cmd_start_map_animation(ScriptThread *thread, s32 *args);
    s8 cmd_start_map_palette_anim(ScriptThread *thread, s32 *args);
    s8 cmd_stop_map_palette_anim(ScriptThread *thread, s32 *args);
    s8 cmd_set_layer_speeds(ScriptThread *thread, s32 *args);
    s8 cmd_set_map_change_flag(ScriptThread *thread, s32 *args);

    /* Changing rooms */
    s8 cmd_change_room_cells(ScriptThread *thread, s32 *args);
    s8 cmd_change_room(ScriptThread *thread, s32 *args);
    s8 cmd_room_display(ScriptThread *thread, s32 *args);
    s8 cmd_wait_room_transition(ScriptThread *thread);
    s8 cmd_revive_enemies(ScriptThread *thread, s32 *args);

    /* Menus and the end of the game */
    s8 cmd_open_menu(ScriptThread *thread, s32 *args);
    s8 cmd_end_game(ScriptThread *thread, s32 *args);

    /* Controlling the bros */
    s8 cmd_block_keys(FieldObj *obj, ScriptThread *thread, s32 *args);
    s8 cmd_allow_switch(ScriptThread *thread, s32 *args);
    s8 cmd_set_leader(ScriptThread *thread, s32 *args);
    s8 cmd_bros_formation(ScriptThread *thread, s32 *args);
    s8 cmd_control_pair(ScriptThread *thread, s32 *args);
    s8 cmd_set_pair_move(ScriptThread *thread, s32 *args);
    s8 cmd_control_spin(ScriptThread *thread, s32 *args);

    /* Waiting for the bros */
    s8 cmd_wait_bros_together(ScriptThread *thread, s32 *args);
    s8 cmd_wait_bros_action(ScriptThread *thread);

    /* Items of the bros */
    s8 cmd_use_up_block(FieldObj *obj, ScriptThread *thread, s32 *kind);
    s8 cmd_branch_if_inventory_empty(ScriptThread *thread, s32 *args);

    /* The sprite of an object */
    s8 cmd_set_party_sprite(ScriptThread *thread, s32 *args);
    s8 cmd_flip_object(FieldObj *obj, ScriptThread *thread, s32 *args);
    s8 cmd_entry_show_frame(ScriptThread *thread, s32 *args);
    s8 cmd_entry_restore_sprite(ScriptThread *thread, s32 *args);
    s8 cmd_entry_set_state(ScriptThread *thread, s32 *args);

    /* Animations of an object */
    u32 cmd_play_sprite_anim(FieldObj *obj, ScriptThread *thread, s32 *args);
    s8 cmd_show_sprite_anim(FieldObj *obj, ScriptThread *thread, s32 *args);
    u32 cmd_play_anim(FieldObj *obj, ScriptThread *thread, s32 *args);
    s8 cmd_show_anim(FieldObj *obj, ScriptThread *thread, s32 *args);
    u32 cmd_play_sprite_anim_then_idle(FieldObj *obj, ScriptThread *thread, s32 *args);
    u32 cmd_play_anim_then_idle(FieldObj *obj, ScriptThread *thread, s32 *args);

    /* Animations of an object given by its number */
    u32 cmd_entry_play_sprite_anim(ScriptThread *thread, s32 *args);
    s8 cmd_entry_show_sprite_anim(ScriptThread *thread, s32 *args);
    u32 cmd_entry_play_anim(ScriptThread *thread, s32 *args);
    s8 cmd_entry_show_anim(ScriptThread *thread, s32 *args);
    u32 cmd_entry_play_sprite_anim_then_idle(ScriptThread *thread, s32 *args);
    u32 cmd_entry_play_anim_then_idle(ScriptThread *thread, s32 *args);

    /* Walking and placing */
    s8 cmd_move_object(FieldObj *obj, ScriptThread *thread, s32 *args);
    s8 cmd_move_in_direction(FieldObj *obj, ScriptThread *thread, s32 *args);
    s8 cmd_move_to_entry(FieldObj *obj, ScriptThread *thread, s32 *args);
    s8 cmd_move_beside_entry(FieldObj *obj, ScriptThread *thread, s32 *args);
    s8 cmd_place_at_point(FieldObj *obj, ScriptThread *thread, s32 *args);
    s8 cmd_place_at_entry(FieldObj *obj, ScriptThread *thread, s32 *args);

    /* Jumping and turning */
    s8 cmd_jump(FieldObj *obj, ScriptThread *thread, s32 *args);
    s8 cmd_turn_object(FieldObj *obj, ScriptThread *thread, s32 *args);
    s8 cmd_swing_to_point(FieldObj *obj, ScriptThread *thread, s32 *args);
    s8 cmd_swing_to_entry(FieldObj *obj, ScriptThread *thread, s32 *args);

    /* Scripted motions */
    s8 cmd_start_motion(FieldObj *obj, ScriptThread *thread, s32 *args);
    s8 cmd_set_move_points(FieldObj *obj, ScriptThread *thread, s32 *args);
    s8 cmd_set_move_stops(FieldObj *obj, ScriptThread *thread, s32 *args);
    s8 cmd_wait_motion(FieldObj *obj, ScriptThread *thread);

    /* Tweens */
    s8 cmd_tween_scale(FieldObj *obj, ScriptThread *thread, s32 *args);
    s8 cmd_tween_rotation(FieldObj *obj, ScriptThread *thread, s32 *args);
    s8 cmd_control_tweens(FieldObj *obj, ScriptThread *thread, s32 *args);

    /* Where the enemies walk */
    s8 cmd_set_wander_area(FieldObj *obj, ScriptThread *thread, s32 *args);
    s8 cmd_set_path_point(FieldObj *obj, ScriptThread *thread, s32 *args);
    s8 cmd_set_wander_lengths(FieldObj *obj, ScriptThread *thread, s32 *args);
    s8 cmd_set_orbit_sectors(Enemy *obj, ScriptThread *thread, s32 *args);

    /* How the enemies behave */
    s8 cmd_set_behavior_value(FieldObj *obj, ScriptThread *thread, s32 *args);
    s8 cmd_set_behavior_values(Enemy *obj, ScriptThread *thread, s32 *args);
    s8 cmd_set_behavior(FieldObj *obj, ScriptThread *thread, s32 *args);
    s8 cmd_set_behavior_and_sensor(Enemy *obj, ScriptThread *thread, s32 *args);
    s8 cmd_set_enemy_defeated(ScriptThread *thread, s32 *args);

    /* Speech and emotes */
    s8 cmd_show_speech_box(ScriptThread *thread, s32 *args);
    s8 cmd_show_emote(ScriptThread *thread, s32 *args);
};

/* Runs the field's scripts */
class FieldScript : public virtual ScriptTask
{
public:
    FieldScript(u8 prio, const char *tag);
    ~FieldScript();
    virtual void run();

    /* Starting the scripts */
    void start_room(ScriptAddr pc);
    void start_event(ScriptAddr pc, u8 arg, u16 scriptId);
    void start_object_event(u8 index, ScriptAddr pc, u8 dir, u8 contact, u8 turns, u16 scriptId);
    void restart_object(u8 idx, ScriptAddr pc);

    /* Each frame */
    void update_sprites();
    void update_waits();
    void step_shake();
    void step_motions();

    /* The text box */
    void init_text(u16 screenOfs, u16 charOfs);
    void clear_text_box();
    void show_window(u16 y, u8 *text, u16 width);
    void free_text();

    /* Setting up and clearing */
    void reset();
    void init_sprites(u16 timerTile, u8 timerPalette);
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
};

/* After `delay` frames, when gScriptConditions[kind] returns `expect` for it, `script` is started
 * (ScriptTask::start_on_free) and the watch is turned off. */
struct ScriptWatch
{
    FieldObj *obj;
    ScriptAddr script;

    u8 delay;
    u8 kind;
    u8 mode; /* on which thread, see ScriptTask::start_on_free */
    u8 expect    : 1;
    u8 useLeader : 1; /* for WATCH_BRO: the leading bro, else the active one (Room::find_able_bro) */
    u8           : 6;
    WatchBox boxes[2];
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
    ScriptThread threads[4]; /* enum FieldThreadId */

    MotionSlot motions[4];
    ScriptWatch watches[8];
    ScriptWatch query; /* what ScriptTask::cmd_branch_if_condition asks for */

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
    u8 filler55C; /* unknown */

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
    ScriptThread threads[13];

    Sprite *sprites[32]; /* made by MenuScript::cmd_load_sprite to have their graphics unpacked */
    s32 vars[SCRIPT_STATE_VARS];
    u32 localFlags;
    u8 curThread;
    u8 mode;            /* enum MenuScriptMode */
    u8 spriteAdded : 1; /* one of them was made this frame */
    u8 spriteCount : 7;
    u8 usesTweens  : 1; /* the screen's 12 sprites belong to the script */
    u8 unused      : 7;
    u8 filler9A4[4]; /* unknown */
};

/* A menu script task (MenuScript()); its parent is the menu screen. */
class MenuScript : public Task, public ScriptCommands
{
public:
    Emotes *emotes; /* the sprites shown over the text box */
    MenuScriptState *state;
    TextLayer *text;

    MenuScript(u32 prio, const char *tag);
    ~MenuScript();
    virtual void run();

    /* The text box and the emotes over it */
    void speech_box_at(s32 x, s32 y, u32 text);
    TileHeap *init_text(u8 layer, u8 pal, u32 vramAddr, u32 textSize, u16 *gfx, u16 bgArg, u32 timerTile,
                        u8 timerPalette, u8 keepTweens);
    void close_text();
    u32 cmd_speech_box(TextLayer *unused, ScriptThread *thread, s32 *args);
    u32 cmd_own_show_emote(ScriptThread *thread, s32 *args);

    /* Starting and stopping the script */
    void start(ScriptAddr pc);
    void freeze();
    void stop();
    void clear();
    void reset();
    u8 mode();

    /* Running the threads */
    void update_waits();
    void step_move(ScriptThread *thread, u8 slot);
    void count_anim(ScriptThread *thread, u8 index);
    bool run_thread(ScriptThread *thread);
    bool next_command(ScriptThread *thread);
    s8 run_command(ScriptThread *thread, s32 *args);
    void clear_threads();

    /* The sprites of the screen */
    void menu_slot_save_sprite(u8 index);
    void menu_slot_restore_sprite(u8 idx);
    void free_sprites();
    u32 cmd_load_sprite(ScriptThread *thread, s32 *args);
    u32 cmd_menu_wait_unpacking(ScriptThread *thread);

    /* Scripts of the slots and the side script */
    u32 cmd_menu_start_slot_script(ScriptThread *thread, s32 *args, u8 caller);
    u32 cmd_menu_pause_slot_script(ScriptThread *thread, s32 *args);
    u32 cmd_menu_wait_slot_script(ScriptThread *thread, s32 *args, u8 caller);
    u32 cmd_menu_stop_slot_script(ScriptThread *thread, s32 *args);
    u32 cmd_start_side_script(ScriptThread *thread, s32 *args);

    /* The position and state of its own sprite */
    u32 cmd_own_set_shown(ScriptThread *thread, s32 *args);
    u32 cmd_menu_own_set_value(ScriptThread *thread, s32 *args);
    u32 cmd_menu_own_set_position(ScriptThread *thread, s32 *args);
    u32 cmd_menu_own_move(ScriptThread *thread, s32 *args);
    u32 cmd_menu_own_move_in_direction(ScriptThread *thread, s32 *args);

    /* Animations of its own sprite */
    u32 cmd_menu_own_play_sprite_anim(ScriptThread *thread, s32 *args);
    u32 cmd_menu_own_show_sprite_anim(ScriptThread *thread, s32 *args);
    u32 cmd_menu_own_play_anim(ScriptThread *thread, s32 *args);
    u32 cmd_menu_own_show_anim(ScriptThread *thread, s32 *args);

    /* The sprites of the other slots */
    u32 cmd_menu_slot_set_value(ScriptThread *thread, s32 *args);
    u32 cmd_menu_slot_play_sprite_anim(ScriptThread *thread, s32 *args);
    u32 cmd_slot_set_shown(ScriptThread *thread, s32 *args);
    u32 cmd_menu_slot_show_sprite_anim(ScriptThread *thread, s32 *args);
    u32 cmd_menu_slot_play_anim(ScriptThread *thread, s32 *args);
    u32 cmd_menu_slot_show_anim(ScriptThread *thread, s32 *args);
    u32 cmd_menu_slot_show_frame(ScriptThread *thread, s32 *args);

    /* The cursor and the fade */
    u32 cmd_show_cursor(ScriptThread *thread, s32 *args);
    u32 cmd_fade(ScriptThread *thread, s32 *args);
    u32 cmd_menu_wait_fade(ScriptThread *thread);
    u32 cmd_wait_and_resume(ScriptThread *thread);
    u32 cmd_menu_return(ScriptThread *thread, s32 *args);
};

/* A thread of the battle scripts: the thread, its own flag variables, and the script it goes back to
 * when the one that interrupted it ends (BattleScript::interrupt_part). */
struct BattleThread
{
    ScriptThread thread;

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
    BattleThread main;
    BattleThread parts[6];
    BattleThread slots[16]; /* one per battle slot */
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
    TextLayer *texts[2];  /* made by BattleScript::create_text */
    BattleEmotes *emotes; /* the sprites shown over the text box */
    BattleScriptState *state;
    TextLayer *bgText; /* the text BattleScript::init_text_layer gave a BG layer */

    BattleScript(u8 prio, const char *tag);
    ~BattleScript();
    virtual void run();

    /* Starting and stopping the parts */
    void start_main(ScriptAddr pc);
    void start_part(u8 idx, ScriptAddr pc);
    void interrupt_part(u8 slot, ScriptAddr pc);
    void clear_slot(u8 idx);

    /* Running the threads */
    void update_waits();
    void count_anim(BattleThread *thread, u8 slot);
    bool next_command(BattleThread *thread);
    s8 run_command(BattleThread *thread, s32 *args);
    bool run_thread(BattleThread *node);

    /* Checks that run each frame */
    void check_slot(BattleThread *node);
    void check_attack(BattleThread *node);
    void check_level(BattleThread *node, u8 idx);
    void check_move(BattleThread *thread, u8 slot);

    /* Events and flags of the battle */
    void set_events(u32 mask);
    void clear_events(u32 mask);
    void raise_events(u32 mask);
    void set_enemies_left(u8 value);
    void set_slot_var(u8 value);
    void set_var_49(u8 value);
    u16 part_flags(u8 idx);
    u32 chosen_entry();
    u32 chosen_bros_level();

    /* Moving the part's own sprite */
    u32 cmd_own_move(ScriptThread *thread, s32 *args);
    u32 cmd_own_set_position(ScriptThread *thread, s32 *args);
    u32 cmd_own_slide_to_stop(ScriptThread *thread, s32 *args);
    u32 cmd_own_move_to_slot(ScriptThread *thread, s32 *args);
    u32 cmd_own_move_in_direction(BattleThread *node, s32 *args);
    u32 cmd_own_place_at_slot(ScriptThread *thread, s32 *args);
    u32 cmd_own_place_near_slot(ScriptThread *thread, s32 *args);
    u32 cmd_branch_if_own_still(ScriptThread *thread, s32 *args);
    u32 cmd_turn(ScriptThread *thread, s32 *args);

    /* Animations of the part's own sprite */
    u32 cmd_own_play_sprite_anim(ScriptThread *thread, s32 *args);
    u32 cmd_own_show_sprite_anim(ScriptThread *thread, s32 *args);
    u32 cmd_own_play_anim(ScriptThread *thread, s32 *args);
    u32 cmd_own_show_anim(ScriptThread *thread, s32 *args);
    u32 cmd_own_hold_sprite(ScriptThread *thread, s32 *args);

    /* Attacks */
    u32 cmd_own_attack(BattleThread *thread, s32 *args);
    u32 cmd_slot_attack(ScriptThread *thread, s32 *args);
    u32 cmd_own_wait_attack(BattleThread *thread, s32 *args);
    u32 cmd_branch_if_hit(ScriptThread *thread, s32 *args);
    u32 cmd_own_pass_damage(BattleThread *thread, s32 *args);

    /* Hits and hit status */
    u32 cmd_slot_change_hp(ScriptThread *thread, s32 *args);
    u32 cmd_slot_set_hit_flags(BattleThread *thread, s32 *args);
    u32 cmd_own_set_hit_status(BattleThread *thread, s32 *args);
    u32 cmd_slot_set_hit_status(ScriptThread *thread, s32 *args);
    u32 cmd_slot_set_targetable(ScriptThread *thread, s32 *args);

    /* Flags and values of the own sprite */
    u32 cmd_own_set_flag(ScriptThread *thread, s32 *args);
    u32 cmd_own_set_value(ScriptThread *thread, s32 *args);

    /* Playing animations of the slots */
    u32 cmd_slot_play_sprite_anim(BattleThread *thread, s32 *args);
    u32 cmd_slot_show_sprite_anim(ScriptThread *thread, s32 *args);
    u32 cmd_slot_play_anim(BattleThread *thread, s32 *args);
    u32 cmd_slot_show_anim(ScriptThread *thread, s32 *args);
    u32 cmd_slot_hold_sprite(ScriptThread *thread, s32 *args);
    u32 cmd_slot_show_frame(ScriptThread *thread, s32 *args);
    u32 cmd_slot_load_palette(BattleThread *thread, s32 *args);

    /* Stats and effects of the slots */
    u32 cmd_slot_set_flag(ScriptThread *thread, s32 *args);
    u32 cmd_slot_set_value(ScriptThread *thread, s32 *args);
    u32 cmd_slot_set_stat(ScriptThread *thread, s32 *args);
    u32 cmd_slot_scale_stat(ScriptThread *thread, s32 *args);
    u32 cmd_slot_effect_or_join(ScriptThread *thread, s32 *args);
    u32 cmd_slot_spawn_effect(ScriptThread *thread, s32 *args);

    /* Parts and extra slots */
    u32 cmd_place_part(ScriptThread *thread, s32 *args);
    u32 cmd_load_or_swap_parts(ScriptThread *thread, s32 *args);
    u32 cmd_init_extra_slot(ScriptThread *thread, s32 *args);
    u32 cmd_free_extra_slot(ScriptThread *thread, s32 *args);
    u32 cmd_slot_remove(ScriptThread *thread, s32 *args);
    u32 cmd_slot_replace_beaten(ScriptThread *thread, s32 *args);

    /* Homes and places of the slots */
    u32 cmd_slot_go_home(ScriptThread *thread, s32 *args);
    u32 cmd_slot_set_home(ScriptThread *thread, s32 *args);
    u8 cmd_slot_copy_home(ScriptThread *thread, s32 *args);
    u32 cmd_slot_move_tiles(ScriptThread *thread, s32 *args);
    u32 cmd_swap_slots(ScriptThread *thread, s32 *args);
    u32 cmd_branch_if_slot_still(BattleThread *thread, s32 *args);

    /* Scripts of the slots */
    u32 cmd_start_slot_script(ScriptThread *thread, s32 *args, u8 caller);
    u32 cmd_pause_slot_script(ScriptThread *thread, s32 *args);
    u32 cmd_wait_slot_script(ScriptThread *thread, s32 *args, u8 caller);
    u32 cmd_stop_slot_script(ScriptThread *thread, s32 *args);
    u32 cmd_branch_if_thread_busy(BattleThread *thread, s32 *args);

    /* Threads of the battle */
    u32 cmd_battle_start_thread(BattleThread *unused, s32 *args, u8 slot);
    u32 cmd_battle_stop_thread(BattleThread *node, s32 *args);
    u32 cmd_battle_branch_if_thread_runs(BattleThread *thread, s32 *args);
    u32 cmd_battle_set_var_thread_runs(BattleThread *node, s32 *args, s32 *vars);
    u8 cmd_battle_return(ScriptThread *thread, s32 *args);
    u32 cmd_wait_battle(BattleThread *thread, s32 *args);
    u32 cmd_pause_battle(ScriptThread *thread, s32 *args);
    u32 cmd_event(ScriptThread *thread, s32 *args);

    /* Variables of the battle */
    u32 cmd_set_var_distance(BattleThread *thread, s32 *args, s32 *vars);
    u32 cmd_set_var_battle_value(BattleThread *thread, s32 *args, s32 *vars);
    u32 cmd_set_var_slot_place(BattleThread *thread, s32 *args, s32 *vars);
    u32 cmd_set_var_slot_value(BattleThread *thread, s32 *args, s32 *vars);
    u32 cmd_set_var_slot_by_hp(BattleThread *thread, s32 *args, s32 *vars);
    u8 cmd_battle_change_goods(ScriptThread *thread, s32 *args, s32 *vars);

    /* The camera and the shaking */
    void step_scroll(BattleThread *thread);
    void step_shake();
    u32 cmd_scroll_in_direction(ScriptThread *thread, s32 *args);
    u32 cmd_scroll(ScriptThread *thread, s32 *args);
    u32 cmd_battle_start_shake(ScriptThread *thread, s32 *args);
    u32 cmd_battle_stop_shake(ScriptThread *thread);
    u32 cmd_battle_wait_shake(ScriptThread *thread);

    /* Fades and the screen */
    u32 cmd_open_menu_or_fade(ScriptThread *thread, s32 *args);
    u32 cmd_fade_background(ScriptThread *thread, s32 *args);
    u32 cmd_battle_fade_palettes(ScriptThread *thread, s32 *args);
    u32 cmd_battle_wait_fade(ScriptThread *thread);
    u32 cmd_battle_control_fade(ScriptThread *thread, s32 *args);
    u32 cmd_display(ScriptThread *thread, s32 *args);

    /* Speech and emotes */
    u32 cmd_slot_speech_box(TextLayer *unused, ScriptThread *thread, s32 *args);
    u32 cmd_battle_show_emote(ScriptThread *thread, s32 *args);
    u32 cmd_battle_hide_emote(ScriptThread *thread, s32 *key);
    u32 cmd_battle_wait_emote(ScriptThread *thread, s32 *key);

    /* Keys and pausing */
    u32 cmd_block_all_battle_keys(ScriptThread *thread, s32 *args);
    u32 cmd_block_battle_keys(ScriptThread *thread, s32 *args);
    u32 cmd_pause_active(ScriptThread *thread, s32 *args);

    /* How the battle ends */
    u32 cmd_end_battle(ScriptThread *thread, s32 *args);
    u32 cmd_set_bros_level(ScriptThread *thread, s32 *args);
    u32 cmd_set_next_battle(ScriptThread *thread, s32 *args);
    u32 cmd_set_last_target(ScriptThread *thread, s32 *args);
    u32 cmd_count_beaten_or_wait(BattleThread *thread, s32 *args);

    /* Loading and empty commands */
    u32 cmd_wait_unpacking(ScriptThread *thread);
    u32 cmd_noop(ScriptThread *thread, s32 *args);

    /* Positions and flips of the slots */
    void slot_screen_pos(s16 idx, s32 *outX, s32 *outY, s32 *outZ);
    void slot_set_ofs_z(s16 idx, s8 bias);
    void slot_set_flip(s16 idx, s8 flag);
    void slot_set_pos_abs(s16 idx, s32 x, s32 y, s32 z);
    void slot_set_pos_rel(s16 idx, s32 x, s32 y, s32 z);
    void slot_read_pos(s16 idx, s16 *outX, s16 *outY, s16 *outZ);

    /* The animation state of the slots */
    void slot_save_anim(s16 idx);
    void slot_restore_anim(s16 idx);
    void slot_set_frame(s16 idx, s16 frame);
    void slot_set_speed_or_time(s16 idx, s32 value, u8 isSpeed);
    s32 slot_get_value(s16 slotIdx, s32 field);

    /* Finding a slot by its HP */
    u32 slot_find_highest_hp(s32 threshold);
    u32 slot_find_lowest_hp(s32 threshold);
    u32 slot_find_most_hurt(s32 threshold);

    /* The texts of the battle */
    TileHeap *create_text(u8 idx, u32 regionBase, u32 regionSize, u32 recordCount);
    void init_text_layer(u8 idx, u8 layer, u8 pal, u16 *gfx, u16 bgArg, u16 timerTile, u8 timerPalette);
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

/* The texts and emotes that the field's scripts show, and their state */
extern Emotes *gFieldEmotes;
extern TextLayer *gFieldText;
extern FieldScriptState *gFieldScript;

#endif /* GUARD_STRUCT_SCRIPT_H */
