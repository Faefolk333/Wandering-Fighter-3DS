include $(DEVKITARM)/3ds_rules
TARGET := wandering-fighter
ROMFS ?= romfs
SMDH_TITLE ?= Wandering Fighter - prototype
SMDH_DESCRIPTION ?= Area 1 movement and art experiment
ARCH := -march=armv6k -mtune=mpcore -mfloat-abi=hard -mtp=soft
CFLAGS := -Wall -Wextra -O2 -ffunction-sections -fdata-sections $(ARCH) -I$(CTRULIB)/include -I$(PORTLIBS)/include
LDFLAGS := -specs=3dsx.specs $(ARCH) -Wl,--gc-sections -L$(CTRULIB)/lib -L$(PORTLIBS)/lib

.PHONY: all
all: $(TARGET).3dsx

wf_presentation.o: source/object_ink_data.h
$(patsubst source/%.c,%.o,$(wildcard source/wf_*.c)) main.o: source/wf_presentation.h

main.o: source/main.c source/assets.h source/physics.h source/wf_viewport.h source/wf_presentation.h source/wf_input.h source/wf_movement_game.h source/wf_body.h source/wf_combat.h source/wf_events.h source/wf_grass.h source/wf_grass_death.h source/wf_grass_encounter.h source/wf_gold.h source/wf_player_hurt.h source/wf_revival.h source/wf_player_death.h source/wf_continue_menu.h source/wf_scene_flow.h source/wf_map.h source/wf_frontend.h source/wf_scene_globals.h source/wf_tutorial.h source/wf_tutorial_display.h source/wf_area1.h
	$(CC) $(CFLAGS) -c source/main.c -o $@

# Explicit compile-only target; does not rebuild the released prototype.
$(patsubst source/%.c,%.o,$(wildcard source/wf_*.c)) main.o: source/wf_motion.h
wf_motion.o: source/object_activation_data.h
$(patsubst source/%.c,%.o,$(wildcard source/wf_*.c)) main.o: source/wf_events.h
$(patsubst source/%.c,%.o,$(wildcard source/wf_*.c)) main.o: source/wf_tutorial.h
$(patsubst source/%.c,%.o,$(wildcard source/wf_*.c)) main.o: source/wf_frontend.h source/wf_scene_flow.h

# Compile-only full source profiles; no package is built by object targets.
main.o: source/wf_area2a.h
wf_area2a.o wf_area2a_display.o wf_area2b.o wf_scene_flow.o: source/wf_area2a.h
main.o: source/wf_area2b.h
main.o: source/wf_area3.h
wf_area3.o: source/wf_area3.c source/wf_area3.h source/wf_tutorial.c source/area3_script_data.h
	$(CC) $(CFLAGS) -c source/wf_area3.c -o $@
wf_area3_display.o: source/wf_area3_display.c source/wf_area3.h source/wf_tutorial_display.c source/area3_display_data.h
	$(CC) $(CFLAGS) -c source/wf_area3_display.c -o $@
wf_area2b.o: source/wf_area2b.c source/wf_area2b.h source/wf_tutorial.c source/area2b_script_data.h
	$(CC) $(CFLAGS) -c source/wf_area2b.c -o $@
wf_area2b_display.o: source/wf_area2b_display.c source/wf_area2b.h source/wf_tutorial_display.c source/area2b_display_data.h
	$(CC) $(CFLAGS) -c source/wf_area2b_display.c -o $@
wf_area2a.o: source/wf_area2a.c source/wf_area2a.h source/wf_tutorial.c source/area2a_script_data.h
	$(CC) $(CFLAGS) -c source/wf_area2a.c -o $@

wf_area2a_display.o: source/wf_area2a_display.c source/wf_area2a.h source/wf_tutorial_display.c source/area2a_display_data.h
	$(CC) $(CFLAGS) -c source/wf_area2a_display.c -o $@

wf_area1.o: source/wf_area1.c source/wf_area1.h source/wf_tutorial.c source/area1_script_data.h
	$(CC) $(CFLAGS) -c source/wf_area1.c -o $@

wf_area1_display.o: source/wf_area1_display.c source/wf_area1.h source/wf_tutorial_display.c source/area1_display_data.h
	$(CC) $(CFLAGS) -c source/wf_area1_display.c -o $@

wf_large_scene.o: source/wf_large_scene.c source/wf_large_scene.h source/wf_scene_globals.h
	$(CC) $(CFLAGS) -c source/wf_large_scene.c -o $@

