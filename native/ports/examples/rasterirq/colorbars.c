#include <mega65/raster_schedule.h>
#include <mega65/standalone.h>
#include <mega65/vic4.h>

#define BARS 15

static struct M65RasterEvent bars[BARS];
static struct M65RasterWrite colors[BARS][2];

int main(void)
{
    m65_take_machine();
    for (byte i = 0; i < BARS; ++i) {
        colors[i][0].address = &vic4.color_border;
        colors[i][0].value = i;
        colors[i][1].address = &vic4.color_back;
        colors[i][1].value = i;
        bars[i].line = 80 + 8 * i;
        bars[i].writes = colors[i];
        bars[i].count = 2;
    }
    if (!m65_raster_schedule_start(bars, BARS))
        return 1;
    __asm { cli }
    for (;;) {}
}
