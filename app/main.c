// Runs the game on Linux, macOS, Android, iOS and 32-bit Windows.
//
// The game is the Blood code in ../src, built as WebAssembly and turned into C by wasm2c (engine.c).
// This file gives it a window, sound, input and files through SDL, as web/doom.js does in a browser.
#define SDL_MAIN_USE_CALLBACKS 1
#include <SDL3/SDL.h>
#include <SDL3/SDL_main.h>
#include "engine.h"

#if defined(SDL_PLATFORM_ANDROID) || defined(SDL_PLATFORM_IOS)
#define MOBILE 1
#else
#define MOBILE 0
#endif

enum { QUIT = 1, MOUSE = 2, MENU = 4, PLAYING = 8, TYPING = 16, ASKING = 32 };
enum { W = 320, H = 200, SCREENBYTES = W * H * 4, CHUNK = 630, RATE = 44100, TICRATE = 35 };
enum { K_RIGHT = 0xae, K_LEFT = 0xac, K_UP = 0xad, K_DOWN = 0xaf, K_ESC = 27, K_ENTER = 13, K_TAB = 9, K_BACK = 127,
       K_PAUSE = 255, K_SHIFT = 0xb6, K_CTRL = 0x9d, K_ALT = 0xb8, K_F1 = 0xbb, K_F11 = 0xd7 };

static SDL_Window *window;
static SDL_Renderer *renderer;
static SDL_Texture *picture;
static SDL_AudioStream *audio;
static char *home;                 // saved games and settings
static char problem[400];          // why there is no game yet
static Uint32 picked;              // event: the player chose a file

static w2c_doom vm;
static u64 game;                   // 0 until a WAD is loaded
static u32 screen_at, sound_at, state;
static Uint64 begun;
static Sint64 done;
static float mouse_dx;
static int wheel, buttons;

// The game's own memory. It can move whenever the game runs, so never keep these pointers.
static Uint8 *mem(u32 at) { return vm.w2c_memory.data + at; }

void doom_trap(wasm_rt_trap_t code) {
    SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR, "Doom", "The game stopped because of an error. Your saved games are safe.", window);
    SDL_Log("trap: %s", wasm_rt_strerror(code));
    exit(1);
}

static u32 lend(const void *data, size_t n) {
    u32 at = w2c_doom_blood_alloc(&vm, n ? (u32)n : 1, 16);
    if (!at) doom_trap(WASM_RT_TRAP_OOB);
    if (n) SDL_memcpy(mem(at), data, n);
    return at;
}
static void give_back(u32 at, size_t n) { w2c_doom_blood_free(&vm, at, n ? (u32)n : 1); }

// Files.

static char *in_folder(const char *folder, const char *name) {
    char *p = NULL;
    SDL_asprintf(&p, "%s%s", folder, name);
    return p;
}
/// Write a file beside the old one first, so that a crash can't leave half a file.
static bool save_file(const char *name, const void *data, size_t n) {
    char *path = in_folder(home, name), *temp = in_folder(home, "writing.tmp");
    bool ok = SDL_SaveFile(temp, data, n) && SDL_RenamePath(temp, path);
    SDL_free(path);
    SDL_free(temp);
    return ok;
}
static void *load_file(const char *name, size_t *n) {
    char *path = in_folder(home, name);
    void *data = SDL_LoadFile(path, n);
    SDL_free(path);
    return data;
}
static void keep_settings(void) {
    static char last[1024];
    if (!game) return;
    u32 at = lend(NULL, 0), n = w2c_doom_doom_get_settings(&vm, game, at, 0);
    give_back(at, 0);
    if (n >= sizeof last) return;
    at = w2c_doom_blood_alloc(&vm, n + 1, 16);
    if (!at) return;
    w2c_doom_doom_get_settings(&vm, game, at, n);
    if (SDL_strlen(last) != n || SDL_memcmp(last, mem(at), n)) {
        SDL_memcpy(last, mem(at), n);
        last[n] = 0;
        save_file("settings.json", last, n);
    }
    w2c_doom_blood_free(&vm, at, n + 1);
}
static void keep_saves(void) {
    u32 changed = w2c_doom_doom_changed_saves(&vm, game);
    for (int i = 0; i < 6; i++) {
        if (!(changed & (1u << i))) continue;
        u32 at = lend(NULL, 0), n = w2c_doom_doom_get_save(&vm, game, i, at, 0);
        give_back(at, 0);
        at = w2c_doom_blood_alloc(&vm, n, 16);
        if (!at) continue;
        w2c_doom_doom_get_save(&vm, game, i, at, n);
        char name[32];
        SDL_snprintf(name, sizeof name, "doomsav%d.dsg", i);
        if (!save_file(name, mem(at), n))
            SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_WARNING, "Doom", "The saved game could not be written. It will be lost when you quit.", window);
        w2c_doom_blood_free(&vm, at, n);
    }
}

