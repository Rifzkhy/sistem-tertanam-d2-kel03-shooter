/*
 * game.c -- Penembak Luar Angkasa Mini (Space Shooter)
 * Kelompok 03 - D2 | Sistem Tertanam RV32 Game Kit
 *
 * Fitur:
 *   - State machine: ST_MENU -> ST_PLAY <-> ST_PAUSE -> ST_GAMEOVER -> ST_PLAY
 *   - Kontrol: A/D atau Panah Kiri/Kanan untuk gerak, Spasi untuk tembak,
 *              P untuk jeda, Enter untuk mulai/ulang.
 *   - Maksimal 3 peluru pemain aktif bersamaan (array of struct).
 *   - 3 baris musuh dengan sprite berbeda tiap baris, gerak serentak & turun
 *     saat menyentuh tepi arena.
 *   - Bonus: musuh menembak balik acak (rand16) dan kecepatan meningkat tiap wave.
 *   - Tanpa *, /, % pada variabel; koordinat fixed-point x16 (pos >> 4).
 *   - Tanpa fb_clear() di dalam loop gambar; hapus objek di posisi lama saja.
 */
#include "hal.h"

/* ---- Konstanta Arena & Objek -------------------------------------------- */
#define ARENA_LEFT   2
#define ARENA_RIGHT  158
#define ARENA_TOP    12
#define ARENA_BOTTOM 117

#define PLAYER_W     7
#define PLAYER_H     5
#define PLAYER_Y     110
#define PLAYER_SPEED 24      /* 1.5 piksel/frame (x16). */
#define PLAYER_LIVES 3
#define FIRE_COOLDOWN 12

#define ENEMY_ROWS   3
#define ENEMY_COLS   8
#define MAX_ENEMIES  24      /* ENEMY_ROWS * ENEMY_COLS */
#define ENEMY_W      7
#define ENEMY_H      5
#define ENEMY_DROP   (6 << 4)

#define MAX_PBULLETS 3
#define MAX_EBULLETS 4
#define BULLET_W     2
#define BULLET_H     4
#define PBULLET_VY   (-36)   /* -2.25 piksel/frame (x16) */

#define MAX_WAVES    3

/* ---- Sprite 1-bit (lebar 7 piksel, bit 7 = kolom paling kiri) ----------- */
static const uint8_t spr_player[PLAYER_H] = {
    0x10, /* ...#... */
    0x38, /* ..###.. */
    0x7C, /* .#####. */
    0xFE, /* ####### */
    0xEE  /* ###.### */
};

static const uint8_t spr_enemy0[ENEMY_H] = {
    0x38, /* ..###.. */
    0x7C, /* .#####. */
    0xD6, /* ##.#.## */
    0xFE, /* ####### */
    0x54  /* .#.#.#. */
};

static const uint8_t spr_enemy1[ENEMY_H] = {
    0x44, /* .#...#. */
    0x38, /* ..###.. */
    0xFE, /* ####### */
    0xD6, /* ##.#.## */
    0x82  /* #.....# */
};

static const uint8_t spr_enemy2[ENEMY_H] = {
    0x10, /* ...#... */
    0x7C, /* .#####. */
    0xEE, /* ###.### */
    0xFE, /* ####### */
    0x28  /* ..#.#.. */
};

static const uint8_t *const enemy_sprites[ENEMY_ROWS] = {
    spr_enemy0, spr_enemy1, spr_enemy2
};

static const uint8_t enemy_colors[ENEMY_ROWS] = {
    COLOR_MAGENTA, COLOR_ORANGE, COLOR_YELLOW
};

/* ---- Struktur Data & State Machine -------------------------------------- */
typedef enum {
    ST_MENU,
    ST_PLAY,
    ST_PAUSE,
    ST_GAMEOVER
} state_t;

typedef struct {
    int x, y;           /* koordinat fixed-point x16 */
    int prev_x, prev_y; /* koordinat piksel terakhir yang digambar */
    uint8_t active;
    uint8_t need_erase;
} bullet_t;

typedef struct {
    int x, y;           /* koordinat fixed-point x16 */
    int prev_x, prev_y; /* koordinat piksel terakhir yang digambar */
    uint8_t alive;
    uint8_t row;
    uint8_t need_erase;
} enemy_t;

