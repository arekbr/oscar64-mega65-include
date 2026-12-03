// Prism Forge. Original VIC-IV brick breaker for native MEGA65.
#include <mega65/controls.h>
#include <mega65/dma_memory.h>
#include <mega65/raster.h>
#include <mega65/sid.h>
#include <mega65/sprites.h>
#include <mega65/standalone.h>
#include <mega65/video.h>

#pragma region(main, 0x2080, 0x9000, , , {code, data, bss, heap, stack})

#define SCREEN_ADDRESS 0x9000
#define POINTER_ADDRESS 0xa000
#define ART_ADDRESS 0x12000UL
#define SPRITE_ADDRESS 0x15400UL
#define GLYPH_BASE ((word)(ART_ADDRESS / 64))
#define HUD_FONT 12
#define TITLE_FONT 48
#define BRICK_TILES 84
#define FIELD_LEFT 16
#define FIELD_RIGHT 239
#define PADDLE_Y 172
#define PADDLE_WIDTH 32
#define BRICK_X 32
#define BRICK_Y 48
#define BRICK_COLUMNS 8
#define BRICK_ROWS 6
#define FP 16
#define SERVE 1
#define PLAY 2
#define CLEARED 3
#define LOST 4

static const byte tiles[] = {
    #embed "forge-tiles.bin"
};
static const byte sprites[] = {
    #embed "forge-sprites.bin"
};
static const byte rgb[] = {
    #embed "forge-colors.bin"
};
static const struct M65TextLayout layout = {
    SCREEN_ADDRESS, 0, 160, 80, 25, M65_TEXT_CHR16 | M65_TEXT_FCLRHI
};

static volatile byte game_state, paddle_x, lives, stage;
static volatile word score;
static volatile byte remaining;
static byte bricks[BRICK_ROWS][BRICK_COLUMNS];
static int ball_x, ball_y, speed_x, speed_y;
static byte last_fire, music_clock, music_step, sfx_ticks;
static bool muted;
static int spark_x[4], spark_y[4];
static byte spark_ticks;
static const signed char spark_dx[] = {-3, -1, 1, 3};
static const signed char spark_dy[] = {-1, -3, -2, 1};

static const word melody[] = {
    0x11a3, 0x0000, 0x14f9, 0x1796, 0x0000, 0x1a78, 0x1796, 0x14f9,
    0x0fb7, 0x0000, 0x11a3, 0x14f9, 0x0000, 0x1796, 0x1f6d, 0x0000
};
static const word harmony[] = {0x0bd1, 0x0d3d, 0x0a7d, 0x0fba};
static const word bass[] = {0x0469, 0x034e, 0x03ee, 0x05e8};

static void voice(volatile struct SID *chip, word note, byte waveform)
{
    chip->voices[0].ctrl = waveform;
    if (note) {
        chip->voices[0].freq = note;
        chip->voices[0].ctrl = waveform | SID_CTRL_GATE;
    }
}

static void music_tick(void)
{
    if (sfx_ticks && !--sfx_ticks)
        voice(&sid4, 0, SID_CTRL_TRI);
    if (++music_clock == 8) {
        music_clock = 0;
        voice(&sid1, melody[music_step], SID_CTRL_TRI);
        if (!(music_step & 3)) {
            voice(&sid2, harmony[music_step >> 2], SID_CTRL_RECT);
            voice(&sid3, bass[music_step >> 2], SID_CTRL_TRI);
        }
        music_step = (music_step + 1) & 15;
    } else if (music_clock == 6) {
        voice(&sid1, 0, SID_CTRL_TRI);
    }
}

static void sound(word frequency, byte duration)
{
    voice(&sid4, frequency, SID_CTRL_TRI);
    sfx_ticks = duration;
}

static void sound_init(void)
{
    sid1.voices[0].attdec = 0x14;
    sid1.voices[0].susrel = 0x35;
    sid2.voices[0].pwm = 0x0660;
    sid2.voices[0].attdec = 0x35;
    sid2.voices[0].susrel = 0x24;
    sid3.voices[0].attdec = 0x11;
    sid3.voices[0].susrel = 0x65;
    sid4.voices[0].attdec = 0x02;
    sid4.voices[0].susrel = 0x66;
    sid1.fmodevol = 10;
    sid2.fmodevol = 6;
    sid3.fmodevol = 10;
    sid4.fmodevol = 12;
}

