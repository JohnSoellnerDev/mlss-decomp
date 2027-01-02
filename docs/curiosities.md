# Curiosities

The mistakes of the original that the code keeps, because a matching build needs them, and what its developers left in
the cartridge without using it. A comment stands at each of these places in the source. If you find another one, write
it there and add a line here ([CONTRIBUTING.md](../CONTRIBUTING.md#style)).

- [Bugs](#bugs)
- [Bugs in code that nothing runs](#bugs-in-code-that-nothing-runs)
- [Suspected, not proven](#suspected-not-proven)
- [Left over](#left-over)

## Bugs

What is wrong can be seen in the code. What comes of it in the game was worked out from the code as well, not tried
out.

### Battles

| Where | What is wrong | What comes of it |
|---|---|---|
| `status_inflict`, `src/battle/status.cpp` | The attacks give the chance in `statusArg` and the factor in `statusExtra`; for POW, DEF and SPEED the function takes them the other way round. | Thunder Bros. was to lower DEF to 0.8 times with a chance of 30%. It lowers it to 0.12 times, always. [More](battle.md#the-swapped-arguments-of-status_inflict) |
| `status_try_poison_short`, `status_try_poison`, `status_try_down`, `status_try_tripped`, `src/battle/status.cpp` | `gearStat` holds an effect less 1 but is compared with the effect itself. | The trousers against poison do not help against it, but against being knocked down, and the ones against that help against poison. Those that make a bro light take 60 points off the chance to be knocked down. |
| `queen_bean_wave_a_spread`, `src/battle/enemies/queen_bean_wave_a.cpp` | For the second bro the distance of the first one is used. | The wave hits both when it reaches the first. |
| `queen_bean_wave_b_spread`, `src/battle/enemies/queen_bean_wave_b.cpp` | the same | the same |
| `hammer_contact_check`, `src/battle/actor.cpp` | An attack parried with the hammer is noted as `ATTACK_KIND_JUMP`. | Who looks at the last attacks of the bros sees a jump. |
| `turn_next_battler`, `src/battle/battle_steps.cpp` | `~(status & STATUS_NO_TURN) != 0` is always true; "Mario can act" was meant. | With trousers that bind Luigi's turn to Mario's, Luigi waits for a Mario who cannot act. |
| `ring_sweep_approach`, `src/battle/enemies/magikoopa.cpp` | `-= 48` without `ONE_PIXEL`. | The ring is moved by less than a pixel instead of 48. |
| `ring_place_halves`, `src/battle/enemies/magikoopa.cpp` | The first child of the ring is its shadow, not one of its halves. | Only one half goes along. The other one stays where the ring came from. |
| `ice_snifit_shoot_fire`, `src/battle/enemies/ice_snifit.cpp` | The loop that looks for the end of the chain goes one too far. | The shot is not in the chain, and its address is written to `0x30`, where it does nothing. |
| `command_ring_update`, `src/battle/battle_hud.cpp` | `activeX` instead of `activeY`. | None: `command_block_fly` sets the value again. |
| `shell_contact_jump`, `src/battle/bros/shell.cpp` | The speed limit is worked out, and then the speed without it is used. | The shell can get faster than `SHELL_SPEED_MAX`. |
| `limbo_bro_light_limbo`, `src/battle/enemies/limbo_bro.cpp` | A height is divided by `0x1000` instead of `0x100`. | None: it is 0. |

### The field

| Where | What is wrong | What comes of it |
|---|---|---|
| `enemy_body_load_def`, `src/field/obj_defs.cpp` | The kind of shadow is read as if the record were an `ObjDef`, which is longer. | It comes from a byte of a later entry; `EnemyBodyDef.shadowKind` is never used. |
| `Room::bros_check_on_map`, `src/field/bros/bros.cpp` | For the bro behind, the `zOffset` of the one in front is used. | The check is off while only one of them is in the air. |
| `FieldMap::start_tile_anim`, `src/field/field_map_anim.cpp` | It looks at the flags of the animation with the number of the free *slot*, not at those of the one it starts. | Whether an animation starts depends on another one. |
| `FieldMap::draw_layers`, `src/field/field_map_load.cpp` | Near the bottom of a map the number of columns shrinks instead of the number of rows. | Columns are left out when the whole picture is drawn there. |
| `FieldObj::resolve_contacts`, `src/field/obj.cpp`; `Bro::resolve_contacts`, `src/field/bros/bro.cpp` | If two objects are at the same place as in the last frame, the side they touch on is taken from the direction; for left and right it is the opposite one. | They are noted as touching on the wrong side. |
| `Enemy::stop_at_tiles`, `src/field/enemies/enemy_class.cpp` | The `return` is missing. | The caller gets what the last call has returned: for an enemy with a body, the sides of the body. |
| `RoomTriggerTask::run`, `src/field/room_sprites.cpp` | `prevScrollX` is set twice, `prevScrollY` never. | None: nothing reads them. |
| `DASH_BLOCKED_X`, `DASH_BLOCKED_Y`, `include/struct/field_obj.h` | `enemy_start_dash` clears the two flags, `cond_obj_not_stuck` and `spiny_dash` test them, nothing sets them. | A dash never counts as stuck. |

### Menus

| Where | What is wrong | What comes of it |
|---|---|---|
| `PauseMenu::items_input`, `src/menu/pause_menu.cpp` | While the bros are apart, the reel for the stat that an item raises refuses the bro who is there instead of the one who is away. | The item can be used on the wrong one of the two. |
| `PauseMenu::overview_draw`, `src/menu/pause_menu.cpp` | Hours are shown modulo 99 instead of 100. | 99 hours are shown as 0. |
| `raise_points` and `item_apply`, `src/menu/items.cpp` | When the BP are raised, `maxBpBase` is limited twice and `maxBp` never. | `maxBp` can go above `STAT_MAX`. |
| `FileSelect::draw_texts`, `src/menu/file_select.cpp` | The end of the text for a failed save is looked for in another text. | Too few or too many letters are printed. |
| `ShopMenu::run`, `src/menu/shop.cpp` | `parent->resume()` after `delete this`. | None: the freed memory still has its old contents. |
| `TitleScreen::run`, `src/menu/title_screen.cpp` | `cursor` is read after `delete this`. | the same |
| `SaveMenu::run`, `src/menu/save_menu.cpp` | A loop goes over five covers; there are four. | It writes through a pointer that was never set. |
| `MenuScript::cmd_menu_own_set_value`, `src/script/menu_script.cpp` | `MENU_SPRITE_BEHIND` tests `depth > DEPTH_BACK`, probably `<` was meant. | The sprite keeps its depth. |

### Texts and graphics

| Where | What is wrong | What comes of it |
|---|---|---|
| `TextLayer::update`, `src/text/text_system.cpp` | The code that places a page in its box uses the variable that says whether the text layer is idle. | If the y of the box is not a multiple of 8, the boxes after it stand still for a frame. |
| `TextLayer::cursor_draw`, `src/text/text_system.cpp` | The masks for x and y are swapped. | Only a cursor that is partly off the screen can show it. |
| `sprite_new`, `src/gfx/sprite_alloc.cpp` | The most tiles of a cell are read from a byte of `SET_TILE_MAP` instead of `SET_TILE_COUNT`. | A sprite without a fixed number of tiles gets the wrong one. |
| `PaletteFader::run`, `src/gfx/palette_fader.cpp` | A timer is set to `0xFFF` and not to `SLOT_TIMER_OFF`. | It goes on counting. |
| the same | the same for the timer of the extra colors | the same |
| the same | In one place `extraA` is tested twice and `extraB` not at all. | There the second extra color is only copied if there is a first. |
| the same | `step` is counted instead of `extraStep`. | The extra colors take the wrong step. |
| `line_window_draw_ellipse`, `src/effect/line_window.cpp` | An `else` is missing. | A left edge beyond the screen is set to 0 and then the next line of code runs all the same. |

### System and sound

| Where | What is wrong | What comes of it |
|---|---|---|
| `save_init`, `src/system/save.cpp` | `tries == SAVE_TRIES`, `!=` was meant. | On a blank EEPROM the record is not written, only when the EEPROM does not answer. |
| `save_image_write_blocks`, `save_options_write`, `save_record_write`, `src/system/save.cpp` | the same comparison | What was written well is not read back and compared. `save_slot_write_blocks` does it right. |
| `music_set_tick_length`, `src/system/sound.cpp` | The present value is shifted by 8 bits although it already is. | A change of the tempo over some time starts with the wrong step. |
| `sound_set_volume`, `src/system/sound.cpp` | the same with the volume | the same with a fade of the sound effects |
| `gToneBank`, `src/sound/sound_driver.c` | Program 3 has wave 4, but there are only 0 to 3. | 16 sound effects play what lies behind the waves: the text `EEPROM_V124`, the version of the save library. |
| `sound_dma_reset`, `src/system/sound.cpp` | Bit 7 of `SOUNDCNT_H` is set. | None: the hardware has nothing there. |
| `cmd_set_var_language`, `cmd_set_var_direction`, `cmd_set_var_distance`, `src/script/shared_cmds.cpp`, `src/script/field_script.cpp`, `src/script/battle_script.cpp` | If the second argument is not 0, the result is never set. | The variable gets garbage. The scripts always ask for the language with a 0. |

### Minigames and *Mario Bros.*

| Where | What is wrong | What comes of it |
|---|---|---|
| `CartDrawTask::run`, `src/minigame/cart_game.cpp` | The height of the water is given to `gMemFill` as the address to clear. | It writes to the BIOS, which ignores it, and `waveScroll` is not cleared. |
| `BarrelGame::tutorial`, `src/minigame/barrel_game.cpp` | `flags &= BARREL_BRO_NO_MOVE` without `~`. | None: no other flag is set. |
| `mb_actor_spawn`, `include/mario_bros/actor.h` | It returns `NO_ACTOR_U16` when all places are taken; most callers test for `NO_ACTOR`. | They do not notice. |
| `mb_pow_hit`, `src/mario_bros/pow_block.c` | At the right edge of a map block the `+=` to the next one is missing. | The column is drawn in the same block. |
| `mb_link_init_bros`, `src/mario_bros/link_draw.c` | `airborne` is only cleared for the first player. | None: nothing reads it before a game. |
| `mb_pow_hit`, `src/mario_bros/pow_block.c` | It does not check whether there was a free place for the actor of the block. | With all places taken it goes on with a wrong number. |
| `mb_bumped_floor_find`, `src/mario_bros/actor_slots.c` | A distance below 0 comes out one too large. | The box is a pixel smaller to that side. |
| `mb_trash_can_update`, `src/mario_bros/trash_can.c` | It reads the keys of the player inside without looking whether there is one. | None: what it reads through the null pointer is not used. |

## Bugs in code that nothing runs

| Where | What is wrong |
|---|---|
| `sound_turn_off`, `src/system/sound.cpp` | It stops players 0 and 1; the music plays on 1 and 2. |
| `Room::save_backup`, `src/field/room.cpp` | It copies four bytes too many. As nothing calls it, `Room::restore_backup` at the Game Over never has anything to restore. |
| `FieldObj::tween_stretch_x`, `src/field/obj.cpp` | It keeps start and target in the fields of `scaleX`. |
| `FieldObj::tween_stretch_y`, `src/field/obj.cpp` | It uses fields of its own, but the check for the end looks at those of `scaleY`. |
| `eeprom_fill`, `src/system/save.cpp` | The pointer goes on by a block each time; the data is only one block long. |
| `List<T>::append`, `include/struct/obj_list.h` | `node->next = node` instead of NULL, so the destructor never ends with a single node. Only `RingTest` uses it. |
| `T3dNode::update`, `src/gfx/t3d_model.cpp` | A sibling starts from the matrix of its brother, not from that of the parent. |
| `view_model_build`, `src/effect/view_model.cpp` | All faces get the color of the first. |
| `view_model_draw`, `src/effect/view_model.cpp` | The light uses the sum of two z where the difference is meant. |
| `Canvas::draw_line_double_step`, `src/gfx/canvas.cpp` | The error terms for steep lines are wrong. |
| `MenuMap::start_tile_anim`, `src/menu/menu_map.cpp` | the same as in `FieldMap::start_tile_anim` |
| `GradientTask`, `src/field/field_map_anim.cpp` | `lowerLines` is too long: a length is subtracted from a line. |
| the interrupt of the link, `src/system/multi_link_irq.s` | A `cmp` is missing in front of a branch, so a packet goes out even if it is not finished. |

## Suspected, not proven

These look wrong, but it could be what somebody wanted.

- **Solo hammers use the scale of the jump.** `src/battle/bros/mario_hammer.cpp` and
  `src/battle/bros/luigi_hammer.cpp` set `damageScale` from `BroStats.jumpScale`; the hammers in the enemies' turn
  (`src/battle/bros/dodge.cpp` and its copies) take `hammerScale`. It makes no difference: both are 0 in
  `gBrosStartStats` and nothing ever changes them.
- **`magikoopa_run_spell`** (`src/field/enemies/gunner_guy_boo_magikoopa.cpp`) slows `speedX` by half of `speedY`; the
  line below does it with `speedY` itself.
- **`enemy_check_move`** (`src/field/enemies/enemy_modes.cpp`) takes the `Room` for an array of objects and so tests a
  bit of some other field. It probably wanted the object in the way.
- **`drifter_sink_unused`** (`src/field/enemies/blooper_sand_cheep.cpp`), which nothing calls, is followed by a move
  that rises *by* a height where *to* it was probably meant.
- **The Mecha-Chomp** (`src/battle/enemies/mecha_chomp.cpp`) shows with a lamp at whom it shoots. The broken one
  always shows the wrong bro, and that is probably the joke.
- **`chopper_bros_whirl`** (`src/battle/bros/chopper_bros.cpp`) allows a pause ten times as long as the whole whirl.
- **The same thing twice.** `CartGroundBat::update` (`src/minigame/cart_game.cpp`), `DialogWindow::text_height` and
  `DialogWindow::say` (`src/minigame/dialog_window.cpp`) have two branches that do the same. `paratroopea_strike`
  (`src/field/enemies/troopea_and_others.cpp`) tests for a ledge twice in each of its four directions, so that the
  second test is never reached, and `sprites_draw` (`src/gfx/sprite_alloc.cpp`) compares `animSetId` twice.

## Left over

"Unused" means: no code calls it, no table and no script names it. This was checked with the symbols of the compiled
files, not only by searching the source.

### Whole programs and screens

| What | Where | |
|---|---|---|
| `OldCartGame` | `src/minigame/old_cart_game.cpp`, `src/minigame/old_cart_light.cpp` | An earlier version of the mine cart game, complete with its music (`SONG_OLD_CART`). |
| `RingTest` | `src/minigame/ring_test.cpp`, `src/minigame/ring_test_state.cpp` | A test of the map that scrolls in a ring: an object falls onto the ground. |
| `DebugMenu` | `src/menu/debug_menu.cpp` | A menu that starts the game, picks the save slot and opens the palette test. |
| `PaletteTest` | `src/menu/palette_test.cpp` | Shows palettes. Only `DebugMenu` opens it. |
| The link cable | `src/system/multi_link.cpp`, `src/system/multi_link_irq.s` | The main game has a complete driver for several consoles, and the main loop and the interrupt look after it, but nothing calls `multi_link_open`. |
| `T3dModel` | `src/gfx/t3d_model.cpp` | Models of polygons in a tree, with a camera and a light. |
| `view_model_build` | `src/effect/view_model.cpp` | Another way to draw a solid object, |
| `spin_model_build`, `spin_mesh_build` | `src/effect/spin_model.cpp`, `src/effect/spin_mesh.cpp` | and two more. |
| `gBuildDate` | `src/system/build_date.cpp`, `src/mario_bros/build_date.c` | `Oct  4 2003 06:25:50` for the game and `03-09-30 10:58:58` for *Mario Bros.* |
| `gGsysNames` | `src/system/gsys_names.cpp` | The names the developers had for the system numbers `0x200` to `0x23F`. |
| `gJapaneseCommandNames` | `src/battle/battle_steps.cpp` | The four commands of a battle in Japanese. |
| `Room::step_konami_code` | `src/field/room.cpp` | The opposite case: it runs in every frame on the field and watches for the Konami code (`gKonamiCodeKeys`). Nobody looks at the result. |

### Enemies on the map

Of the 52 behaviors in `gFieldBehaviors` no script starts these:

| Behaviors | What they do |
|---|---|
| 1–4, 6, 7 | simple ones: paths, hopping, wandering around an object (`src/field/enemies/enemy_modes.cpp`). The other two of this family, 0 and 5, are in use: scripts start them with `set_behavior`. |
| 35 | `drifter_start`, a relative of the Blooper that goes for a bro who jumps |
| 40 | `ice_snifit_start_standing` |
| 42 | nothing |
| 47–50 | `src/field/enemies/axis_chaser.cpp`: wandering, walking up to a bro one axis at a time, and two that do next to nothing |

Steps and states without a caller:

- `drifter_run_unused` and its steps, such as `drifter_start_sink_unused`; `buried_fish_chase_unused`, `blooper_chase`
  (`src/field/enemies/blooper_sand_cheep.cpp`)
- `enemy_mode_spawner`, an enemy that brings out others; `enemy_try_start_swoop`, `dry_bones_wait_then_run`,
  `enemy_noop_1`, `enemy_noop_2`, `enemy_noop_3` (`src/field/enemies/enemy_modes.cpp`); `enemy_noop_4`
  (`src/field/enemies/axis_chaser.cpp`)
- `hoverer_start`, `hoverer_look`: looks for a bro around it and drifts away upward (`src/field/enemies/sworm.cpp`)
- `enemy_mode_wander_rush`, `lakipea_move_thrown` (`src/field/enemies/troopea_and_others.cpp`),
  `gunner_guy_bro_ahead_unused` (`src/field/enemies/gunner_guy_boo_magikoopa.cpp`)

### Attacks in battle

| What | Where |
|---|---|
| `unused_dash`, an enemy that runs at the hero | `src/battle/enemies/unused_dash.cpp` |
| `unused_shot_fly`, a shot that gets faster until it leaves the screen | `src/battle/enemies/rookie.cpp` |
| `attack_ram`, a flight straight at the hero and home again, and `attack_wait` | `src/battle/enemies/goomba_and_others.cpp` |
| `attack_skip` | `src/battle/enemies/troopea.cpp` |
| `rookie_random`, `hammer_bro_random`, `parabeanie_random`, `pestnut_random`, `popple_random_attack`, `spiny_random`, `sworm_random`: pick one of the enemy's attacks. The battle scripts do that. | the files of these enemies |
| `anuboo_beam_series`, `boomerang_loop_start`, `glurp_cover`, `jojora_taunt`, `chuckolator_wave_walk`, `chuckolator_wave_walk_home`, `goomdiver_swim_path_1`, `goomdiver_swim_path_2`, `lakipea_throw_hatching_start`, `lakipea_throw_plain_start`, `unused_roy_quake_end` | the files of these enemies |
| `float_jump_mario_rise`, `float_jump_luigi_rise`, `shell_float_mario_rise`, `shell_float_luigi_rise` | `src/battle/bros/dodge.cpp`, `src/battle/bros/dodge_shell.cpp` |
| `HIT_THIRD`, a third Bros. Attack for a weapon | `include/battle/damage.h` |
| `unused_motion_start`, `unused_motion_step`, `unused_fall_step`, `unused_other_hero_go_home` | `src/battle/unused_lib.cpp` |
| `draw_actor_box`, shows the boxes that touch each other | `src/battle/battle_engine.cpp` |
| `dodge_sign_get` | `src/battle/battle_hud.cpp` |
| `BattleBackground::load_rect_anims`, `BattleBackground::step_rect_anims` | `src/battle/battle_bg_anims.cpp` |
| `chain_create`, `chain_step_and_draw` | `src/effect/battle_effects.cpp` |

### Script commands

These have a number and a handler, but no script uses them:

- **Field**: `branch_if_bros_alias`, `replace_palette`, `tween_rotation`, `entry_play_anim_then_idle`,
  `entry_control_palette_anim`, `set_path_point`, `set_orbit_sectors`, `set_layer_speeds`, `set_camera_centered`,
  `end_pair_move_unstuck`, `revive_enemies`, `set_var_map_cell`, `set_var_contact_keys`, `set_watch_box`
- **Battle**: `block_keys`, `branch_if_slot_still`, `set_var_distance`, `swap_slots`, `slot_set_hit_status`,
  `free_extra_slot`, `set_next_battle`, `set_menu_after`, `scroll`
- **Menu**: `own_set_shown`, `slot_set_shown`, `slot_set_value`, `own_play_sprite_anim`, `slot_play_sprite_anim`,
  `slot_show_sprite_anim`, `wait_unpacking`

`ScriptCommands::cmd_text_box_raw`, `ScriptCommands::cmd_none`, `ScriptCommands::cmd_none_2` and
`MenuScript::speech_box_at` are not even in a table.

### Other functions

| What | Where |
|---|---|
| `bros_attack_enable`, `bros_attack_disable`, `var_count_down` | `src/script/script_vars.cpp` |
| `nop_method_1`, `nop_method_3`, `nop_method_5` | `src/field/overlay_obj.cpp` |
| `Bro::attach_sign_unused` | `src/field/bros/bro.cpp` |
| `FieldMap::set_metatiles`, `FieldMap::start_waves` | `src/field/field_map_anim.cpp` |
| `area_get_area`, `area_get_layout`, `area_set_field`, `RingWipeTask` | `src/field/field_map_load.cpp` |
| `tasks_pause_all`, `tasks_resume_all` | `src/system/task.cpp` |
| `session_restart` | `src/system/session.cpp` |
| `clear_on_b_button` | `src/system/party.cpp` |
| `sys_unused_nop`, `oam_affine_identity_init` | `src/system/main.cpp` |
| `eeprom_read_all`, `eeprom_write_all`, `eeprom_clear_block`, `eeprom_write_end`, `save_slot_write_at_once` | `src/system/save.cpp` |
| `table_copy_bytes`, `table_copy_words`, `tile_copy_or_8888`: three ways to copy a small table, like trials | `src/system/table_copies.s` |
| `PauseMenu::tween_save_sprite_state` | `src/menu/pause_menu.cpp` |
| `Canvas::draw_line` | `src/gfx/canvas.cpp` |
| `oam_nodes_clear`, `oam_nodes_sort`, `oam_nodes_write`: in C++, the game runs the ones in assembly | `src/gfx/sprite.cpp` |
| `tile_pixel`, `tile_hline`, `tile_vline` | `src/gfx/tile_shapes.s` |
| `line_scroll_start`, `line_scroll_fill_wave`, `line_scroll_stop`: wavy lines | `src/effect/line_scroll.cpp` |
| `MovingSprite` and the quaternions (`quat_mul` …) | `src/math/spline_path.cpp` |
| a library for vectors of whole numbers (`vec2_add_int`, `vec3_cross_int` …) | `src/field/enemies/enemy_base.cpp` |
| `mb_koopa_stop`, `mb_sidestepper_animate_turn`, `mb_battle_draw_icon_step`, `mb_draw_framed_number`, `mb_draw_unused_label`, `mb_link_handshake_init`, `m4a_unused` | `src/mario_bros/` |

### Data

| What | Where |
|---|---|
| `gUnusedRoomTable` | `src/field/room.cpp` |
| `gUnusedSquashSizes`, `gUnusedDpadHeadings` | `src/field/bros/bros.cpp` |
| `gUnusedOffsets` | `src/menu/pause_menu.cpp` |
| `gUnusedCreditsPoints` | `src/menu/credits.cpp` |
| `gUnusedCollisionGrid8`, `gUnusedCollisionGrid9`, `gUnusedCollisionGrid45`, `gUnusedCollisionGrid47`, `gUnusedCollisionGrid50`, `gUnusedCollisionGrid59`, `gUnusedCollisionGrid409`, `gUnusedCollisionGrid434`: collision data of maps | `config/symbols.txt` |
| `gUnusedWaterShoreTiles`, `gUnusedWhiteArcTiles1`, `gUnusedWhiteArcTiles2` | `config/symbols.txt` |
| `gUnusedResultMap`, `gUnusedResultPalettes`, `gUnusedHelpMap`, `gUnusedHelpTiles`, `gUnusedHelpPalette`, `gUnusedMenuPalettes`, `gUnusedYellowPalette`, `gUnusedBluePalette` | `config/symbols.txt` |
| `gBattleBgUnusedMetatiles`, `gBattleBgUnusedLayer0`, `gBattleBgUnusedLayer1`: a background for battles | `config/symbols.txt` |
| `gSoundUnused` | `src/sound/sound_driver.c` |
| `gUnusedTitleLetterY`, `gUnusedBonusSignTiles`, `gUnusedContinueBoxTiles`, `gUnusedResultTiles1`, `gUnusedResultTiles2`, `gUnusedBoxEdgeTiles`, `gUnusedLabelTiles`, `gUnusedEggTiles`, `gUnusedEnemyKinds` | `src/mario_bros/` |

Some words behind code in `src/system/crt0.s`, `src/system/unpack_task.s` and `src/system/multi_link_irq.s` are read
by nothing either. What they are for is not known.

### Values that are never set or never read

- `World.hidePanels`, `BATTLE_VAR_49`, `Sys.swapUpDown` and `Sys.swapRightLeft` are tested but never set.
- `ActorPart.hadStatus`, `gRunningScreen` and `PaletteFader.fadeSixteenth` are set but never read.
- The key slots 2 and 3 are kept up like the two others, and nothing reads them.
