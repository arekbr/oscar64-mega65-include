#include "dmagic.h"

void dmagic_start_enhanced(unsigned long list)
{
	dmagic.addr_bank = (byte)(list >> 16) & DMA_ADDRBANK_MASK;
	dmagic.addr_mb = (byte)(list >> 20);
	dmagic.addr_msb = (byte)(list >> 8);
	dmagic.etrig = (byte)list;
}