static void toggle_music(void)
{
    muted = !muted;
    sid1.fmodevol = muted ? 0 : 10;
    sid2.fmodevol = muted ? 0 : 6;
    sid3.fmodevol = muted ? 0 : 10;
}

static void clear_color_ram(void)
{
    // $FF80000 is physical Color RAM. A 28-bit F018B destination
    // fills all 4000 CHR16 attribute bytes without enabling CRAM2K.
    static struct {
        byte format, destination, megabyte, end;
        struct DMAJobF018B job;
    } list = {
        DMA_OPT_F018B, DMA_OPT_DST_MB, 0xff, DMA_OPT_END,
        {DMA_CMD_FILL, 4000, 0, 0, 0, 8, 0, 0}
    };
    dmagic_start_enhanced((word)&list);
}

static void tile(byte x, byte y, byte index)
{
    volatile word *screen = (volatile word *)SCREEN_ADDRESS;
    word offset = (word)y * 80 + (word)x * 2;
    word glyph = GLYPH_BASE + (word)index * 2;
    screen[offset] = glyph;
    screen[offset + 1] = glyph + 1;
}

static void draw_text(byte x, byte y, const char *text, byte font)
{
    while (*text) {
        char ch = *text++;
        byte glyph = 0;
        if (ch >= '0' && ch <= '9')
            glyph = font + ch - '0';
        if (ch >= 'A' && ch <= 'Z')
            glyph = font + 10 + ch - 'A';
        tile(x++, y, glyph);
    }
}

static void draw_number(byte right, byte y, word value, byte width)
{
    do {
        tile(right--, y, HUD_FONT + (byte)(value % 10));
        value /= 10;
    } while (--width);
}

static void hud(void)
{
    draw_number(37, 6, score, 5);
    draw_number(37, 10, lives, 2);
    draw_number(37, 14, stage, 2);
    draw_number(37, 18, remaining, 2);
}

static void banner(const char *text)
{
    for (byte x = 5; x < 27; ++x)
        tile(x, 15, 0);
    draw_text(5, 15, text, TITLE_FONT);
}

static void background(void)
{
    for (byte y = 0; y < 25; ++y) {
        for (byte x = 0; x < 40; ++x) {
            byte index = (x * 11 + y * 17 + (x ^ y)) & 7;
            if (y == 4 || y == 22)
                index = 9;
            else if (x == 1 || x == 30)
                index = 8;
            else if (x >= 31)
                index = 0;
            tile(x, y, index);
        }
    }
    draw_text(2, 1, "PRISM FORGE", TITLE_FONT);
    draw_text(24, 2, "VIC IV", HUD_FONT);
    draw_text(31, 5, "SCORE", TITLE_FONT);
    draw_text(31, 9, "LIVES", TITLE_FONT);
    draw_text(31, 13, "WAVE", TITLE_FONT);
    draw_text(31, 17, "BRICKS", TITLE_FONT);
    draw_text(2, 23, "JOYSTICK 2   FIRE TO SERVE", HUD_FONT);
    draw_text(31, 23, "M MUSIC", HUD_FONT);
}

static void brick_draw(byte column, byte row, byte color)
{
    byte start = 4 + column * 3;
    for (byte part = 0; part < 3; ++part) {
        byte index = color < BRICK_ROWS ? BRICK_TILES + color * 3 + part : 0;
        tile(start + part, 6 + row, index);
    }
}

static void new_rack(void)
{
    remaining = 0;
    for (byte row = 0; row < BRICK_ROWS; ++row) {
        for (byte column = 0; column < BRICK_COLUMNS; ++column) {
            byte color = (row + stage - 1) % BRICK_ROWS;
            if (stage > 1 && ((row * 3 + column + stage) & 7) == 0)
                color = 0xff;
            bricks[row][column] = color;
            if (color < BRICK_ROWS)
                ++remaining;
            brick_draw(column, row, color);
        }
    }
}

static void attach_ball(void)
{
    ball_x = (paddle_x + PADDLE_WIDTH / 2) * FP;
    ball_y = (PADDLE_Y - 6) * FP;
}

