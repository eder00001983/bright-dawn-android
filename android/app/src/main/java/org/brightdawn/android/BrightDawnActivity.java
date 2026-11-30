package org.brightdawn.android;

import org.libsdl.app.SDLActivity;

/**
 * Bright Dawn's activity. Everything is in SDL's: it loads libSDL3.so and
 * libmain.so (this repository's CMakeLists.txt, built for Android) and calls
 * SDL_main in it (src/app/main.cpp).
 */
public class BrightDawnActivity extends SDLActivity {
}