wf_tutorial.o: source/wf_tutorial.c source/wf_tutorial.h source/tutorial_script_data.h source/wf_animation.h source/wf_large_scene.h source/wf_scene_flow.h source/wf_motion.h source/wf_tutorial_display.h
	$(CC) $(CFLAGS) -c source/wf_tutorial.c -o $@

wf_tutorial_display.o: source/wf_tutorial_display.c source/wf_tutorial_display.h source/wf_tutorial.h source/tutorial_display_data.h source/wf_presentation.h source/wf_viewport.h
	$(CC) $(CFLAGS) -c source/wf_tutorial_display.c -o $@

wf_motion.o: source/wf_motion.c source/wf_motion.h
	$(CC) $(CFLAGS) -c source/wf_motion.c -o $@

wf_animation.o: source/wf_animation.c source/wf_animation.h
	$(CC) $(CFLAGS) -c source/wf_animation.c -o $@

wf_body.o: source/wf_body.c source/wf_body.h source/body_data.h source/wf_events.h
	$(CC) $(CFLAGS) -c source/wf_body.c -o $@

wf_combat.o: source/wf_combat.c source/wf_combat.h source/combat_rules.h source/wf_movement_game.h source/wf_body.h source/wf_events.h
	$(CC) $(CFLAGS) -c source/wf_combat.c -o $@

wf_collision.o: source/wf_collision.c source/wf_collision.h
	$(CC) $(CFLAGS) -c source/wf_collision.c -o $@

wf_contacts.o: source/wf_contacts.c source/wf_contacts.h source/wf_collision.h
	$(CC) $(CFLAGS) -c source/wf_contacts.c -o $@

wf_contact_dispatch.o: source/wf_contact_dispatch.c source/wf_contact_dispatch.h source/wf_contacts.h source/wf_events.h
	$(CC) $(CFLAGS) -c source/wf_contact_dispatch.c -o $@

wf_enemy_hits.o: source/wf_enemy_hits.c source/wf_enemy_hits.h source/enemy_hit_rules.h source/wf_contact_dispatch.h source/wf_movement_game.h source/wf_body.h source/wf_events.h
	$(CC) $(CFLAGS) -c source/wf_enemy_hits.c -o $@

wf_grass.o: source/wf_grass.c source/wf_grass.h source/grass_data.h source/wf_animation.h source/wf_events.h
	$(CC) $(CFLAGS) -c source/wf_grass.c -o $@

wf_grass_death.o: source/wf_grass_death.c source/wf_grass_death.h source/grass_death_data.h source/wf_grass.h source/wf_motion.h source/wf_events.h
	$(CC) $(CFLAGS) -c source/wf_grass_death.c -o $@

wf_grass_encounter.o: source/wf_grass_encounter.c source/wf_grass_encounter.h source/wf_grass_death.h source/wf_grass.h source/wf_enemy_hits.h source/wf_movement_game.h source/wf_events.h source/wf_gold.h source/wf_player_hurt.h source/wf_revival.h source/wf_player_death.h
	$(CC) $(CFLAGS) -c source/wf_grass_encounter.c -o $@

wf_player_hurt.o: source/wf_player_hurt.c source/wf_player_hurt.h source/player_hurt_rules.h source/player_hurt_data.h source/wf_events.h
	$(CC) $(CFLAGS) -c source/wf_player_hurt.c -o $@

wf_revival.o: source/wf_revival.c source/wf_revival.h source/revival_data.h source/wf_events.h source/wf_motion.h source/wf_animation.h
	$(CC) $(CFLAGS) -c source/wf_revival.c -o $@

wf_player_death.o: source/wf_player_death.c source/wf_player_death.h source/player_death_data.h source/wf_events.h source/wf_motion.h source/wf_animation.h
	$(CC) $(CFLAGS) -c source/wf_player_death.c -o $@

wf_gold.o: source/wf_gold.c source/wf_gold.h source/gold_data.h source/gold_rules.h source/wf_grass_death.h source/wf_contacts.h source/wf_events.h
	$(CC) $(CFLAGS) -c source/wf_gold.c -o $@

wf_gold_solids.o: source/wf_gold_solids.c source/wf_gold.h source/gold_solid_rules.h source/wf_contact_dispatch.h
	$(CC) $(CFLAGS) -c source/wf_gold_solids.c -o $@

wf_input.o: source/wf_input.c source/wf_input.h
	$(CC) $(CFLAGS) -c source/wf_input.c -o $@

wf_events.o: source/wf_events.c source/wf_events.h source/wf_input.h source/wf_collision.h
	$(CC) $(CFLAGS) -c source/wf_events.c -o $@

