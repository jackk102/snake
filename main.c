/*
 * main.c - creates the window and runs the frame loop.
 *
 * Desktop: a normal "while the window is open" loop.
 * Web:     the browser calls our frame function 60 times per second
 *          (emscripten_set_main_loop_arg). The App is passed as an argument,
 *          so even the web version needs no global variables.
 */
#include <stdlib.h>
#include <time.h>

#include "app.h"
#include "raylib.h"

#if defined(PLATFORM_WEB)
#include <emscripten/emscripten.h>
#endif

/* Read the keyboard once per frame and package it as an Input. */
static Input read_input(void)
{
    Input in = { 0 };

    in.digit = -1;
    in.up    = IsKeyPressed(KEY_W) || IsKeyPressed(KEY_UP);
    in.left  = IsKeyPressed(KEY_A) || IsKeyPressed(KEY_LEFT);
    in.down  = IsKeyPressed(KEY_S) || IsKeyPressed(KEY_DOWN);
    in.right = IsKeyPressed(KEY_D) || IsKeyPressed(KEY_RIGHT);
    in.enter = IsKeyPressed(KEY_ENTER) || IsKeyPressed(KEY_KP_ENTER);
    in.back  = IsKeyPressed(KEY_ESCAPE);
    in.pause = IsKeyPressed(KEY_P);
    in.mute  = IsKeyPressed(KEY_M);
    in.quit  = IsKeyPressed(KEY_Q);
    in.help  = IsKeyPressed(KEY_H);
    in.tab   = IsKeyPressed(KEY_TAB);
    in.offset_dec = IsKeyPressed(KEY_LEFT_BRACKET);
    in.offset_inc = IsKeyPressed(KEY_RIGHT_BRACKET);
    in.click = IsMouseButtonPressed(MOUSE_BUTTON_LEFT);
    in.mouse_x = GetMouseX();
    in.mouse_y = GetMouseY();
    in.backspace = IsKeyPressed(KEY_BACKSPACE) || IsKeyPressedRepeat(KEY_BACKSPACE);

    int ch;
    while ((ch = GetCharPressed()) != 0) {      /* typed characters this frame */
        if (ch >= '0' && ch <= '9')
            in.digit = ch - '0';
    }
    return in;
}

static void run_one_frame(void *arg)
{
    App *app = arg;
    Input in = read_input();

    app_frame(app, &in, GetFrameTime());
}

int main(void)
{
    App app;

    srand((unsigned)time(NULL));
    InitWindow(SCREEN_W, SCREEN_H, "Neon Snake");
    InitAudioDevice();
    SetExitKey(KEY_NULL);               /* Escape pauses the game instead of closing it */

    if (!app_init(&app)) {
        CloseWindow();
        return 1;
    }

#if defined(PLATFORM_WEB)
    emscripten_set_main_loop_arg(run_one_frame, &app, 0, 1);
#else
    SetTargetFPS(60);
    while (!WindowShouldClose() && !app.want_quit)
        run_one_frame(&app);
#endif

    app_shutdown(&app);
    CloseAudioDevice();
    CloseWindow();
    return 0;
}