/// Start the game with a WAD that is in memory.
static bool start_game(const void *wad, size_t n) {
    size_t sn = 0;
    void *settings = load_file("settings.json", &sn);
    u32 w = lend(wad, n), s = lend(settings, sn);
    u64 h = w2c_doom_doom_start(&vm, w, (u32)n, s, (u32)sn);
    give_back(w, n);
    give_back(s, sn);
    SDL_free(settings);
    if (!h) return false;
    game = h;
    screen_at = w2c_doom_blood_alloc(&vm, SCREENBYTES, 16);
    sound_at = w2c_doom_blood_alloc(&vm, CHUNK * 4, 16);
    if (!screen_at || !sound_at) doom_trap(WASM_RT_TRAP_OOB);
    return true;
}
static void load_saves(void) {
    for (int i = 0; i < 6; i++) {
        char name[32];
        size_t n = 0;
        SDL_snprintf(name, sizeof name, "doomsav%d.dsg", i);
        void *data = load_file(name, &n);
        if (!data) continue;
        u32 at = lend(data, n);
        w2c_doom_doom_put_save(&vm, game, i, at, (u32)n);
        give_back(at, n);
        SDL_free(data);
    }
}

/// Load a WAD. `keep` remembers it for next time, with a copy of its own on phones.
static bool open_wad(const char *path, bool keep) {
    size_t n = 0;
    void *data = SDL_LoadFile(path, &n);
    if (!data) {
        SDL_snprintf(problem, sizeof problem, "Can't read that file.");
        return false;
    }
    bool ok = n > 12 && n < 200u * 1024 * 1024 && (!SDL_memcmp(data, "IWAD", 4) || !SDL_memcmp(data, "PWAD", 4)) && start_game(data, n);
    if (!ok) SDL_snprintf(problem, sizeof problem, "That file isn't a complete Doom WAD.");
    if (ok) {
        if (keep && MOBILE) save_file("chosen.wad", data, n);
        else if (keep) save_file("wadpath.txt", path, SDL_strlen(path));
        load_saves();
        SDL_ClearAudioStream(audio);
        begun = SDL_GetTicksNS();
        done = 0;
        problem[0] = 0;
    }
    SDL_free(data);
    return ok;
}

static bool try_folder(const char *folder) {
    static const char *names[] = {"chosen.wad", "doom2.wad", "doom.wad", "doomu.wad", "plutonia.wad", "tnt.wad", "doom1.wad", "doom2f.wad", "freedoom2.wad", "freedoom1.wad", "freedm.wad"};
    int count = 0;
    char **files = folder ? SDL_GlobDirectory(folder, "*.wad", SDL_GLOB_CASEINSENSITIVE, &count) : NULL;
    bool ok = false;
    for (size_t k = 0; k < SDL_arraysize(names) && !ok; k++)
        for (int i = 0; i < count && !ok; i++)
            if (!SDL_strcasecmp(files[i], names[k])) {
                char *path = in_folder(folder, files[i]);
                ok = open_wad(path, false);
                SDL_free(path);
            }
    SDL_free(files);
    return ok;
}
static bool find_wad(void) {
#ifdef SDL_PLATFORM_IOS
    if (try_folder(SDL_GetUserFolder(SDL_FOLDER_DOCUMENTS))) return true;
#endif
    if (!MOBILE) {
        const char *base = SDL_GetBasePath();
        if (try_folder(base)) return true;
#ifdef SDL_PLATFORM_MACOS
        // The program is inside Doom.app; look in the folder that Doom.app is in.
        char *beside = base ? SDL_strdup(base) : NULL, *app = beside ? SDL_strstr(beside, ".app/") : NULL;
        if (app) {
            *app = 0;
            char *slash = SDL_strrchr(beside, '/');
            if (slash) slash[1] = 0;
        }
        bool ok = app && try_folder(beside);
        SDL_free(beside);
        if (ok) return true;
#endif
    }
    if (try_folder(home)) return true;
    size_t n = 0;
    char *path = load_file("wadpath.txt", &n);
    bool ok = path && n && SDL_GetPathInfo(path, NULL) && open_wad(path, false);
    SDL_free(path);
    if (!ok) problem[0] = 0;
    return ok;
}
static void SDLCALL file_chosen(void *user, const char *const *files, int filter) {
    (void)user, (void)filter;
    SDL_Event e;
    SDL_zero(e);
    e.type = picked;
    e.user.code = files ? 0 : 1;
    if (files && !files[0]) return;
    e.user.data1 = files ? SDL_strdup(files[0]) : NULL;
    SDL_PushEvent(&e);
}
static void ask_for_wad(void) {
#ifdef SDL_PLATFORM_IOS
    if (!find_wad()) SDL_snprintf(problem, sizeof problem, "There is no Doom WAD in the Doom folder yet.");
#else
    static const SDL_DialogFileFilter filters[] = {{"Doom WAD files", "wad;WAD"}, {"All files", "*"}};
    // Android doesn't know the type of WAD files, so a filter there would hide them.
    SDL_ShowOpenFileDialog(file_chosen, NULL, window, MOBILE ? NULL : filters, MOBILE ? 0 : 2, NULL, false);
#endif
}

