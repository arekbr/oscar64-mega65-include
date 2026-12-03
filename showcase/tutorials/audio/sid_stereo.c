#include <mega65/controls.h>
#include <mega65/io.h>
#include <mega65/kernal.h>
#include <mega65/raster.h>
#include <mega65/sid.h>
#include <mega65/vic4.h>

// SID oscillators add a 16-bit phase increment at approximately 1 MHz.
#define SID_NOTE(hz) ((word)(((hz) * 167772UL + 5000UL) / 10000UL))

// An original 32-step phrase. 0 is a rest, and each row is one bar.
static const word melody[] = {
    SID_NOTE(523), 0, SID_NOTE(784), SID_NOTE(659), 0, SID_NOTE(587), SID_NOTE(784), 0,
    SID_NOTE(440), SID_NOTE(523), 0, SID_NOTE(659), SID_NOTE(494), 0, SID_NOTE(523), 0,
    SID_NOTE(440), 0, SID_NOTE(698), SID_NOTE(659), 0, SID_NOTE(523), SID_NOTE(440), 0,
    SID_NOTE(587), SID_NOTE(784), 0, SID_NOTE(880), SID_NOTE(784), SID_NOTE(587), 0, 0,
};

static const word answer[] = {
    0, SID_NOTE(330), 0, SID_NOTE(392), SID_NOTE(494), 0, SID_NOTE(440), SID_NOTE(392),
    0, SID_NOTE(330), SID_NOTE(392), 0, SID_NOTE(440), SID_NOTE(392), 0, SID_NOTE(330),
    0, SID_NOTE(349), SID_NOTE(440), 0, SID_NOTE(523), 0, SID_NOTE(392), SID_NOTE(330),
    0, SID_NOTE(392), SID_NOTE(294), 0, SID_NOTE(349), 0, SID_NOTE(294), SID_NOTE(247),
};

static const word roots[] = {SID_NOTE(131), SID_NOTE(110), SID_NOTE(87), SID_NOTE(98)};
static const word fifths[] = {SID_NOTE(196), SID_NOTE(165), SID_NOTE(131), SID_NOTE(147)};

static void print_petscii(const char *text)
{
    while (*text)
        m65_kernal_put(*text++);
}

static void chip_init(struct SID *chip, byte volume)
{
    chip->voices[0].ctrl = 0;
    chip->voices[1].ctrl = 0;
    chip->voices[2].ctrl = 0;
    chip->resfilt = 0;
    chip->fmodevol = volume;
}

static void play_note(struct Voice *voice, word frequency, byte wave)
{
    voice->ctrl = wave;
    if (frequency)
    {
        voice->freq = frequency;
        voice->ctrl = wave | SID_CTRL_GATE;
    }
}

static void play_step(byte step)
{
    byte bar = step >> 3;
    byte beat = step & 7;
    // The two physical SID groups retain the user's mixer balance.
    play_note(&sid1.voices[0], melody[step], SID_CTRL_TRI);
    play_note(&sid3.voices[0], answer[step], SID_CTRL_RECT);

    if (beat == 0 || beat == 4)
        play_note(&sid2.voices[0], roots[bar], SID_CTRL_TRI);
    if (beat == 2 || beat == 6)
        play_note(&sid4.voices[0], fifths[bar], SID_CTRL_TRI);
}

int main(void)
{
    print_petscii("\rFOUR-SID STEREO / 32-STEP STUDY\r"
                 "Q QUITS TO BASIC 65\r");

    // While IRQs are masked the example owns these four SIDs and input queue.
    __asm { sei }
    io_select_mega65();
    while (controls_key_read())
        ;

    chip_init(&sid1, 10);
    chip_init(&sid2, 8);
    chip_init(&sid3, 5);
    chip_init(&sid4, 6);
    sid1.voices[0].attdec = SID_ATK_8 | SID_DKY_72;
    sid1.voices[0].susrel = 0x85;
    sid2.voices[0].attdec = SID_ATK_8 | SID_DKY_204;
    sid2.voices[0].susrel = 0x76;
    sid3.voices[0].attdec = SID_ATK_8 | SID_DKY_114;
    sid3.voices[0].susrel = 0x54;
    sid3.voices[0].pwm = 0x0700;
    sid4.voices[0].attdec = SID_ATK_38 | SID_DKY_204;
    sid4.voices[0].susrel = 0x66;

    // 50 ticks per second on either video standard. Each step lasts 9 ticks.
    const byte refresh = (vic4.rasline0 & 0x80) ? 60 : 50;
    byte subticks = 0, ticks = 0, step = 0;
    byte border = vic4.color_border;
    play_step(step);
    for (;;)
    {
        m65_raster_wait_frame();
        byte key = controls_key_read();
        if (key == 'Q' || key == 'q')
            break;
        subticks += 50;
        if (subticks >= refresh)
        {
            subticks -= refresh;
            ++ticks;
            if (ticks == 7)
            {
                // A two-tick gate-off interval retriggers the SID envelopes.
                sid1.voices[0].ctrl = SID_CTRL_TRI;
                sid3.voices[0].ctrl = SID_CTRL_RECT;
                if ((step & 3) == 3)
                    sid2.voices[0].ctrl = SID_CTRL_TRI;
                if ((step & 3) == 1)
                    sid4.voices[0].ctrl = SID_CTRL_TRI;
            }
            if (ticks == 9)
            {
                ticks = 0;
                step = (step + 1) & 31;
                play_step(step);
                vic4.color_border = (step & 7) == 0 ? 14 : border;
            }
        }
    }

    chip_init(&sid1, 0);
    chip_init(&sid2, 0);
    chip_init(&sid3, 0);
    chip_init(&sid4, 0);
    vic4.color_border = border;
    __asm { cli }
    return 0;
}