typedef struct {
    state_t state;
    uint8_t screen_dirty;
    uint8_t hud_dirty;
    uint8_t won;

    int px;             /* posisi X pemain (x16) */
    int prev_px;        /* posisi X pemain terakhir (piksel) */
    int p_moved;
    int fire_cd;
    int lives;
    int score;
    int wave;

    enemy_t enemies[MAX_ENEMIES];
    int enemy_alive_count;
    int enemy_dir;      /* +1 kanan, -1 kiri */
    int enemy_speed;    /* kecepatan horizontal (x16) */
    int enemy_fire_cd;

    bullet_t pbullets[MAX_PBULLETS];
    bullet_t ebullets[MAX_EBULLETS];
} game_t;

/* ---- Fungsi Bantu ------------------------------------------------------- */
static void spawn_wave(game_t *g)
{
    int idx = 0;
    int y = 16;

    for (int r = 0; r < ENEMY_ROWS; r++) {
        int x = 14;
        for (int c = 0; c < ENEMY_COLS; c++) {
            enemy_t *e = &g->enemies[idx++];
            e->x = x << 4;
            e->y = y << 4;
            e->prev_x = x;
            e->prev_y = y;
            e->alive = 1;
            e->row = (uint8_t)r;
            e->need_erase = 0;
            x += 14;
        }
        y += 10;
    }

    g->enemy_alive_count = MAX_ENEMIES;
    g->enemy_dir = 1;
    /* Wave 1: 6, Wave 2: 9, Wave 3: 12 (tanpa operator *) */
    g->enemy_speed = 3 + g->wave + (g->wave << 1);
    g->enemy_fire_cd = 45;

    for (int i = 0; i < MAX_PBULLETS; i++) {
        g->pbullets[i].active = 0;
        g->pbullets[i].need_erase = 0;
    }
    for (int i = 0; i < MAX_EBULLETS; i++) {
        g->ebullets[i].active = 0;
        g->ebullets[i].need_erase = 0;
    }
}

static void start_new_game(game_t *g)
{
    g->state = ST_PLAY;
    g->screen_dirty = 1;
    g->hud_dirty = 1;
    g->won = 0;

    g->px = ((SCREEN_W - PLAYER_W) >> 1) << 4;
    g->prev_px = g->px >> 4;
    g->p_moved = 0;
    g->fire_cd = 0;
    g->lives = PLAYER_LIVES;
    g->score = 0;
    g->wave = 1;

    spawn_wave(g);
}

static void game_init(game_t *g)
{
    g->state = ST_MENU;
    g->screen_dirty = 1;
    g->hud_dirty = 0;
    g->won = 0;
    g->lives = PLAYER_LIVES;
    g->score = 0;
    g->wave = 1;
}

static void fire_player_bullet(game_t *g)
{
    for (int i = 0; i < MAX_PBULLETS; i++) {
        if (!g->pbullets[i].active) {
            int bx = (g->px >> 4) + 3;
            int by = PLAYER_Y - BULLET_H;
            g->pbullets[i].x = bx << 4;
            g->pbullets[i].y = by << 4;
            g->pbullets[i].prev_x = bx;
            g->pbullets[i].prev_y = by;
            g->pbullets[i].active = 1;
            g->pbullets[i].need_erase = 0;
            g->fire_cd = FIRE_COOLDOWN;
            return;
        }
    }
}

static void fire_enemy_bullet(game_t *g)
{
    int slot = -1;
    for (int i = 0; i < MAX_EBULLETS; i++) {
        if (!g->ebullets[i].active) {
            slot = i;
            break;
        }
    }
    if (slot < 0) return;

    /* Pilih musuh hidup secara acak menggunakan rand16() tanpa % */
    int start = (int)(rand16() & 31);
    if (start >= MAX_ENEMIES) start -= MAX_ENEMIES;

    int chosen = -1;
    for (int i = 0; i < MAX_ENEMIES; i++) {
        int idx = start + i;
        if (idx >= MAX_ENEMIES) idx -= MAX_ENEMIES;
        if (g->enemies[idx].alive) {
            chosen = idx;
            break;
        }
    }
    if (chosen < 0) return;

    int ex = (g->enemies[chosen].x >> 4) + 3;
    int ey = (g->enemies[chosen].y >> 4) + ENEMY_H;
    g->ebullets[slot].x = ex << 4;
    g->ebullets[slot].y = ey << 4;
    g->ebullets[slot].prev_x = ex;
    g->ebullets[slot].prev_y = ey;
    g->ebullets[slot].active = 1;
    g->ebullets[slot].need_erase = 0;
}

