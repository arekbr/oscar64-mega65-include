#include "cartridge.h"

bool m65_cartridge_select(struct M65CartridgeWindow *window, byte bank)
{
	if (!window || !bank || bank > window->bank_count || bank > 7)
		return false;
	if (window->address & (M65_CARTRIDGE_BANK_SIZE - 1))
		return false;
	if (!dma_memory_copy_cart(window->address, (word)bank << 12, M65_CARTRIDGE_BANK_SIZE))
		return false;
	window->loaded = bank;
	return true;
}