// Keys.

static void key(int k, bool down) { if (game && k) w2c_doom_doom_key(&vm, game, (u32)k, down); }
static void tap(int k) { key(k, true); key(k, false); }

static int key_code(const SDL_KeyboardEvent *e) {
    SDL_Keycode c = e->key;
    SDL_Scancode s = e->scancode;
    if (c >= 'a' && c <= 'z') return (int)c;
    if (s >= SDL_SCANCODE_F1 && s <= SDL_SCANCODE_F10) return K_F1 + (int)(s - SDL_SCANCODE_F1);
    if (s >= SDL_SCANCODE_1 && s <= SDL_SCANCODE_9) return '1' + (int)(s - SDL_SCANCODE_1);
    if (s >= SDL_SCANCODE_KP_1 && s <= SDL_SCANCODE_KP_9) return '1' + (int)(s - SDL_SCANCODE_KP_1);
    switch (s) {
        case SDL_SCANCODE_0: case SDL_SCANCODE_KP_0: return '0';
        case SDL_SCANCODE_F11: return K_F11;
        case SDL_SCANCODE_RIGHT: return K_RIGHT;
        case SDL_SCANCODE_LEFT: return K_LEFT;
        case SDL_SCANCODE_UP: return K_UP;
        case SDL_SCANCODE_DOWN: return K_DOWN;
        case SDL_SCANCODE_ESCAPE: case SDL_SCANCODE_AC_BACK: return K_ESC;
        case SDL_SCANCODE_RETURN: case SDL_SCANCODE_KP_ENTER: return K_ENTER;
        case SDL_SCANCODE_TAB: return K_TAB;
        case SDL_SCANCODE_BACKSPACE: return K_BACK;
        case SDL_SCANCODE_PAUSE: return K_PAUSE;
        case SDL_SCANCODE_SPACE: return ' ';
        case SDL_SCANCODE_LSHIFT: case SDL_SCANCODE_RSHIFT: return K_SHIFT;
        case SDL_SCANCODE_LCTRL: case SDL_SCANCODE_RCTRL: return K_CTRL;
        case SDL_SCANCODE_LALT: case SDL_SCANCODE_RALT: return K_ALT;
        case SDL_SCANCODE_MINUS: case SDL_SCANCODE_KP_MINUS: return '-';
        case SDL_SCANCODE_EQUALS: case SDL_SCANCODE_KP_PLUS: return '=';
        case SDL_SCANCODE_COMMA: return ',';
        case SDL_SCANCODE_PERIOD: return '.';
        case SDL_SCANCODE_SLASH: return '/';
        case SDL_SCANCODE_SEMICOLON: return ';';
        case SDL_SCANCODE_APOSTROPHE: return '\'';
        default: break;
    }
    // On a keyboard without Latin letters, go by the key's position.
    if (s >= SDL_SCANCODE_A && s <= SDL_SCANCODE_Z) return 'a' + (int)(s - SDL_SCANCODE_A);
    return 0;
}
static int held[SDL_SCANCODE_COUNT];

// Touch: a stick under the left thumb, turning under the right thumb, and buttons.

