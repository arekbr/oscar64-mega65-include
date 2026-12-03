#include "scrolling.h"
#include "vic4.h"

bool m65_scroll_window(word side, word top, word bottom)
{
    if (side > 0x3fff || top >= bottom || bottom > 0xfff)
        return false;

    byte flags = vic4.sidebdr_hi & VIC4_SIDEBDR_HI_RSTDELEN;
    vic4.sidebdr_hi = flags | (byte)(side >> 8);
    vic4.sidebdr_lo = (byte)side;
    vic4.tbdrpos_hi = (vic4.tbdrpos_hi & (byte)~VIC4_TBDRPOS_HI_MASK) |
                     (byte)(top >> 8);
    vic4.tbdrpos_lo = (byte)top;
    vic4.bbdrpos_hi = (vic4.bbdrpos_hi & (byte)~VIC4_BBDRPOS_HI_MASK) |
                     (byte)(bottom >> 8);
    vic4.bbdrpos_lo = (byte)bottom;
    return true;
}

bool m65_scroll_x(word x)
{
    if (x > 0xfff)
        return false;
    vic4.textxpos_lo = (byte)x;
    vic4.textxpos_hi = (vic4.textxpos_hi & (byte)~VIC4_TEXTXPOS_HI_MASK) |
                      (byte)(x >> 8);
    return true;
}

bool m65_scroll_y(word y)
{
    if (y > 0xfff)
        return false;
    vic4.textypos_lo = (byte)y;
    vic4.textypos_hi = (vic4.textypos_hi & (byte)~VIC4_TEXTYPOS_HI_MASK) |
                      (byte)(y >> 8);
    return true;
}
