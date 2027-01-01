package org.blooddoom;

/** Starts libmain.so, which holds the game; SDL does the rest. */
public class DoomActivity extends org.libsdl.app.SDLActivity {
    @Override
    protected String[] getLibraries() {
        return new String[] {"SDL3", "main"};
    }
}