static void setup_round(void)
{
    game_state = SERVE;
    paddle_x = 112;
    m65_sprite_show(2, true);
    attach_ball();
    banner("FIRE TO LAUNCH");
    hud();
}

static void new_game(void)
{
    score = 0;
    lives = 3;
    stage = 1;
    new_rack();
    setup_round();
}

static void place_sprites(void)
{
    // Sprites use logical H320 positions over the H640 text layer.
    m65_sprite_move(0, paddle_x + 24, PADDLE_Y + 50);
    m65_sprite_move(1, paddle_x + 40, PADDLE_Y + 50);
    m65_sprite_move(2, (ball_x >> 4) + 20, (ball_y >> 4) + 46);
}

static void spark_burst(void)
{
    for (byte i = 0; i < 4; ++i) {
        spark_x[i] = ball_x >> 4;
        spark_y[i] = ball_y >> 4;
    }
    spark_ticks = 12;
    vic4.spr_enable |= 0x78;
}

static void sparks_tick(void)
{
    if (!spark_ticks)
        return;

    if (!--spark_ticks) {
        vic4.spr_enable &= (byte)~0x78;
        return;
    }
    for (byte i = 0; i < 4; ++i) {
        spark_x[i] += spark_dx[i];
        spark_y[i] += spark_dy[i];
        m65_sprite_move(3 + i, spark_x[i] + 20, spark_y[i] + 46);
    }
}

static void graphics(void)
{
    m65_take_machine();
    vic4.ctrl1 = 0x0b;
    vic4.ctrl2 = 0x08;
    vic4.rascmp_hi &= ~VIC4_RASCMP_HI_CHARY16;
    vic4.ctrl_c |= VIC4_CTRLC_VFAST;
    vic4.ctrl_a |= VIC3_CTRLA_PAL;
    video_text_set(&layout);
    video_palette_select(0, 0, 1, 0);
    for (byte i = 0; i < 88; ++i)
        video_palette_rgb(16 + i, rgb[(word)i * 3], rgb[(word)i * 3 + 1], rgb[(word)i * 3 + 2]);
    video_palette_select(1, 0, 1, 0);
    // A native 16-color sprite indexes its own 16-entry palette slice.
    for (byte spr = 0; spr < 7; ++spr) {
        for (byte i = 0; i < 16; ++i)
            video_palette_rgb(spr * 16 + i, rgb[264 + i * 3], rgb[265 + i * 3], rgb[266 + i * 3]);
    }
    video_palette_select(0, 0, 1, 0);
    video_palette_rgb(0, 6, 9, 23);
    vic4.color_back = 0;
    vic4.color_border = 0;
    clear_color_ram();
    dma_memory_copy(ART_ADDRESS, (word)tiles, sizeof(tiles));
    dma_memory_copy(SPRITE_ADDRESS, (word)sprites, sizeof(sprites));
    m65_sprite_standard();
    video_sprite_table16_set(POINTER_ADDRESS);
    for (byte i = 0; i < 3; ++i)
        video_sprite_pointer_write((volatile byte *)POINTER_ADDRESS, i, SPRITE_ADDRESS + i * 64);
    for (byte i = 3; i < 7; ++i)
        video_sprite_pointer_write((volatile byte *)POINTER_ADDRESS, i, SPRITE_ADDRESS + 192);
    for (byte i = 0; i < 7; ++i)
        vic4.spr_color[i] = 0;
    vic4.spr16_en = 0x7f;
    vic4.spr_x64_en = 0x7f;
    vic4.spr_hgt_en = 0x7f;
    vic4.spr_hgt = 8;
    vic4.spr_enable = 7;
    background();
    place_sprites();
    vic4.ctrl1 = 0x1b;
}