typedef struct { const char *label; float x, y, r; int k; } Button;
typedef struct { SDL_FingerID id; int role; float x, y, sx, sy; } Finger;
enum { FREE, STICK, LOOK, BUTTON };  // a role of BUTTON + n presses button n
enum { B_FIRE, B_USE, B_NEXT, B_MAP, B_MENU, B_UP, B_DOWN, B_LEFT, B_RIGHT, B_OK, B_BACK, B_COUNT };
static Finger fingers[10];
static Button pads[B_COUNT];
static bool touching;              // touch was used last, so show its controls
static int stick_keys[5];
static int lift[32], lifts;        // keys to release after the next tic, so that short taps count
static float view_w, view_h;

static bool pad_shown(int b) {
    if (!game) return false;
    return (state & MENU) ? b >= B_UP : b <= B_MENU;
}
static void place_pads(void) {
    int w, h;
    SDL_Rect a;
    SDL_GetRenderOutputSize(renderer, &w, &h);
    view_w = (float)w, view_h = (float)h;
    if (!SDL_GetRenderSafeArea(renderer, &a)) a = (SDL_Rect){0, 0, w, h};
    float u = SDL_min(view_w, view_h) / 10, l = (float)a.x + u * .4f, r = (float)(a.x + a.w) - u * .4f, t = (float)a.y + u * .3f, b = (float)(a.y + a.h) - u * .4f;
    pads[B_FIRE] = (Button){"FIRE", r - u * 1.4f, b - u * 3.0f, u * 1.35f, K_CTRL};
    pads[B_USE] = (Button){"USE", r - u * 3.9f, b - u * 1.1f, u * .95f, ' '};
    pads[B_NEXT] = (Button){"GUN", r - u * 1.0f, b - u * 5.8f, u * .85f, 0};
    pads[B_MAP] = (Button){"MAP", r - u * .8f, t + u * .7f, u * .7f, K_TAB};
    pads[B_MENU] = (Button){"MENU", l + u * .8f, t + u * .7f, u * .7f, K_ESC};
    pads[B_UP] = (Button){"UP", l + u * 2.2f, b - u * 3.6f, u * .95f, K_UP};
    pads[B_DOWN] = (Button){"DOWN", l + u * 2.2f, b - u * 1.0f, u * .95f, K_DOWN};
    pads[B_LEFT] = (Button){"LESS", l + u * .9f, b - u * 2.3f, u * .85f, K_LEFT};
    pads[B_RIGHT] = (Button){"MORE", l + u * 3.5f, b - u * 2.3f, u * .85f, K_RIGHT};
    pads[B_OK] = (Button){"OK", r - u * 1.4f, b - u * 2.9f, u * 1.3f, K_ENTER};
    pads[B_BACK] = (Button){"BACK", r - u * 3.8f, b - u * 1.1f, u * .95f, K_ESC};
}
static void lift_later(int k) { if (k && lifts < (int)SDL_arraysize(lift)) lift[lifts++] = k; }
static void set_stick(const Finger *f) {
    float reach = SDL_min(view_w, view_h) / 6, x = f ? (f->x - f->sx) / reach : 0, y = f ? (f->y - f->sy) / reach : 0;
    static const int keys[5] = {'w', 's', 'a', 'd', K_SHIFT};
    bool want[5] = {y < -.3f, y > .3f, x < -.35f, x > .35f, x * x + y * y > .8f};
    for (int i = 0; i < 5; i++) if (want[i] != stick_keys[i]) key(keys[i], stick_keys[i] = want[i]);
}
/// Give a saved game a name, because there is no keyboard to type one.
static void name_save(void) {
    static const char *months[] = {"jan", "feb", "mar", "apr", "may", "jun", "jul", "aug", "sep", "oct", "nov", "dec"};
    SDL_Time now = 0;
    SDL_DateTime t;
    char name[32] = "game";
    if (SDL_GetCurrentTime(&now) && SDL_TimeToDateTime(now, &t, true) && t.month >= 1 && t.month <= 12)
        SDL_snprintf(name, sizeof name, "%s %d %02d.%02d", months[t.month - 1], t.day, t.hour, t.minute);
    for (int i = 0; i < 24; i++) tap(K_BACK);
    for (char *c = name; *c; c++) tap(*c);
}
static void finger_down(SDL_FingerID id, float x, float y) {
    Finger *f = NULL;
    for (size_t i = 0; i < SDL_arraysize(fingers) && !f; i++) if (fingers[i].role == FREE) f = &fingers[i];
    if (!f) return;
    if (!game) { ask_for_wad(); return; }
    *f = (Finger){id, LOOK, x, y, x, y};
    for (int b = 0; b < B_COUNT; b++) {
        float dx = x - pads[b].x, dy = y - pads[b].y, r = pads[b].r * 1.2f;
        if (!pad_shown(b) || dx * dx + dy * dy > r * r) continue;
        f->role = BUTTON + b;
        if (b == B_NEXT) wheel = 1;
        else if ((state & ASKING) && (b == B_OK || b == B_BACK)) { tap(b == B_OK ? 'y' : 'n'); }
        else key(pads[b].k, true);
        return;
    }
    if (x < view_w * .45f && !(state & MENU)) f->role = STICK;
}
static void finger_move(SDL_FingerID id, float x, float y) {
    for (size_t i = 0; i < SDL_arraysize(fingers); i++) {
        Finger *f = &fingers[i];
        if (f->role == FREE || f->id != id) continue;
        // A thumb on the fire button can turn too.
        if (f->role == LOOK || f->role == BUTTON + B_FIRE) mouse_dx += (x - f->x) / SDL_max(view_w, view_h) * 6500;
        f->x = x, f->y = y;
        if (f->role == STICK) set_stick(f);
    }
}
static void finger_up(SDL_FingerID id) {
    for (size_t i = 0; i < SDL_arraysize(fingers); i++) {
        Finger *f = &fingers[i];
        if (f->role == FREE || f->id != id) continue;
        if (f->role == STICK) set_stick(NULL);
        if (f->role >= BUTTON) lift_later(pads[f->role - BUTTON].k);
        f->role = FREE;
    }
}
static void release_all(void) {
    SDL_zeroa(held);
    SDL_zeroa(fingers);
    SDL_zeroa(stick_keys);
    buttons = lifts = 0;
    if (game) w2c_doom_doom_release(&vm, game);
}

