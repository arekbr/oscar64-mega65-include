#include <mega65/audio.h>
#include <mega65/controls.h>
#include <mega65/raster.h>
#include <mega65/scrolling.h>
#include <mega65/sprites.h>
#include <mega65/standalone.h>
#include <mega65/video.h>

#pragma region(main, 0x2080, 0x4000, , , {code, data, bss, heap, stack})
#pragma heapsize(0)
#pragma stacksize(384)

#define SCREEN ((volatile word *)0x4000)
#define COLOR ((volatile word *)0xd800)
#define POINTERS ((volatile byte *)0x5000)
#define SIGNAL_IMAGE 0x5200
#define SIGNAL_PIXELS ((volatile byte *)SIGNAL_IMAGE)
#define TILES ((volatile byte *)0x6000)
#define FIRST_TILE (0x6000 / 64)

#define COLUMNS 40
#define ROWS 25
#define LANES 4
#define GATE_COL 29
#define GATE_X 252
#define FIRST_X 64
#define GATE_RADIUS 12
#define PERFECT_RADIUS 4

#define WAITING 0
#define APPROACHING 1
#define RECEIVED 2
#define LOST 3
#define ROUND_READY 1
#define ROUND_ACTIVE 2
#define ROUND_OVER 3

enum Tile {
    TILE_LANE, TILE_GATE, TILE_SELECTED, TILE_WALL, TILE_DIVIDER
};

struct Lane {
    word x;
    byte state;
    byte tone_frames;
};

static const byte lane_row[LANES] = {7, 10, 13, 16};
static const byte launch_delay[LANES] = {0, 40, 80, 120};
static const byte beacon_rgb[LANES][3] = {
    {114, 250, 218}, {255, 195, 95}, {153, 170, 255}, {247, 140, 216}
};
static const word beacon_note[LANES] = {4459, 5618, 6681, 8918};

static struct Lane lanes[LANES];
static volatile byte game_state, selected, received, lost;
static volatile word score;
static byte round;
static word elapsed;

static void cell(byte x, byte y, word tile, byte ink)
{
    word offset = (word)y * COLUMNS + x;
    SCREEN[offset] = tile;
    COLOR[offset] = (word)ink << 8;
}

static byte screen_code(byte character)
{
    return character >= 'A' && character <= 'Z' ? character - ('A' - 1) : character;
}

static void label(byte x, byte y, const char *text, byte ink)
{
    while (*text)
        cell(x++, y, screen_code(*text++), ink);
}

static void field(byte x, byte y, byte width, const char *text, byte ink)
{
    for (byte i = 0; i < width; ++i) {
        byte character = *text ? *text++ : ' ';
        cell(x + i, y, screen_code(character), ink);
    }
}

static void make_tiles(void)
{
    // Five 8x8 FCM tiles. Every byte is an index in the text palette.
    for (byte y = 0; y < 8; ++y) {
        for (byte x = 0; x < 8; ++x) {
            byte i = y * 8 + x;
            TILES[TILE_LANE * 64 + i] = y == 3 || y == 4 ? 19 : 17;
            TILES[TILE_GATE * 64 + i] = x == 0 || x == 7 ? 23 : 21;
            TILES[TILE_SELECTED * 64 + i] = x == 0 || x == 7 ? 27 : 24;
            TILES[TILE_WALL * 64 + i] = ((x + y) & 7) == 0 ? 20 : 16;
            TILES[TILE_DIVIDER * 64 + i] = y == 6 ? 19 : 16;
        }
    }
}

static byte signal_pixel(byte x, byte y)
{
    byte dx = x < 8 ? 7 - x : x - 8;
    byte dy = y < 8 ? 7 - y : y - 8;
    byte distance = dx + dy;
    if (distance > 10)
        return 0;
    if (distance == 10)
        return 2;
    if (distance < 3)
        return 15;
    // The asymmetric highlight makes the shape read as an illuminated capsule.
    return y < 8 ? 14 - distance : 11 - distance;
}

static void make_signals(void)
{
    // Each row has sixteen four-bit pixels packed into eight bytes.
    for (byte y = 0; y < 16; ++y) {
        for (byte x = 0; x < 16; x += 2)
            SIGNAL_PIXELS[(word)y * 8 + x / 2] =
                (signal_pixel(x, y) << 4) | signal_pixel(x + 1, y);
    }

    video_sprite_table16_set(0x5000);
    for (byte lane = 0; lane < LANES; ++lane)
        video_sprite_pointer_write(POINTERS, lane, SIGNAL_IMAGE);
    vic4.spr16_en = 0x0f;
    vic4.spr_x64_en = 0x0f;
    vic4.spr_hgt_en = 0x0f;
    vic4.spr_hgt = 16;
}

