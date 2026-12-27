# Optional RG28XX gift Pak. Run under the same toolchain as the H700 launcher.
PLATFORM = h700
include ../../h700/platform/makefile.env

CC = $(CROSS_COMPILE)gcc
CPPFLAGS += -Ibuild -I../common -I../../h700/platform -I../../h700/libmsettings
CPPFLAGS += -DPLATFORM=\"h700\" -DUSE_SDL2
CFLAGS += $(ARCH) -O3 -std=gnu99
LDLIBS += $(LIBS) -lmsettings -ldl -lpthread -lm -lz -lSDL2 -lSDL2_image -lSDL2_ttf

SOURCE = encyclopedia.c ../common/utils.c ../common/api.c ../common/scaler.c ../../h700/platform/platform.c
PRODUCT = build/h700/encyclopedia.elf
PYTHON ?= python3

.PHONY: all
all: $(PRODUCT)

build/catalog.h: catalog.json registry.json episodes.json timeline.json connections.json relationships.json image-credits.json episode-images.json build_catalog.py
	mkdir -p build
	$(PYTHON) build_catalog.py $@

$(PRODUCT): $(SOURCE) ../common/trek_home.h ../common/trek_sound.h build/catalog.h
	mkdir -p $(@D)
	$(CC) $(CPPFLAGS) $(CFLAGS) $(SOURCE) -o $@ $(LDFLAGS) $(LDLIBS)