wf_movement_game.o: source/wf_movement_game.c source/wf_movement_game.h source/wf_events.h source/movement_rules.h
	$(CC) $(CFLAGS) -c source/wf_movement_game.c -o $@

wf_save.o: source/wf_save.c source/wf_save.h
	$(CC) $(CFLAGS) -c source/wf_save.c -o $@

wf_continue_menu.o: source/wf_continue_menu.c source/wf_continue_menu.h source/continue_menu_data.h source/wf_save.h source/wf_events.h
	$(CC) $(CFLAGS) -c source/wf_continue_menu.c -o $@

wf_scene_globals.o: source/wf_scene_globals.c source/wf_scene_globals.h source/scene_global_data.h
	$(CC) $(CFLAGS) -c source/wf_scene_globals.c -o $@

wf_map.o: source/wf_map.c source/wf_map.h source/map_data.h source/wf_scene_globals.h source/wf_continue_menu.h source/wf_motion.h source/wf_animation.h
	$(CC) $(CFLAGS) -c source/wf_map.c -o $@

wf_scene_flow.o: source/wf_scene_flow.c source/wf_scene_flow.h source/scene_flow_data.h source/wf_scene_globals.h source/wf_map.h source/wf_continue_menu.h source/wf_movement_game.h source/wf_grass_encounter.h source/wf_frontend.h source/wf_tutorial.h
	$(CC) $(CFLAGS) -c source/wf_scene_flow.c -o $@

wf_frontend.o: source/wf_frontend.c source/wf_frontend.h source/frontend_data.h source/wf_scene_globals.h source/wf_motion.h source/wf_animation.h source/wf_save.h
	$(CC) $(CFLAGS) -c source/wf_frontend.c -o $@

wf_presentation.o: source/wf_presentation.c source/wf_presentation.h
	$(CC) $(CFLAGS) -c source/wf_presentation.c -o $@

$(TARGET).elf: main.o wf_presentation.o wf_input.o wf_events.o wf_collision.o wf_movement_game.o wf_body.o wf_animation.o wf_combat.o wf_grass.o wf_grass_death.o wf_motion.o wf_grass_encounter.o wf_enemy_hits.o wf_contact_dispatch.o wf_contacts.o wf_gold.o wf_gold_solids.o wf_player_hurt.o wf_revival.o wf_player_death.o wf_continue_menu.o wf_save.o wf_scene_globals.o wf_map.o wf_scene_flow.o wf_frontend.o wf_large_scene.o wf_tutorial.o wf_tutorial_display.o wf_area1.o wf_area1_display.o wf_area2a.o wf_area2a_display.o
	$(CC) $(LDFLAGS) -Wl,-Map,$(@:.elf=.map) $^ -lctru -lm -lz -o $@
$(TARGET).elf: wf_area2b.o wf_area2b_display.o
$(TARGET).elf: wf_area3.o wf_area3_display.o

$(TARGET).smdh:
	smdhtool --create "$(SMDH_TITLE)" "$(SMDH_DESCRIPTION)" "Private homebrew port experiment" $(CTRULIB)/default_icon.png $@

