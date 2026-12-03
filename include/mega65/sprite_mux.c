#include "sprite_mux.h"
#include "vic4.h"

#define FIRST_LINE 0
#define SWITCH_LEAD 2
#define Y_DISPLAY_BIAS 2
#define CHIP_LAST_IMAGE (0x60000ul / 64 - 1)

static void add_write(struct M65RasterWrite *write, volatile byte *address, byte value)
{
    write->address = address;
    write->value = value;
}

bool m65_sprite_mux_build(struct M65SpriteMuxFrame *frame, volatile byte *table,
                         const struct M65VirtualSprite *sprites, byte count,
                         byte height)
{
    if (!frame || !table || (!sprites && count) || count > M65_SPRITE_MUX_MAX
        || (height != 21 && height != 42))
        return false;

    byte order[M65_SPRITE_MUX_MAX];
    for (byte i = 0; i < count; ++i) {
        const struct M65VirtualSprite *sprite = sprites + i;
        if (sprite->x > 511 || sprite->image > CHIP_LAST_IMAGE)
            return false;
        byte j = i;
        while (j && sprites[order[j - 1]].y > sprite->y) {
            order[j] = order[j - 1];
            --j;
        }
        order[j] = i;
    }

    word free_at[8];
    byte slots = 0;
    byte msbx = 0;
    byte event_count = 1;
    struct M65RasterWrite *next = frame->writes;
    struct M65RasterEvent *event = frame->events;
    word line = FIRST_LINE;
    event->line = line;
    event->writes = next;
    byte writes = 0;
    byte assigned = 0;

    for (byte i = 0; i < count; ++i) {
        const struct M65VirtualSprite *sprite = sprites + order[i];
        if (sprite->y == 255)
            break;
        byte slot = slots;
        word use_line = FIRST_LINE;
        if (slots == 8) {
            if (sprite->y < SWITCH_LEAD)
                continue;
            use_line = sprite->y - SWITCH_LEAD;
            slot = 0;
            for (byte k = 1; k < 8; ++k)
                if (free_at[k] < free_at[slot])
                    slot = k;
            if (free_at[slot] > use_line)
                continue;
        } else {
            ++slots;
        }

        if (use_line != line) {
            add_write(next++, &vic4.spr_msbx, msbx);
            ++writes;
            if (line == FIRST_LINE) {
                add_write(next++, &vic4.spr_enable, 0xff);
                ++writes;
            }
            event->count = writes;
            event = frame->events + event_count++;
            event->line = line = use_line;
            event->writes = next;
            writes = 0;
        }

        word image = sprite->image;
        byte mask = 1 << slot;
        msbx &= (byte)~mask;
        if (sprite->x & 0x100)
            msbx |= mask;
        add_write(next++, &vic4.spr_pos[slot].x, (byte)sprite->x);
        add_write(next++, &vic4.spr_pos[slot].y, sprite->y);
        add_write(next++, &vic4.spr_color[slot], sprite->color);
        add_write(next++, table + 2 * slot, (byte)image);
        add_write(next++, table + 2 * slot + 1, image >> 8);
        writes += 5;
        free_at[slot] = (word)sprite->y + height + Y_DISPLAY_BIAS;
        ++assigned;
    }

    add_write(next++, &vic4.spr_msbx, msbx);
    ++writes;
    if (line == FIRST_LINE) {
        add_write(next, &vic4.spr_enable, (byte)((1u << slots) - 1));
        ++writes;
    }
    event->count = writes;
    frame->count = event_count;
    frame->assigned = assigned;
    return true;
}
