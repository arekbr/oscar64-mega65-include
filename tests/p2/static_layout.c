#include <mega65/io.h>
#include <mega65/video.h>

#pragma region(main, 0x2080, 0x4000, , , {code, data, bss, heap, stack})

#define RESULT ((volatile byte *)0x1600)

int main(void)
{
	static const struct M65TextLayout layout = { 0x4000ul, 0, 40, 40, 25, 0 };

	io_select_mega65();
	RESULT[1] = video_text_set(&layout);
	RESULT[0] = 0x5a;
	for (;;)
		;
}