/* ---- Input -------------------------------------------------------------- */
static void game_input(game_t *g)
{
    if (g->state == ST_MENU) {
        if (key_pressed(KEY_ENTER)) {
            start_new_game(g);
        }
        return;
    }

    if (g->state == ST_PAUSE) {
        if (key_pressed(KEY_P)) {
            g->state = ST_PLAY;
            g->screen_dirty = 1;
        }
        return;
    }

    if (g->state == ST_GAMEOVER) {
        if (key_pressed(KEY_ENTER)) {
            start_new_game(g);
        }
        return;
    }

    /* ST_PLAY */
    if (key_pressed(KEY_P)) {
        g->state = ST_PAUSE;
        g->screen_dirty = 1;
        return;
    }

    int old_px = g->px >> 4;
    if (key_down(KEY_LEFT) || key_down(KEY_A)) {
        g->px -= PLAYER_SPEED;
    }
    if (key_down(KEY_RIGHT) || key_down(KEY_D)) {
        g->px += PLAYER_SPEED;
    }

    int min_px = ARENA_LEFT << 4;
    int max_px = (ARENA_RIGHT - PLAYER_W) << 4;
    if (g->px < min_px) g->px = min_px;
    if (g->px > max_px) g->px = max_px;

    if ((g->px >> 4) != old_px) {
        g->p_moved = 1;
    }

    if (g->fire_cd > 0) g->fire_cd--;
    if (key_pressed(KEY_SPACE) || (key_down(KEY_SPACE) && g->fire_cd == 0)) {
        fire_player_bullet(g);
    }
}

/* ---- Update Logika ------------------------------------------------------ */
static void update_enemies(game_t *g)
{
    int vx = (g->enemy_dir > 0) ? g->enemy_speed : -g->enemy_speed;
    int hit_edge = 0;

    for (int i = 0; i < MAX_ENEMIES; i++) {
        enemy_t *e = &g->enemies[i];
        if (!e->alive) continue;

        int nx = (e->x + vx) >> 4;
        if (g->enemy_dir > 0 && nx + ENEMY_W >= ARENA_RIGHT) {
            hit_edge = 1;
            break;
        }
        if (g->enemy_dir < 0 && nx <= ARENA_LEFT) {
            hit_edge = 1;
            break;
        }
    }

    if (hit_edge) {
        g->enemy_dir = -g->enemy_dir;
        for (int i = 0; i < MAX_ENEMIES; i++) {
            enemy_t *e = &g->enemies[i];
            if (!e->alive) continue;
            e->y += ENEMY_DROP;
            e->need_erase = 1;
            if ((e->y >> 4) + ENEMY_H >= PLAYER_Y) {
                g->state = ST_GAMEOVER;
                g->won = 0;
                g->screen_dirty = 1;
                return;
            }
        }
    } else {
        for (int i = 0; i < MAX_ENEMIES; i++) {
            enemy_t *e = &g->enemies[i];
            if (!e->alive) continue;
            e->x += vx;
            if ((e->x >> 4) != e->prev_x) {
                e->need_erase = 1;
            }
        }
    }

    /* Musuh menembak acak */
    if (g->enemy_fire_cd > 0) {
        g->enemy_fire_cd--;
    } else {
        fire_enemy_bullet(g);
        int base_cd = 52 - (g->wave << 3);
        if (base_cd < 16) base_cd = 16;
        g->enemy_fire_cd = base_cd + (int)(rand16() & 31);
    }
}

static void update_bullets(game_t *g)
{
    /* Peluru pemain */
    for (int i = 0; i < MAX_PBULLETS; i++) {
        bullet_t *b = &g->pbullets[i];
        if (!b->active) continue;

        b->y += PBULLET_VY;
        int bx = b->x >> 4;
        int by = b->y >> 4;
        if (by != b->prev_y || bx != b->prev_x) {
            b->need_erase = 1;
        }

        if (by < ARENA_TOP) {
            b->active = 0;
            b->need_erase = 1;
            continue;
        }

        /* Cek tabrakan dengan musuh */
        for (int j = 0; j < MAX_ENEMIES; j++) {
            enemy_t *e = &g->enemies[j];
            if (!e->alive) continue;
            int ex = e->x >> 4;
            int ey = e->y >> 4;
            if (bx < ex + ENEMY_W && bx + BULLET_W > ex &&
                by < ey + ENEMY_H && by + BULLET_H > ey) {
                e->alive = 0;
                e->need_erase = 1;
                b->active = 0;
                b->need_erase = 1;
                g->enemy_alive_count--;
                g->score++;
                g->hud_dirty = 1;
                break;
            }
        }
    }

    if (g->enemy_alive_count <= 0) {
        if (g->wave < MAX_WAVES) {
            g->wave++;
            g->hud_dirty = 1;
            g->screen_dirty = 1;
            spawn_wave(g);
        } else {
            g->state = ST_GAMEOVER;
            g->won = 1;
            g->screen_dirty = 1;
        }
        return;
    }

    /* Peluru musuh */
    int e_vy = 18 + (g->wave << 2);
    int px_pix = g->px >> 4;
    for (int i = 0; i < MAX_EBULLETS; i++) {
        bullet_t *b = &g->ebullets[i];
        if (!b->active) continue;

        b->y += e_vy;
        int bx = b->x >> 4;
        int by = b->y >> 4;
        if (by != b->prev_y || bx != b->prev_x) {
            b->need_erase = 1;
        }

        if (by + BULLET_H > ARENA_BOTTOM) {
            b->active = 0;
            b->need_erase = 1;
            continue;
        }

        if (bx < px_pix + PLAYER_W && bx + BULLET_W > px_pix &&
            by < PLAYER_Y + PLAYER_H && by + BULLET_H > PLAYER_Y) {
            b->active = 0;
            b->need_erase = 1;
            g->lives--;
            g->hud_dirty = 1;
            g->p_moved = 1; /* gambar ulang pesawat setelah peluru dihapus */
            if (g->lives <= 0) {
                g->lives = 0;
                g->state = ST_GAMEOVER;
                g->won = 0;
                g->screen_dirty = 1;
                return;
            }
        }
    }
}

