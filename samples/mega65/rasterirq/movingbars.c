#include <mega65/raster_schedule.h>
#include <mega65/standalone.h>
#include <mega65/vic4.h>

static const byte waves[] = {
    121, 131, 143, 153, 163, 169, 175, 179, 181, 179, 175, 169, 163, 153, 143, 131,
    121, 109, 97, 87, 77, 71, 65, 61, 61, 61, 65, 71, 77, 87, 97, 109
};

struct Bars {
    struct M65RasterEvent events[5];
    struct M65RasterWrite writes[4][2];
};

static struct Bars lists[2];

static byte prepare(struct Bars *list, byte phase)
{
    byte front = waves[(phase + 3) & 31];
    byte back = waves[phase & 31];
    byte limits[] = {front, front + 16, back, back + 16};

    for (byte i = 1; i < 4; ++i) {
        byte value = limits[i];
        byte position = i;
        while (position && value < limits[position - 1]) {
            limits[position] = limits[position - 1];
            --position;
        }
        limits[position] = value;
    }

    byte count = 0, old_color = 6;
    for (byte i = 0; i < 4; ++i) {
        byte line = limits[i];
        byte color = 6;
        if (line >= front && line < front + 16)
            color = 2;
        else if (line >= back && line < back + 16)
            color = 7;

        if (color != old_color) {
            list->writes[count][0].address = &vic4.color_back;
            list->writes[count][0].value = color;
            list->writes[count][1].address = &vic4.color_border;
            list->writes[count][1].value = color == 6 ? 14 : color;
            list->events[count].line = line;
            list->events[count].writes = list->writes[count];
            list->events[count].count = 2;
            ++count;
            old_color = color;
        }
    }

    list->events[count].line = 250;
    list->events[count].writes = nullptr;
    list->events[count].count = 0;
    return count + 1;
}

int main(void)
{
    m65_take_machine();
    vic4.color_back = 6;
    vic4.color_border = 14;
    byte phase = 0, index = 1;
    if (!m65_raster_schedule_start(lists[0].events, prepare(lists, phase)))
        return 1;
    __asm { cli }

    for (;;) {
        byte frame = m65_raster_schedule_frame();
        while (frame == m65_raster_schedule_frame()) {}
        struct Bars *next = lists + index;
        byte count = prepare(next, phase + 1);
        if (m65_raster_schedule_queue(next->events, count)) {
            index ^= 1;
            ++phase;
        }
    }
}
