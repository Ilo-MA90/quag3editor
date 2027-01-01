# Quagmire 3 engine and level editor.  Needs SDL2 (sdl2-config on the PATH).
#   make            build ./quagmire3
CXX ?= c++
SRC := src/app.cpp src/gfx.cpp src/look.cpp src/world.cpp src/sammy.cpp src/enemies.cpp src/selftest.cpp src/sound.cpp src/original.cpp
HDR := src/softblur.h src/hunter.inc src/thief.inc src/title_anim.inc src/title_hi_base.inc src/title_hi_objects.inc src/original.h src/gfx.h src/look.h src/world.h src/enemies.h src/sound.h src/font_atlas.inc src/sammy_art.inc src/sammy_sounds.inc src/q3_backgrounds.inc src/quagmire_art.inc src/music_title.inc src/ninja_sounds.inc src/zombie_sounds.inc src/angel_sounds.inc src/lock_sounds.inc
CXXFLAGS ?= -O2
ALL_FLAGS = $(CXXFLAGS) -std=c++17 -Wall -Wextra $(shell sdl2-config --cflags)
SDL_LIBS ?= $(shell sdl2-config --libs)
ALL_LIBS = $(LDLIBS) $(SDL_LIBS)

quagmire3: $(SRC) $(HDR)
	$(CXX) $(ALL_FLAGS) $(SRC) -o $@ $(LDFLAGS) $(ALL_LIBS)

clean:
	rm -f quagmire3

.PHONY: clean