// Drawing.

static void text(const char *s, float x, float y, float scale) {
    SDL_SetRenderScale(renderer, scale, scale);
    SDL_RenderDebugText(renderer, x / scale - (float)SDL_strlen(s) * 4, y / scale - 4, s);
    SDL_SetRenderScale(renderer, 1, 1);
}
static void disc(float x, float y, float r, SDL_FColor c) {
    enum { N = 32 };
    SDL_Vertex v[N + 1];
    int ix[N * 3];
    SDL_zeroa(v);
    v[N].position = (SDL_FPoint){x, y}, v[N].color = c;
    for (int i = 0; i < N; i++) {
        float a = (float)i * 2 * SDL_PI_F / N;
        v[i].position = (SDL_FPoint){x + r * SDL_cosf(a), y + r * SDL_sinf(a)}, v[i].color = c;
        ix[i * 3] = N, ix[i * 3 + 1] = i, ix[i * 3 + 2] = (i + 1) % N;
    }
    SDL_RenderGeometry(renderer, NULL, v, N + 1, ix, N * 3);
}
static void draw_pads(void) {
    for (int b = 0; b < B_COUNT; b++) {
        if (!pad_shown(b)) continue;
        bool down = false;
        for (size_t i = 0; i < SDL_arraysize(fingers); i++) down |= fingers[i].role == BUTTON + b;
        disc(pads[b].x, pads[b].y, pads[b].r, (SDL_FColor){down ? .8f : .1f, .1f, .08f, .45f});
        SDL_SetRenderDrawColor(renderer, 255, 255, 255, 210);
        const char *label = (state & ASKING) && b == B_OK ? "YES" : (state & ASKING) && b == B_BACK ? "NO" : pads[b].label;
        text(label, pads[b].x, pads[b].y, SDL_max(1, pads[b].r / 22));
    }
    for (size_t i = 0; i < SDL_arraysize(fingers); i++) {
        if (fingers[i].role != STICK) continue;
        float u = SDL_min(view_w, view_h) / 10;
        disc(fingers[i].sx, fingers[i].sy, u * 1.6f, (SDL_FColor){1, 1, 1, .12f});
        disc(fingers[i].x, fingers[i].y, u * .7f, (SDL_FColor){1, 1, 1, .3f});
    }
}
static void draw_welcome(void) {
#ifdef SDL_PLATFORM_IOS
    static const char *lines[] = {"Doom needs your WAD file, such as DOOM.WAD.", "", "Copy it to the Doom folder with the Files app,", "or with Finder or iTunes on a computer.", "", "Then tap here."};
#else
    static const char *lines[] = {"Doom needs your WAD file, such as DOOM.WAD.", "", MOBILE ? "Tap here to choose it." : "Click here to choose it, or drop it on this window."};
#endif
    float scale = SDL_max(1, SDL_floorf(view_w / 420)), y = view_h / 2 - (float)SDL_arraysize(lines) * 7 * scale;
    SDL_SetRenderDrawColor(renderer, 235, 225, 210, 255);
    for (size_t i = 0; i < SDL_arraysize(lines); i++, y += 14 * scale) text(lines[i], view_w / 2, y, scale);
    SDL_SetRenderDrawColor(renderer, 255, 90, 60, 255);
    text(problem, view_w / 2, y + 14 * scale, scale);
}
static void draw(void) {
    place_pads();
    SDL_SetRenderDrawColor(renderer, 0, 0, 0, 255);
    SDL_RenderClear(renderer);
    if (game) {
        w2c_doom_doom_screen(&vm, game, screen_at, SCREENBYTES);
        SDL_UpdateTexture(picture, NULL, mem(screen_at), W * 4);
        float w = SDL_min(view_w, view_h * 4 / 3), h = w * 3 / 4;
        // Held upright, leave the bottom for the thumbs.
        SDL_FRect at = {(view_w - w) / 2, touching && view_h > view_w ? view_h * .12f : (view_h - h) / 2, w, h};
        SDL_RenderTexture(renderer, picture, NULL, &at);
        if (touching) draw_pads();
    } else draw_welcome();
    SDL_RenderPresent(renderer);
}