static void game_update(game_t *g)
{
    if (g->state != ST_PLAY) return;
    update_enemies(g);
    if (g->state != ST_PLAY) return;
    update_bullets(g);
}

/* ---- Gambar (Tanpa fb_clear() di dalam loop frame) ---------------------- */
static void draw_hud(game_t *g)
{
    fb_rect(26, 2, 24, 6, COLOR_BLACK);
    fb_number(26, 2, g->score, COLOR_YELLOW);

    fb_rect(76, 2, 16, 6, COLOR_BLACK);
    fb_number(76, 2, g->wave, COLOR_CYAN);

    fb_rect(132, 2, 24, 6, COLOR_BLACK);
    fb_number(132, 2, g->lives, COLOR_GREEN);

    g->hud_dirty = 0;
}

static void game_draw(game_t *g)
{
    if (g->state == ST_MENU) {
        if (g->screen_dirty) {
            const char *t1 = "SPACE";
            const char *t2 = "SHOOTER";
            const char *id = "KELOMPOK 03 - D2";
            const char *go = "TEKAN ENTER UNTUK MULAI";
            fb_clear(COLOR_BLACK);
            fb_text_big((SCREEN_W - fb_text_width(t1, 2)) >> 1, 10, t1, COLOR_CYAN, 2);
            fb_text_big((SCREEN_W - fb_text_width(t2, 2)) >> 1, 24, t2, COLOR_YELLOW, 2);
            fb_text((SCREEN_W - fb_text_width(id, 1)) >> 1, 42, id, COLOR_GREEN);
            fb_frame(10, 54, 140, 36, COLOR_DARKGRAY);
            fb_text(16, 59, "GERAK : A/D ATAU KIRI/KANAN", COLOR_WHITE);
            fb_text(16, 68, "TEMBAK: SPASI", COLOR_WHITE);
            fb_text(16, 77, "JEDA  : P", COLOR_WHITE);
            fb_text((SCREEN_W - fb_text_width(go, 1)) >> 1, 100, go, COLOR_ORANGE);
            g->screen_dirty = 0;
        }
        score_show(0, 0);
        led_set(0);
        return;
    }

    if (g->state == ST_PAUSE) {
        if (g->screen_dirty) {
            const char *p1 = "JEDA";
            const char *p2 = "TEKAN P UNTUK LANJUT";
            fb_rect(26, 46, 108, 28, COLOR_BLACK);
            fb_frame(26, 46, 108, 28, COLOR_YELLOW);
            fb_text_big((SCREEN_W - fb_text_width(p1, 2)) >> 1, 50, p1, COLOR_YELLOW, 2);
            fb_text((SCREEN_W - fb_text_width(p2, 1)) >> 1, 64, p2, COLOR_WHITE);
            g->screen_dirty = 0;
        }
        return;
    }

    if (g->state == ST_GAMEOVER) {
        if (g->screen_dirty) {
            const char *msg = g->won ? "MENANG!" : "KALAH!";
            uint8_t col = g->won ? COLOR_GREEN : COLOR_RED;
            const char *rst = "TEKAN ENTER UNTUK ULANG";
            fb_clear(COLOR_BLACK);
            fb_text_big((SCREEN_W - fb_text_width(msg, 2)) >> 1, 24, msg, col, 2);
            fb_text(44, 52, "SKOR AKHIR:", COLOR_WHITE);
            fb_number(94, 52, g->score, COLOR_YELLOW);
            fb_text(44, 64, "WAVE      :", COLOR_WHITE);
            fb_number(94, 64, g->wave, COLOR_CYAN);
            fb_text((SCREEN_W - fb_text_width(rst, 1)) >> 1, 90, rst, COLOR_ORANGE);
            g->screen_dirty = 0;
        }
        score_show(g->score, g->lives);
        led_set(0);
        return;
    }

    /* ST_PLAY: gambar latar sekali saja saat transisi layar */
    if (g->screen_dirty) {
        fb_clear(COLOR_BLACK);
        fb_text(4, 2, "SKOR:", COLOR_WHITE);
        fb_text(62, 2, "WV:", COLOR_WHITE);
        fb_text(104, 2, "NYAWA:", COLOR_WHITE);
        fb_frame(ARENA_LEFT - 1, ARENA_TOP - 1,
                 (ARENA_RIGHT - ARENA_LEFT) + 2,
                 (ARENA_BOTTOM - ARENA_TOP) + 2, COLOR_GRAY);
        draw_hud(g);

        /* Gambar semua musuh & pesawat awal */
        for (int i = 0; i < MAX_ENEMIES; i++) {
            enemy_t *e = &g->enemies[i];
            if (e->alive) {
                int ex = e->x >> 4;
                int ey = e->y >> 4;
                fb_sprite(ex, ey, enemy_sprites[e->row], ENEMY_W, ENEMY_H,
                          enemy_colors[e->row]);
                e->prev_x = ex;
                e->prev_y = ey;
                e->need_erase = 0;
            }
        }
        int px = g->px >> 4;
        fb_sprite(px, PLAYER_Y, spr_player, PLAYER_W, PLAYER_H, COLOR_CYAN);
        g->prev_px = px;
        g->p_moved = 0;
        g->screen_dirty = 0;
    }

    /* Hapus & gambar musuh yang berubah */
    for (int i = 0; i < MAX_ENEMIES; i++) {
        enemy_t *e = &g->enemies[i];
        if (!e->need_erase) continue;
        fb_rect(e->prev_x, e->prev_y, ENEMY_W, ENEMY_H, COLOR_BLACK);
        if (e->alive) {
            int ex = e->x >> 4;
            int ey = e->y >> 4;
            fb_sprite(ex, ey, enemy_sprites[e->row], ENEMY_W, ENEMY_H,
                      enemy_colors[e->row]);
            e->prev_x = ex;
            e->prev_y = ey;
        }
        e->need_erase = 0;
    }

    /* Hapus & gambar peluru pemain */
    for (int i = 0; i < MAX_PBULLETS; i++) {
        bullet_t *b = &g->pbullets[i];
        if (b->need_erase) {
            fb_rect(b->prev_x, b->prev_y, BULLET_W, BULLET_H, COLOR_BLACK);
            b->need_erase = 0;
        }
        if (b->active) {
            int bx = b->x >> 4;
            int by = b->y >> 4;
            fb_rect(bx, by, BULLET_W, BULLET_H, COLOR_WHITE);
            b->prev_x = bx;
            b->prev_y = by;
        }
    }

    /* Hapus & gambar peluru musuh */
    for (int i = 0; i < MAX_EBULLETS; i++) {
        bullet_t *b = &g->ebullets[i];
        if (b->need_erase) {
            fb_rect(b->prev_x, b->prev_y, BULLET_W, BULLET_H, COLOR_BLACK);
            b->need_erase = 0;
        }
        if (b->active) {
            int bx = b->x >> 4;
            int by = b->y >> 4;
            fb_rect(bx, by, BULLET_W, BULLET_H, COLOR_RED);
            b->prev_x = bx;
            b->prev_y = by;
        }
    }

    /* Hapus & gambar pesawat pemain jika berpindah */
    if (g->p_moved) {
        fb_rect(g->prev_px, PLAYER_Y, PLAYER_W, PLAYER_H, COLOR_BLACK);
        int px = g->px >> 4;
        fb_sprite(px, PLAYER_Y, spr_player, PLAYER_W, PLAYER_H, COLOR_CYAN);
        g->prev_px = px;
        g->p_moved = 0;
    }

    if (g->hud_dirty) {
        draw_hud(g);
    }

    score_show(g->score, g->lives);
    led_set((uint16_t)((1u << g->lives) - 1u));
}

int main(void)
{
    static game_t g;
    hal_init();
    game_init(&g);
    for (;;) {
        wait_vsync();
        game_input(&g);
        game_update(&g);
        game_draw(&g);
    }
}
