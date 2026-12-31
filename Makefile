# Neon Snake - build file
#
#   make            build the desktop version  ->  ./snake
#   make run        build and run it
#   make web        build the browser version  ->  web/index.html   (needs ./setup_web.sh first)
#   make serve      test the browser version at http://localhost:8080
#   make itch       zip the browser version for itch.io  ->  neon-snake-web.zip
#   make clean

SRC     = main.c app.c game.c render.c sound.c music.c rhythm.c boss.c
HEADERS = app.h game.h render.h sound.h music.h rhythm.h boss.h
CFLAGS ?= -std=c11 -Wall -Wextra -O2

# Quick test of the hidden boss level:  make run BOSS_SCORE=60
ifdef BOSS_SCORE
CFLAGS += -DBOSS_SCORE=$(BOSS_SCORE)
.PHONY: snake
endif

# Desktop Raylib (built by ./setup.sh)
RAYLIB  ?= deps/raylib/src
# Browser Raylib (built by ./setup_web.sh)
RAYLIB_WEB ?= deps/raylib-web/src

UNAME := $(shell uname -s)
ifeq ($(UNAME),Darwin)
    LIBS = -framework OpenGL -framework Cocoa -framework IOKit -framework CoreAudio -framework CoreVideo
else
    LIBS = -lGL -lm -lpthread -ldl -lrt -lX11
endif

snake: $(SRC) $(HEADERS)
	$(CC) $(CFLAGS) $(SRC) -I$(RAYLIB) $(RAYLIB)/libraylib.a $(LIBS) -o snake

run: snake
	./snake

web: $(SRC) $(HEADERS)
	mkdir -p web
	emcc $(SRC) -o web/index.html -Os -Wall -I$(RAYLIB_WEB) $(RAYLIB_WEB)/libraylib.a \
	    -DPLATFORM_WEB -s USE_GLFW=3 -s EXPORTED_RUNTIME_METHODS=ccall \
	    --shell-file $(RAYLIB_WEB)/minshell.html

serve:
	python3 -m http.server 8080 --directory web

itch: web
	cd web && zip -r ../neon-snake-web.zip index.html index.js index.wasm

clean:
	rm -f snake snake_highscore.txt neon-snake-web.zip
	rm -rf web

.PHONY: run web serve itch clean