// The main loop.

static void feed_sound(void) {
    while (audio && SDL_GetAudioStreamQueued(audio) < RATE * 4 * 6 / 100) {
        w2c_doom_doom_sound(&vm, game, sound_at, CHUNK * 4, CHUNK);
        if (!SDL_PutAudioStreamData(audio, mem(sound_at), CHUNK * 4)) return;
    }
}
SDL_AppResult SDL_AppIterate(void *app) {
    (void)app;
    if (!game) {
        // Draw it again and again, because phones drop the picture when the player looks at another app.
        draw();
        SDL_Delay(40);
        return SDL_APP_CONTINUE;
    }
    feed_sound();
    Sint64 due = (Sint64)((SDL_GetTicksNS() - begun) / 1000 * TICRATE / 1000000) - done;
    if (due <= 0) {
        SDL_Delay(1);
        return SDL_APP_CONTINUE;
    }
    done += due;
    u32 before = state;
    // After a pause, skip the lost time instead of racing through it.
    int dx = (int)mouse_dx;
    state = w2c_doom_doom_tics(&vm, game, due > 4 ? 1 : (u32)due, (u32)dx, (u32)buttons, (u32)wheel);
    mouse_dx -= (float)dx;
    wheel = 0;
    for (int i = 0; i < lifts; i++) key(lift[i], false);
    lifts = 0;
    keep_saves();
    if (state & QUIT) {
        // Let the last sound finish, as the original did.
        for (Uint64 t = SDL_GetTicks(); audio && SDL_GetTicks() - t < 1500; SDL_Delay(5)) feed_sound();
        return SDL_APP_SUCCESS;
    }
    if (touching && (state & TYPING) && !(before & TYPING)) name_save();
    if ((before & MENU) && !(state & MENU)) keep_settings();
    if ((before ^ state) & MENU) {
        // The touch controls change, so forget what the fingers held.
        for (size_t i = 0; i < SDL_arraysize(fingers); i++) if (fingers[i].role != FREE) finger_up(fingers[i].id);
    }
    bool want = (state & MOUSE) && !touching && (SDL_GetWindowFlags(window) & SDL_WINDOW_INPUT_FOCUS);
    if (want != SDL_GetWindowRelativeMouseMode(window)) SDL_SetWindowRelativeMouseMode(window, want);
    draw();
    return SDL_APP_CONTINUE;
}

