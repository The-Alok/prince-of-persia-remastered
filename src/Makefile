# Project: SDLPoP

CC = gcc
RM = rm -f

HFILES = common.h config.h data.h proto.h types.h pak.h mac_asset_import.h mac_archive.h video_filters.h
OBJ = main.o data.o seg000.o seg001.o seg002.o seg003.o seg004.o seg005.o seg006.o seg007.o seg008.o seg009.o sands_dungeon.o sands_palace.o pak.o video_filters.o seqtbl.o replay.o options.o lighting.o screenshot.o menu.o midi.o opl3.o stb_vorbis.o
BIN = ../prince
ENGINE = ../runtime/prince-engine

OS      := $(shell uname)

CPPFLAGS += -Wall -D_GNU_SOURCE=1
CFLAGS += -std=c99 -O2

LIBS := $(shell pkg-config --libs sdl2 SDL2_image)
CFLAGS += $(shell pkg-config --cflags sdl2 SDL2_image)

LAUNCHER_LIBS = -lcrypto
ifeq ($(OS),Darwin)
LAUNCHER_LIBS =
CPPFLAGS += -D_THREAD_SAFE -DOSX
endif

all: $(BIN) $(ENGINE)

seg008.o: mac_palace_palette.h sands_time_palette.h
seg006.o: mac_sword_table.h

clean:
	$(RM) $(OBJ) launcher.o pack_install.o mac_asset_import.o mac_archive.o $(BIN) $(ENGINE) ../runtime/prince-update

install:
	./install.sh

uninstall:
	./uninstall.sh

$(ENGINE): $(OBJ)
	mkdir -p ../runtime
	$(CC) $(LDFLAGS) $(OBJ) -o $@ $(LIBS) -lm

$(BIN): launcher.o pack_install.o mac_asset_import.o mac_archive.o
	$(CC) $(LDFLAGS) launcher.o pack_install.o mac_asset_import.o mac_archive.o -o $@ $(LIBS) $(LAUNCHER_LIBS) -lm

%.o: %.c $(HFILES)
	$(CC) $(CPPFLAGS) $(CFLAGS) $(LDFLAGS) -c $<

.PHONY: all clean


mac_archive.o: third_party/libxad/stuffit.inc third_party/libxad/compress.inc

launcher.o: launcher_updates.h launcher_updates.inc launcher_packs.inc pack_catalog.h pack_install.h
pack_install.o: pack_install.h pack_downloads.inc
pak.o: pack_catalog.h sands_steel.inc sands_pose_art.inc

seg000.o: save_slots.inc
menu.o: slot_menu.inc quickload_hold.inc
menu.o: remastered_menu.inc move_guide.inc
menu.o: presets.inc
menu.o seg000.o seg003.o launcher.o: presets.h save_slots.h
menu.o seg000.o seg009.o launcher.o: gamepad.h
seg009.o: gamepad.inc
menu.o: gamepad_menu.inc settings_menu.inc
launcher.o: launcher_gamepad.inc
options.o seg000.o seg003.o seg006.o seg009.o menu.o: rewind.h
seg000.o: rewind.inc
menu.o seg000.o seg003.o: exploration.h
seg000.o: exploration.inc statistics.inc achievements.inc
seg009.o: statistics.h
menu.o seg000.o seg003.o seg006.o: statistics.h
seg000.o seg003.o seg008.o seg009.o menu.o: trials.h
seg000.o: trials.inc
menu.o: trial_menu.inc
menu.o: statistics_menu.inc achievement_menu.inc
menu.o: map_menu.inc
seg009.o: ambience.inc
seg008.o: character_shadows.inc sands_effects.inc sands_gilded_ash.inc
lighting.o: ambient_lighting.inc room_particles.inc room_weather.inc
sands_dungeon.o: sands_cellar.inc

# Optional in development. Release builders always include the helper.
ifneq ($(shell command -v go 2>/dev/null),)
all: updater
endif
.PHONY: updater
updater:
	cd ../tools/updater && CGO_ENABLED=0 go build -trimpath -buildvcs=false -ldflags="-s -w" -o ../../runtime/prince-update .