static void load_palettes(void)
{
    vic4.ctrl_a |= VIC3_CTRLA_PAL;
    video_palette_select(1, 1, 3, 1);
    video_palette_rgb(0, 5, 11, 19);
    video_palette_rgb(1, 208, 227, 236);
    video_palette_rgb(2, 107, 140, 158);
    video_palette_rgb(3, 128, 242, 207);
    video_palette_rgb(4, 244, 197, 116);
    video_palette_rgb(5, 245, 128, 152);
    video_palette_rgb(16, 11, 20, 32);
    video_palette_rgb(17, 18, 30, 45);
    video_palette_rgb(19, 50, 80, 97);
    video_palette_rgb(20, 45, 70, 88);
    video_palette_rgb(21, 33, 54, 72);
    video_palette_rgb(23, 80, 112, 145);
    video_palette_rgb(24, 30, 87, 79);
    video_palette_rgb(27, 105, 250, 217);

    video_palette_select(3, 1, 3, 1);
    for (byte lane = 0; lane < LANES; ++lane) {
        for (byte shade = 1; shade < 16; ++shade) {
            byte index = (lane << 4) | shade;
            video_palette_rgb(index,
                ((word)beacon_rgb[lane][0] * shade) >> 4,
                ((word)beacon_rgb[lane][1] * shade) >> 4,
                ((word)beacon_rgb[lane][2] * shade) >> 4);
        }
    }
}

static void hud(void)
{
    word value = score;
    for (byte x = 36; x > 32; --x) {
        cell(x, 2, '0' + value % 10, 3);
        value /= 10;
    }
    cell(9, 19, '0' + round / 10, 1);
    cell(10, 19, '0' + round % 10, 1);
    cell(22, 19, '0' + received, 3);
    cell(36, 19, '0' + lost, 5);
}

static void lanes_display(void)
{
    for (byte lane = 0; lane < LANES; ++lane) {
        byte row = lane_row[lane];
        bool active = lane == selected;
        cell(3, row, active ? '>' : ' ', 3);
        cell(4, row, '1' + lane, active ? 3 : 2);
        for (byte x = GATE_COL - 1; x <= GATE_COL + 1; ++x)
            cell(x, row, FIRST_TILE + (active ? TILE_SELECTED : TILE_GATE), 0);
        const char *status = "READY";
        byte ink = 2;
        if (lanes[lane].state == RECEIVED) {
            status = "LOCK";
            ink = 3;
        } else if (lanes[lane].state == LOST) {
            status = "LOST";
            ink = 5;
        } else if (lanes[lane].state == APPROACHING) {
            status = "LIVE";
            ink = 4;
        }
        field(34, row, 5, status, ink);
    }
}

static void status_message(const char *text, byte ink)
{
    field(3, 21, 34, text, ink);
}

static void display(void)
{
    for (word i = 0; i < COLUMNS * ROWS; ++i) {
        SCREEN[i] = ' ';
        COLOR[i] = 0x0100;
    }
    for (byte x = 2; x < 38; ++x) {
        cell(x, 4, FIRST_TILE + TILE_DIVIDER, 0);
        cell(x, 18, FIRST_TILE + TILE_DIVIDER, 0);
    }
    for (byte lane = 0; lane < LANES; ++lane) {
        byte row = lane_row[lane];
        cell(6, row, FIRST_TILE + TILE_WALL, 0);
        for (byte x = 7; x < 33; ++x)
            cell(x, row, FIRST_TILE + TILE_LANE, 0);
        cell(33, row, FIRST_TILE + TILE_WALL, 0);
    }
    label(3, 2, "SIGNAL HARBOR", 3);
    label(27, 2, "SCORE", 2);
    label(28, 5, "GATE", 4);
    label(3, 19, "ROUND", 2);
    label(14, 19, "LOCKED", 2);
    label(28, 19, "MISSED", 2);
    label(3, 23, "UP/DOWN OR 1-4   FIRE/SPACE TO LOCK", 2);
    lanes_display();
    hud();
}

static void start_round(void)
{
    if (round < 99)
        ++round;
    elapsed = 0;
    received = 0;
    lost = 0;
    selected = 0;
    for (byte lane = 0; lane < LANES; ++lane) {
        lanes[lane].x = FIRST_X;
        lanes[lane].state = WAITING;
        lanes[lane].tone_frames = 0;
        audio_sid_stop(lane + 1);
    }
    game_state = ROUND_ACTIVE;
    status_message("LOCK EACH SIGNAL INSIDE THE GATE", 4);
    lanes_display();
    hud();
}