SDL_AppResult SDL_AppEvent(void *app, SDL_Event *e) {
    (void)app;
    if (e->type == picked) {
        if (e->user.data1) open_wad(e->user.data1, true);
        else SDL_snprintf(problem, sizeof problem, "Can't show the file window. Put the WAD next to the program.");
        SDL_free(e->user.data1);
        return SDL_APP_CONTINUE;
    }
    switch (e->type) {
        case SDL_EVENT_QUIT: return SDL_APP_SUCCESS;
        case SDL_EVENT_WINDOW_FOCUS_LOST: release_all(); break;
        case SDL_EVENT_WILL_ENTER_BACKGROUND: release_all(); keep_settings(); break;
        case SDL_EVENT_DROP_FILE: if (!game && e->drop.data) open_wad(e->drop.data, true); break;
        case SDL_EVENT_KEY_DOWN: {
            if (!MOBILE && (e->key.mod & SDL_KMOD_ALT) && e->key.scancode == SDL_SCANCODE_RETURN) {
                if (!e->key.repeat) SDL_SetWindowFullscreen(window, !(SDL_GetWindowFlags(window) & SDL_WINDOW_FULLSCREEN));
                break;
            }
            int k = key_code(&e->key);
            if (!game) { if (!e->key.repeat && (k == K_ENTER || k == ' ')) ask_for_wad(); break; }
            if (e->key.scancode != SDL_SCANCODE_AC_BACK) touching = false;
            bool repeats = (state & MENU) && ((k >= K_LEFT && k <= K_DOWN) || k == K_BACK);
            if (!k || (e->key.repeat && !repeats) || e->key.scancode >= SDL_SCANCODE_COUNT) break;
            held[e->key.scancode] = k;
            key(k, true);
            break;
        }
        case SDL_EVENT_KEY_UP:
            if (e->key.scancode < SDL_SCANCODE_COUNT && held[e->key.scancode]) {
                key(held[e->key.scancode], false);
                held[e->key.scancode] = 0;
            }
            break;
#ifdef MOUSE_AS_FINGER  // for testing the touch controls on a computer
        case SDL_EVENT_MOUSE_BUTTON_DOWN: touching = true; finger_down(1, e->button.x, e->button.y); break;
        case SDL_EVENT_MOUSE_BUTTON_UP: finger_up(1); break;
        case SDL_EVENT_MOUSE_MOTION: finger_move(1, e->motion.x, e->motion.y); break;
#else
        case SDL_EVENT_MOUSE_BUTTON_DOWN:
            if (!game) { ask_for_wad(); break; }
            touching = false;
            if (e->button.button == SDL_BUTTON_LEFT) buttons |= 1;
            if (e->button.button == SDL_BUTTON_RIGHT) buttons |= 2;
            break;
        case SDL_EVENT_MOUSE_BUTTON_UP:
            if (e->button.button == SDL_BUTTON_LEFT) buttons &= ~1;
            if (e->button.button == SDL_BUTTON_RIGHT) buttons &= ~2;
            break;
        case SDL_EVENT_MOUSE_MOTION: if (SDL_GetWindowRelativeMouseMode(window)) mouse_dx += e->motion.xrel; break;
#endif
        case SDL_EVENT_MOUSE_WHEEL: if (e->wheel.y != 0) wheel = e->wheel.y > 0 ? 1 : -1; break;
        case SDL_EVENT_FINGER_DOWN: touching = true; finger_down(e->tfinger.fingerID, e->tfinger.x * view_w, e->tfinger.y * view_h); break;
        case SDL_EVENT_FINGER_MOTION: finger_move(e->tfinger.fingerID, e->tfinger.x * view_w, e->tfinger.y * view_h); break;
        case SDL_EVENT_FINGER_UP: case SDL_EVENT_FINGER_CANCELED: finger_up(e->tfinger.fingerID); break;
        default: break;
    }
    return SDL_APP_CONTINUE;
}

static void start_engine(void) {
    wasm_rt_init();
    wasm2c_doom_instantiate(&vm);
    w2c_doom_0x5F_wasm_call_ctors(&vm);
}