static void bounce_brick(int prior_x, int prior_y)
{
    int x = ball_x >> 4;
    int y = ball_y >> 4;
    // Test the leading point in Y. At <= 3 pixels per frame it cannot
    // jump over an 8-pixel row; the previous point determines the face.
    y += speed_y < 0 ? -3 : 3;
    if (x < BRICK_X || x >= BRICK_X + BRICK_COLUMNS * 24 ||
        y < BRICK_Y || y >= BRICK_Y + BRICK_ROWS * 8)
        return;

    byte column = (x - BRICK_X) / 24;
    byte row = (y - BRICK_Y) >> 3;
    if (bricks[row][column] >= BRICK_ROWS)
        return;

    bricks[row][column] = 0xff;
    brick_draw(column, row, 0xff);
    score += 10;
    --remaining;
    hud();
    sound(0x2700 + (word)row * 0x260, 8);
    spark_burst();

    int old_y = (prior_y >> 4) + (speed_y < 0 ? -3 : 3);
    int top = BRICK_Y + row * 8;
    if (old_y < top || old_y >= top + 8) {
        speed_y = -speed_y;
        ball_y = prior_y;
    } else {
        speed_x = -speed_x;
        ball_x = prior_x;
    }
    if (!remaining) {
        game_state = CLEARED;
        banner("WAVE CLEAR   FIRE");
        m65_sprite_show(2, false);
    }
}

static void advance_ball(void)
{
    int before_x = ball_x;
    int before_y = ball_y;
    ball_x += speed_x;
    ball_y += speed_y;
    if (ball_x <= (FIELD_LEFT + 4) * FP) {
        ball_x = (FIELD_LEFT + 4) * FP;
        speed_x = -speed_x;
    }
    if (ball_x >= (FIELD_RIGHT - 4) * FP) {
        ball_x = (FIELD_RIGHT - 4) * FP;
        speed_x = -speed_x;
    }
    if (ball_y <= 43 * FP) {
        ball_y = 43 * FP;
        speed_y = -speed_y;
        sound(0x0c00, 3);
    }
    bounce_brick(before_x, before_y);
    if (game_state != PLAY)
        return;

    if (speed_y > 0 && before_y < (PADDLE_Y - 4) * FP && ball_y >= (PADDLE_Y - 4) * FP) {
        int impact = (ball_x >> 4) - paddle_x;
        if (impact >= -2 && impact <= PADDLE_WIDTH + 1) {
            speed_x = (impact - PADDLE_WIDTH / 2) * 2;
            if (speed_x > -4 && speed_x < 4)
                speed_x = speed_x < 0 ? -4 : 4;
            speed_y = -speed_y;
            ball_y = (PADDLE_Y - 4) * FP;
            sound(0x1700, 5);
        }
    }
    if (ball_y >= 176 * FP) {
        sound(0x0600, 20);
        if (--lives) {
            setup_round();
        } else {
            game_state = LOST;
            banner("GAME OVER   FIRE");
            hud();
            m65_sprite_show(2, false);
        }
    }
}

static void input(void)
{
    byte joy = controls_joystick2();
    byte key = controls_key_read();
    byte fire = joy & CIA_JOY_FIRE;
    if (key == 'm' || key == 'M')
        toggle_music();
    if (game_state == PLAY || game_state == SERVE) {
        if ((joy & CIA_JOY_LEFT) && paddle_x > FIELD_LEFT + 3)
            paddle_x -= 3;
        if ((joy & CIA_JOY_RIGHT) && paddle_x < FIELD_RIGHT - PADDLE_WIDTH - 3)
            paddle_x += 3;
    }
    if ((fire && !last_fire) || key == ' ') {
        if (game_state == SERVE) {
            game_state = PLAY;
            speed_x = 6;
            speed_y = stage < 7 ? -35 - stage * 2 : -48;
            banner("");
            sound(0x1a00, 6);
        } else if (game_state == CLEARED) {
            if (stage < 99)
                ++stage;
            new_rack();
            setup_round();
        } else if (game_state == LOST) {
            new_game();
        }
    }
    last_fire = fire;
}

int main(void)
{
    graphics();
    cia1.ddra &= (byte)~0x1f;
    m65_input.ctrl = (m65_input.ctrl | INPUT_CTRL_PS2JOY) & ~INPUT_CTRL_JOYSWAP;
    sound_init();
    new_game();
    for (;;) {
        m65_raster_wait_frame();
        music_tick();
        input();
        if (game_state == PLAY)
            advance_ball();
        else if (game_state == SERVE)
            attach_ball();
        sparks_tick();
        place_sprites();
    }
}
