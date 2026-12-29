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

/* Turn the keyboard into queued turns. */
static void read_turns(Game *g)
{
    if (IsKeyPressed(KEY_W) || IsKeyPressed(KEY_UP))    game_queue_turn(g, DIR_UP);
    if (IsKeyPressed(KEY_A) || IsKeyPressed(KEY_LEFT))  game_queue_turn(g, DIR_LEFT);
    if (IsKeyPressed(KEY_S) || IsKeyPressed(KEY_DOWN))  game_queue_turn(g, DIR_DOWN);
    if (IsKeyPressed(KEY_D) || IsKeyPressed(KEY_RIGHT)) game_queue_turn(g, DIR_RIGHT);
}

int main(void)
{
    Game game;
    float acc_ms = 0.0f;

    srand((unsigned)time(NULL));
    if (!game_create(&game, MAP_W, MAP_H))
        return 1;
    game_reset(&game);

    InitWindow(MAP_W * CELL, MAP_H * CELL + 76, "Neon Snake - simple version");
    SetTargetFPS(60);
    while (!WindowShouldClose()) {
        if (game.state == STATE_RUNNING) {
            read_turns(&game);
            acc_ms += GetFrameTime() * 1000.0f;
            while (acc_ms >= (float)game_tick_ms(&game) && game.state == STATE_RUNNING) {
                acc_ms -= (float)game_tick_ms(&game);
                game_step(&game);
            }
        } else if (IsKeyPressed(KEY_ENTER)) {
            game_reset(&game);              /* play again */
            acc_ms = 0.0f;
        }

        BeginDrawing();
        ClearBackground((Color){ 10, 12, 30, 255 });
        {
            char hud[128];
            snprintf(hud, sizeof hud, "Score %d  Level %d  Lives %d  Length %d  Food %d/%d",
                     game.score, game.level, game.lives, game.length, game.foods_eaten, WIN_FOODS);
            DrawText(hud, 10, 10, 20, RAYWHITE);
        }
        draw_map(&game);
        DrawText(game.message, 10, MAP_H * CELL + 44, 20, (Color){ 220, 230, 255, 255 });
        if (game.state != STATE_RUNNING) {
            DrawRectangle(0, 120, MAP_W * CELL, 120, (Color){ 0, 0, 0, 190 });
            DrawText(game.state == STATE_WON ? "YOU WIN!" : "GAME OVER", 200, 140, 50, RAYWHITE);
            DrawText("Press ENTER to play again", 190, 205, 24, RAYWHITE);
        }
        EndDrawing();
    }
    CloseWindow();
    game_destroy(&game);
    return 0;
}
