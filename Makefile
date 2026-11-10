# Quagmire 3 engine and level editor.  Needs SDL2 (sdl2-config on the PATH).
#   make            build ./quagmire3
#   make test       build and run the self-test on the sample levels
CXX ?= c++
SRC := src/app.cpp src/gfx.cpp src/world.cpp src/selftest.cpp
HDR := src/gfx.h src/world.h src/font_atlas.inc
CXXFLAGS ?= -O2
ALL_FLAGS = $(CXXFLAGS) -std=c++17 -Wall -Wextra $(shell sdl2-config --cflags)
ALL_LIBS = $(LDLIBS) $(shell sdl2-config --libs)

quagmire3: $(SRC) $(HDR)
	$(CXX) $(ALL_FLAGS) $(SRC) -o $@ $(LDFLAGS) $(ALL_LIBS)

test: quagmire3
	./quagmire3 --selftest levels

clean:
	rm -f quagmire3

.PHONY: test clean
