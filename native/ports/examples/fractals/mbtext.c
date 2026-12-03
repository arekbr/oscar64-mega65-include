#include <string.h>
#include <mega65/video.h>
#include <mega65/io.h>

#define Screen	((char *)0x4000)
#define Color	((char *)0xd800)

int main(void)
{
	static const struct M65TextLayout layout = {0x4000UL, 0, 40, 40, 25, 0};
    io_select_mega65();
    if (!video_text_set(&layout))
        return 1;
    memset(Screen, 160, 1000);

	int	py, px;
	
	for(py=0; py<25; py++)
	{
		for(px=0; px<40; px++)
		{
			float	xz = (float)px * (3.5 / 40.0)- 2.5;
			float	yz = (float)py * (2.0 / 25.0) - 1.0;
			
			float	x = 0.0, y = 0.0;
			int		i;
			for(i=0; i<=14; i++)
			{
				if (x * x + y * y > 4.0) break;
						
				float	xt = x * x - y * y + xz;
				y = 2 * x * y + yz;
				x = xt;
			}
			i--;
		
			Color[py * 40 + px] = i;
		}
	}
	
	*(volatile byte *)0x1600 = 0x5a;
    for (;;) {}
    return 0;
}
