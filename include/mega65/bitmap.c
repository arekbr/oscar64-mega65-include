#include "bitmap.h"

bool video_bitmap_set(unsigned long screen, unsigned long bitmap,
                      word color_offset, bool multicolor)
{
	if ((bitmap & 0x1ffful) || bitmap > 0x5e000ul || screen > 0x5fc18ul)
		return false;
	if (screen < bitmap + 8000 && bitmap < screen + 1000)
		return false;

	struct M65TextLayout layout = { screen, color_offset, 40, 40, 25, 0 };
	if (!video_text_set(&layout))
		return false;
	video_charset_set(bitmap);
	vic4.ctrl_b &= ~VIC3_CTRLB_ATTR;
	vic4.scrnptr_mb &= ~VIC4_SCRNPTR_FCOLMCM;
	vic4.ctrl2 = VIC4_CTRL2_COLS40 | (multicolor ? VIC4_CTRL2_MULTICOLOR : 0);
	vic4_raster_ctrl_write(VIC4_CTRL1_BITMAP | VIC4_CTRL1_DISPLAY | VIC4_CTRL1_ROWS25 | 3);
	return true;
}
