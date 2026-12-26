#include <stdio.h>
#include <stdlib.h>
#include <time.h>

#include "game.h"
#include "raylib.h"

#define CELL 32            /* pixels per map cell */
#define MAP_W 20
#define MAP_H 14

/* Draw every cell of the map as a colored square. */
static void draw_map(const Game *g)
{
    for (int y = 0; y < g->height; y++) {
        for (int x = 0; x < g->width; x++) {
            Color c = ((x + y) % 2 == 0) ? (Color){ 20, 24, 50, 255 } : (Color){ 26, 30, 60, 255 };
            switch (g->grid[y][x]) {
            case CELL_WALL:    c = GRAY;                       break;
            case CELL_SNAKE:   c = (Color){ 80, 230, 140, 255 }; break;
            case CELL_FOOD:    c = RED;                        break;
            case CELL_SPECIAL: c = PURPLE;                     break;
            default:                                           break;
            }
            DrawRectangle(x * CELL, y * CELL + 40, CELL - 1, CELL - 1, c);
        }
    }
}

int main(void)
{
    Game game;

    srand((unsigned)time(NULL));
    if (!game_create(&game, MAP_W, MAP_H))
        return 1;
    game_reset(&game);

    InitWindow(MAP_W * CELL, MAP_H * CELL + 76, "Neon Snake - stage 1 (map)");
    SetTargetFPS(60);
    while (!WindowShouldClose()) {
        if (IsKeyPressed(KEY_R))
            game_reset(&game);              /* a new random map */

        BeginDrawing();
        ClearBackground((Color){ 10, 12, 30, 255 });
        DrawText("Stage 1: press R for a new random map", 10, 10, 20, RAYWHITE);
        draw_map(&game);
        EndDrawing();
    }
    CloseWindow();
    game_destroy(&game);
    return 0;
}