$(TARGET).3dsx: $(TARGET).elf $(TARGET).smdh $(wildcard $(ROMFS)/* $(ROMFS)/audio/*)
	3dsxtool $< $@ --smdh=$(TARGET).smdh --romfs=$(ROMFS)
main.o: source/wf_area4.h
wf_area4a.o: source/wf_area4a.c source/wf_area4.h source/wf_tutorial.c source/area4a_script_data.h
	$(CC) $(CFLAGS) -c source/wf_area4a.c -o $@
wf_area4a_display.o: source/wf_area4a_display.c source/wf_area4.h source/wf_tutorial_display.c source/area4a_display_data.h
	$(CC) $(CFLAGS) -c source/wf_area4a_display.c -o $@
wf_area4b.o: source/wf_area4b.c source/wf_area4.h source/wf_tutorial.c source/area4b_script_data.h
	$(CC) $(CFLAGS) -c source/wf_area4b.c -o $@
wf_area4b_display.o: source/wf_area4b_display.c source/wf_area4.h source/wf_tutorial_display.c source/area4b_display_data.h
	$(CC) $(CFLAGS) -c source/wf_area4b_display.c -o $@
wf_area4c.o: source/wf_area4c.c source/wf_area4.h source/wf_tutorial.c source/area4c_script_data.h
	$(CC) $(CFLAGS) -c source/wf_area4c.c -o $@
wf_area4c_display.o: source/wf_area4c_display.c source/wf_area4.h source/wf_tutorial_display.c source/area4c_display_data.h
	$(CC) $(CFLAGS) -c source/wf_area4c_display.c -o $@
$(TARGET).elf: wf_area4a.o wf_area4a_display.o wf_area4b.o wf_area4b_display.o wf_area4c.o wf_area4c_display.o



# Manifest-driven batch recipes; default package targets are never run here.
include stage_batch_objects.mk

# Portable checkpoint codec/journal; object targets remain compile-only.
main.o: source/wf_persistence.h
wf_persistence.o: source/wf_persistence.c source/wf_persistence.h source/wf_save.h
	$(CC) $(CFLAGS) -c source/wf_persistence.c -o $@
$(TARGET).elf: wf_persistence.o

# Streaming software32-voice effects mixer; object-only targets never package.
$(patsubst source/%.c,%.o,$(wildcard source/wf_*.c)) main.o: source/wf_audio_commands.h
main.o: source/wf_audio.h source/wf_audio_device.h
wf_audio.o: source/wf_audio.c source/wf_audio.h source/wf_audio_commands.h
	$(CC) $(CFLAGS) -c source/wf_audio.c -o $@
wf_audio_device.o: source/wf_audio_device.c source/wf_audio_device.h source/wf_audio.h source/wf_music.h
	$(CC) $(CFLAGS) -DWF_3DS_AUDIO -c source/wf_audio_device.c -o $@
$(TARGET).elf: wf_audio.o wf_audio_device.o
wf_music.o: source/wf_music.c source/wf_music.h
	$(CC) $(CFLAGS) -c source/wf_music.c -o $@
$(TARGET).elf: wf_music.o
$(patsubst source/%.c,%.o,$(wildcard source/wf_*.c)) main.o: source/wf_music.h

# Lossless compact-art view/ownership. Explicit objects never package.
main.o: source/wf_pixels.h
$(patsubst source/%.c,%.o,$(wildcard source/wf_*display.c)): source/wf_pixels.h
wf_pixels.o: source/wf_pixels.c source/wf_pixels.h
	$(CC) $(CFLAGS) -c source/wf_pixels.c -o $@
$(TARGET).elf: wf_pixels.o

# Immutable masks share one compiled bank; per-profile dimensions stay local.
wf_shared_masks.o: source/wf_shared_masks.c source/wf_shared_masks.h
	$(CC) $(CFLAGS) -c source/wf_shared_masks.c -o $@
$(TARGET).elf: wf_shared_masks.o
$(patsubst source/%.c,%.o,$(wildcard source/wf_area*.c)) wf_tutorial.o: source/wf_shared_masks.h

# Expression results/selection/RNG stay per VM; only token bytes are shared.
wf_shared_expressions.o: source/wf_shared_expressions.c source/wf_shared_expressions.h
	$(CC) $(CFLAGS) -c source/wf_shared_expressions.c -o $@
$(TARGET).elf: wf_shared_expressions.o
$(patsubst source/%.c,%.o,$(wildcard source/wf_area*.c)) wf_tutorial.o: source/wf_shared_expressions.h

# Source descriptors only; rule edge/selection/transaction state stays local.
wf_shared_rules.o: source/wf_shared_rules.c source/wf_shared_rules.h source/wf_script_types.h source/wf_shared_expressions.h
	$(CC) $(CFLAGS) -c source/wf_shared_rules.c -o $@
$(TARGET).elf: wf_shared_rules.o
$(patsubst source/%.c,%.o,$(wildcard source/wf_area*.c)) wf_tutorial.o: source/wf_shared_rules.h source/wf_script_types.h

$(TARGET).elf: wf_resume.o wf_resume_disk.o wf_bottom_ui.o
wf_resume.o: source/wf_resume.c source/wf_resume.h
	$(CC) $(CFLAGS) -c source/wf_resume.c -o $@
wf_resume_disk.o: source/wf_resume_disk.c source/wf_resume.h
	$(CC) $(CFLAGS) -c source/wf_resume_disk.c -o $@
wf_bottom_ui.o: source/wf_bottom_ui.c source/wf_bottom_ui.h
	$(CC) $(CFLAGS) -c source/wf_bottom_ui.c -o $@
$(patsubst source/%.c,%.o,$(wildcard source/wf_*.c)) main.o: source/wf_large_scene.h source/wf_input.h
main.o: source/wf_resume.h source/wf_bottom_ui.h source/wf_platform.h
wf_platform.o: source/wf_platform.c source/wf_platform.h
	$(CC) $(CFLAGS) -c source/wf_platform.c -o $@
$(TARGET).elf: wf_platform.o