static void lock_signal(void)
{
    struct Lane *lane = &lanes[selected];
    if (lane->state != APPROACHING ||
        lane->x < GATE_X - GATE_RADIUS || lane->x > GATE_X + GATE_RADIUS) {
        status_message("WAIT FOR THE SIGNAL AT THE GATE", 4);
        return;
    }

    bool perfect = lane->x >= GATE_X - PERFECT_RADIUS &&
                   lane->x <= GATE_X + PERFECT_RADIUS;
    word points = perfect ? 25 : 10;
    if (score <= 9999 - points)
        score += points;
    else
        score = 9999;
    ++received;
    lane->state = RECEIVED;
    lane->tone_frames = 14;
    audio_sid_play(selected + 1, beacon_note[selected]);
    status_message(perfect ? "PERFECT LOCK   +25" : "SIGNAL LOCKED   +10", 3);
    lanes_display();
    hud();
}

static void step_signals(void)
{
    byte visible = 0;
    byte speed = round < 3 ? 2 : 3;
    bool changed = false;

    for (byte index = 0; index < LANES; ++index) {
        struct Lane *lane = &lanes[index];
        if (lane->tone_frames && --lane->tone_frames == 0)
            audio_sid_stop(index + 1);

        if (game_state != ROUND_ACTIVE)
            continue;
        if (lane->state == WAITING && elapsed >= launch_delay[index]) {
            lane->state = APPROACHING;
            changed = true;
        }
        if (lane->state == APPROACHING) {
            lane->x += speed;
            if (lane->x > GATE_X + GATE_RADIUS) {
                ++lost;
                lane->state = LOST;
                changed = true;
            } else {
                m65_sprite_move(index, lane->x, 43 + lane_row[index] * 8);
                visible |= 1 << index;
            }
        }
    }
    vic4.spr_enable = visible;

    if (game_state != ROUND_ACTIVE)
        return;
    ++elapsed;
    if (changed) {
        lanes_display();
        hud();
    }
    if (received + lost == LANES) {
        game_state = ROUND_OVER;
        status_message("ROUND COMPLETE   FIRE TO CONTINUE", 3);
    }
}

int main(void)
{
    m65_take_machine();
    cia1.ddra &= (byte)~CIA_JOY_MASK;
    vic4.ctrl1 = 0x0b;
    vic4.ctrl_c = VIC4_CTRLC_VFAST;
    vic4.ctrl_a |= VIC3_CTRLA_PAL;
    m65_sprite_standard();
    make_tiles();
    make_signals();
    load_palettes();

    const struct M65TextLayout layout = {0x4000, 0, COLUMNS * 2, COLUMNS, ROWS,
        M65_TEXT_CHR16 | M65_TEXT_FCLRHI};
    video_text_set(&layout);
    vic4.ctrl_b &= (byte)~VIC3_CTRLB_ATTR;
    video_charset_set(0x2d000UL);
    m65_scroll_window(80, 98, 498);
    video_text_origin_set(80, 98);
    vic4.color_back = 0;
    vic4.color_border = 0;

    // Change the 2 KiB Color RAM window only while drawing complete cells.
    vic4.ctrl_a |= VIC3_CTRLA_CRAM2K;
    display();
    status_message("FIRE OR SPACE TO OPEN THE HARBOR", 4);
    vic4.ctrl_a &= (byte)~VIC3_CTRLA_CRAM2K;
    vic4.ctrl1 = 0x1b;
    game_state = ROUND_READY;
    byte previous = 0;
    for (;;) {
        m65_raster_wait_frame();
        byte joy = controls_joystick2();
        byte pressed = joy & (byte)~previous;
        byte key = controls_key_read();
        previous = joy;
        vic4.ctrl_a |= VIC3_CTRLA_CRAM2K;

        byte next = selected;
        if (key >= '1' && key <= '4')
            next = key - '1';
        else if (pressed & CIA_JOY_UP)
            next = (selected + LANES - 1) & (LANES - 1);
        else if (pressed & CIA_JOY_DOWN)
            next = (selected + 1) & (LANES - 1);
        if (next != selected) {
            selected = next;
            lanes_display();
        }

        if ((pressed & CIA_JOY_FIRE) || key == ' ') {
            if (game_state == ROUND_ACTIVE)
                lock_signal();
            else
                start_round();
        }
        step_signals();
        vic4.ctrl_a &= (byte)~VIC3_CTRLA_CRAM2K;
    }
}
