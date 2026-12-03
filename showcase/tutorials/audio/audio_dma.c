#include <mega65/controls.h>
#include <mega65/io.h>
#include <mega65/kernal.h>
#include <mega65/raster.h>
#include <mega65/vic4.h>

// See the MEGA65 Chipset Reference, "Digital Audio (Sample) Playback".
struct AudioDmaChannel
{
    volatile byte control;          // +$0
    volatile byte loop_start[3];    // +$1, 24-bit Chip RAM address
    volatile byte step[3];          // +$4, 24-bit phase increment at 40.5 MHz
    volatile byte end[2];           // +$7, low 16 bits of exclusive end
    volatile byte volume;           // +$9
    volatile byte position[3];      // +$A, 24-bit current Chip RAM address
};

#define AUDIO_GLOBAL    (*(volatile byte *)0xd711)
#define AUDIO_CH0       (*(struct AudioDmaChannel *)0xd720)
#define AUDIO_CH2       (*(struct AudioDmaChannel *)0xd740)
#define AUDIO_CH3       (*(struct AudioDmaChannel *)0xd750)
#define AUDIO_ENABLE    0x80
#define AUDIO_LOOP      0x40
#define AUDIO_STOPPED   0x08
#define AUDIO_S8        0x02
#define AUDIO_S16       0x03

#define STEP_12KHZ  4971U
#define STEP_16KHZ  6628U
#define STEP_24KHZ  9942U
#define LOOP_SAMPLES 64
#define DRUM_BLOCKS 32

// The linker puts these arrays in bank 0 of Chip RAM. The CPU writes the
// sample data, then Audio DMA reads it asynchronously after AUDIO_ENABLE.
static volatile signed char triangle_samples[LOOP_SAMPLES];
static volatile signed int pulse_samples[LOOP_SAMPLES];
static volatile signed char drum_samples[DRUM_BLOCKS * LOOP_SAMPLES];

static void print_petscii(const char *text)
{
    while (*text)
        m65_kernal_put(*text++);
}

static signed char triangle_sample(byte index)
{
    if (index >= 32)
        index = 63 - index;
    return (signed char)(index * 4) - 62;
}

static void generate_samples(void)
{
    for (byte i = 0; i < LOOP_SAMPLES; ++i)
    {
        signed char triangle = triangle_sample(i);
        triangle_samples[i] = triangle;
        // A 16-bit waveform with third harmonic, using no division at runtime.
        pulse_samples[i] = triangle * 145 + triangle_sample((i * 3) & 63) * 55;
    }

    word phase = 0;
    word pitch = 0x0600;
    word sample = 0;
    for (byte block = 0; block < DRUM_BLOCKS; ++block)
    {
        byte envelope = (DRUM_BLOCKS - 1) - block;
        for (byte i = 0; i < LOOP_SAMPLES; ++i)
        {
            phase += pitch;
            signed int wave = triangle_sample(phase >> 10);
            drum_samples[sample++] = (signed char)((wave * envelope) / 32);
        }
        pitch -= 39;
    }
}

static void start_sample(struct AudioDmaChannel *channel, word start,
                         word size, word step, byte gain, byte format)
{
    word end = start + size;
    channel->control = 0;          // Stop the channel before changing the pointers.
    channel->position[0] = channel->loop_start[0] = (byte)start;
    channel->position[1] = channel->loop_start[1] = (byte)(start >> 8);
    channel->position[2] = channel->loop_start[2] = 0;
    channel->end[0] = (byte)end;
    channel->end[1] = (byte)(end >> 8);
    channel->step[0] = (byte)step;
    channel->step[1] = (byte)(step >> 8);
    channel->step[2] = 0;
    channel->volume = gain;
    channel->control = format | AUDIO_ENABLE;
}

static void start_loops(void)
{
    // At 64 samples per cycle, these yield approximately 250 and 375 Hz.
    start_sample(&AUDIO_CH0, (word)triangle_samples, sizeof(triangle_samples),
                 STEP_16KHZ, 0x72, AUDIO_S8 | AUDIO_LOOP);
    start_sample(&AUDIO_CH2, (word)pulse_samples, sizeof(pulse_samples),
                 STEP_24KHZ, 0x65, AUDIO_S16 | AUDIO_LOOP);
}

static void start_drum(void)
{
    start_sample(&AUDIO_CH3, (word)drum_samples, sizeof(drum_samples),
                 STEP_12KHZ, 0xa2, AUDIO_S8);
}

int main(void)
{
    print_petscii("\rAUDIO DMA / STEREO PCM\r"
                 "1 LOOPS ON/OFF   SPACE DRUM   Q QUIT\r");

    // The lesson owns DMA channels 0, 2 and 3. Other mixer inputs are untouched.
    __asm { sei }
    io_select_mega65();
    while (controls_key_read())
        ;
    const byte old_speed = vic4.ctrl_c;
    const byte old_audio = AUDIO_GLOBAL & 0xb8;
    const byte border = vic4.color_border;
    // The CPU's idle bus cycles service the DMA engine on hardware.
    vic4.ctrl_c = old_speed | VIC4_CTRLC_VFAST;
    generate_samples();
    AUDIO_GLOBAL = (old_audio & 0x08) | AUDIO_ENABLE;
    start_loops();
    start_drum();

    bool loops = true;
    bool drum_active = true;
    for (;;)
    {
        m65_raster_wait_frame();
        byte key = controls_key_read();
        if (key == 'Q' || key == 'q')
            break;
        if (key == '1')
        {
            loops = !loops;
            if (loops)
                start_loops();
            else
            {
                AUDIO_CH0.control = 0;
                AUDIO_CH2.control = 0;
            }
        }
        if (key == ' ')
        {
            start_drum();
            drum_active = true;
        }

        // Completion is reported by the channel, so this also works with a
        // different playback rate. VIC-IV border marks a drum in progress.
        if (drum_active && (AUDIO_CH3.control & AUDIO_STOPPED))
            drum_active = false;
        vic4.color_border = drum_active ? 7 : border;
    }

    AUDIO_CH0.control = 0;
    AUDIO_CH2.control = 0;
    AUDIO_CH3.control = 0;
    AUDIO_GLOBAL = old_audio;
    vic4.ctrl_c = old_speed;
    vic4.color_border = border;
    __asm { cli }
    return 0;
}
