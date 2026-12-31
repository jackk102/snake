# Neon Snake - build file
#
#   make        build the game  ->  ./snake
#   make run    build and run it
#   make clean

SRC     = main.c app.c game.c render.c sound.c music.c rhythm.c
HEADERS = app.h game.h render.h sound.h music.h rhythm.h
CFLAGS ?= -std=c11 -Wall -Wextra -O2
RAYLIB ?= deps/raylib/src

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

clean:
	rm -f snake snake_highscore.txt neon-snake-web.zip

.PHONY: run clean