// The session of ../web/session_test.js, to check that this build plays exactly like the others.
static Uint32 hash(u32 at, u32 n) {
    Uint32 h = 2166136261u;
    for (u32 i = 0; i < n; i++) h = (h ^ mem(at)[i]) * 16777619u;
    return h;
}
static int session(const char *wad, const char *out, int tics) {
    static const int keys[16] = {27, 13, 13, 13, 0, 0, 'w', 'w', K_LEFT, K_CTRL, 'e', 'd', 'w', K_TAB, 's', K_RIGHT};
    static const int extra[6][2] = {{2000, K_F1 + 1}, {2010, 13}, {2020, 'a'}, {2030, 13}, {2300, K_F1 + 2}, {2310, 13}};
    size_t n = 0;
    void *data = SDL_LoadFile(wad, &n);
    SDL_IOStream *f = SDL_IOFromFile(out, "wb");
    home = SDL_strdup("");
    if (!data || !f || !start_game(data, n)) return 1;
    u32 pcm = w2c_doom_blood_alloc(&vm, 5040, 16);
    for (int t = 0; t < tics; t++) {
        int k = t < 900 ? 0 : t < 980 ? keys[(t - 900) / 20] : keys[4 + t / 9 % 12], part = t < 980 ? (t - 900) % 20 : t % 9;
        if (t >= 900 && k && part == 0) key(k, true);
        if (t >= 900 && k && part == 6) key(k, false);
        for (int i = 0; i < 6; i++) if (extra[i][0] == t) tap(extra[i][1]);
        u32 st = w2c_doom_doom_tics(&vm, game, 1, t > 980 ? (u32)(t % 23 - 11) : 0, 0, 0);
        w2c_doom_doom_screen(&vm, game, screen_at, SCREENBYTES);
        w2c_doom_doom_sound(&vm, game, pcm, 5040, 1260);
        Uint32 a = hash(screen_at, SCREENBYTES), b = hash(pcm, 5040);
        SDL_IOprintf(f, "%d %u %08x %08x\n", t, (unsigned)st, (unsigned)a, (unsigned)b);
    }
    u32 at = w2c_doom_blood_alloc(&vm, 4000000, 16), size = w2c_doom_doom_get_save(&vm, game, 0, at, 4000000);
    SDL_IOprintf(f, "save %u %08x\n", (unsigned)size, (unsigned)hash(at, size));
    return SDL_CloseIO(f) ? 0 : 1;
}

SDL_AppResult SDL_AppInit(void **app, int argc, char **argv) {
    (void)app;
    start_engine();
    if (argc == 5 && !SDL_strcmp(argv[1], "--session")) return session(argv[2], argv[3], SDL_atoi(argv[4])) ? SDL_APP_FAILURE : SDL_APP_SUCCESS;
    SDL_SetAppMetadata("Doom", "1.0", "org.blooddoom.doom");
    SDL_SetHint(SDL_HINT_TOUCH_MOUSE_EVENTS, "0");
    SDL_SetHint(SDL_HINT_MOUSE_TOUCH_EVENTS, "0");
    SDL_SetHint(SDL_HINT_ANDROID_TRAP_BACK_BUTTON, "1");
    SDL_SetHint(SDL_HINT_ORIENTATIONS, "LandscapeLeft LandscapeRight Portrait");
    if (!SDL_Init(SDL_INIT_VIDEO)) {
        SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR, "Doom", SDL_GetError(), NULL);
        return SDL_APP_FAILURE;
    }
    picked = SDL_RegisterEvents(1);
#ifdef SDL_PLATFORM_WINDOWS
    // Next to the program, like the 64-bit version, so the two share saved games.
    home = SDL_strdup(SDL_GetBasePath() ? SDL_GetBasePath() : "");
#else
    home = SDL_GetPrefPath(NULL, "blood-doom");
    if (!home) home = SDL_strdup("");
#endif
    SDL_WindowFlags flags = MOBILE ? SDL_WINDOW_FULLSCREEN : SDL_WINDOW_RESIZABLE;
    if (!SDL_CreateWindowAndRenderer("Doom", 960, 720, flags | SDL_WINDOW_HIGH_PIXEL_DENSITY, &window, &renderer)) {
        SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR, "Doom", SDL_GetError(), NULL);
        return SDL_APP_FAILURE;
    }
    SDL_SetRenderVSync(renderer, 1);
    SDL_SetRenderDrawBlendMode(renderer, SDL_BLENDMODE_BLEND);
    picture = SDL_CreateTexture(renderer, SDL_PIXELFORMAT_RGBA32, SDL_TEXTUREACCESS_STREAMING, W, H);
    SDL_SetTextureScaleMode(picture, SDL_SCALEMODE_NEAREST);
    touching = MOBILE;
    // Without a sound card the game still runs, silently.
    if (SDL_InitSubSystem(SDL_INIT_AUDIO)) {
        SDL_AudioSpec spec = {SDL_AUDIO_S16LE, 2, RATE};
        audio = SDL_OpenAudioDeviceStream(SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK, &spec, NULL, NULL);
        if (audio) SDL_ResumeAudioStreamDevice(audio);
    }
    place_pads();
    if (argc > 1 && argv[1][0] != '-') open_wad(argv[1], true);
    if (!game && !problem[0]) find_wad();
    return SDL_APP_CONTINUE;
}
void SDL_AppQuit(void *app, SDL_AppResult result) {
    (void)app, (void)result;
    if (window) keep_settings();
}
