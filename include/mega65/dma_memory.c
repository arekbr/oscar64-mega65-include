#include "dma_memory.h"

struct DMAMemoryList
{
	volatile byte cross_mb;
	volatile byte format;
	volatile byte src_option;
	volatile byte src_mb;
	volatile byte dst_option;
	volatile byte dst_mb;
	volatile byte end_options;
	struct DMAJobF018B job;
};

static struct DMAMemoryList memory_list;

// A nonempty span ends at or before its region's exclusive limit.
static bool valid_span(unsigned long address, unsigned long count)
{
	unsigned long limit;
	if (address < 0x00020000UL)
		limit = 0x00020000UL;
	else if (address >= 0x00040000UL && address < 0x00060000UL)
		limit = 0x00060000UL;
	else if (address >= DMA_MEMORY_ATTIC_START && address < DMA_MEMORY_ATTIC_END)
		limit = DMA_MEMORY_ATTIC_END;
	else
		return false;

	if (count > limit - address)
		return false;

	unsigned long list_addr = (word)&memory_list;
	return address >= list_addr + sizeof(memory_list) || address + count <= list_addr;
}

// Zero in the hardware count has special semantics. Use chunks of at
// most $FFFF bytes so the list never contains a zero count.
static void run_transfer(unsigned long dst, unsigned long src, unsigned long count, byte command)
{
	memory_list.cross_mb = DMA_OPT_CROSS_MB;
	memory_list.format = DMA_OPT_F018B;
	memory_list.src_option = DMA_OPT_SRC_MB;
	memory_list.dst_option = DMA_OPT_DST_MB;
	memory_list.end_options = DMA_OPT_END;
	memory_list.job.command = command;
	memory_list.job.sub_command = DMA_SUB_SRC_LINEAR | DMA_SUB_DST_LINEAR;
	memory_list.job.modulo = 0;

	while (count)
	{
		word chunk = count > 0xffffUL ? 0xffff : (word)count;

		memory_list.src_mb = (byte)(src >> 20);
		memory_list.dst_mb = (byte)(dst >> 20);
		memory_list.job.count = chunk;
		memory_list.job.src = (word)src;
		memory_list.job.src_bank = (byte)(src >> 16) & DMA_BANK_MASK;
		memory_list.job.dst = (word)dst;
		memory_list.job.dst_bank = (byte)(dst >> 16) & DMA_BANK_MASK;
		dmagic_start_enhanced((word)&memory_list);

		dst += chunk;
		if (command == DMA_CMD_COPY)
			src += chunk;
		count -= chunk;
	}
}

bool dma_memory_copy(unsigned long dst, unsigned long src, unsigned long count)
{
	if (!count)
		return true;
	if (!valid_span(dst, count) || !valid_span(src, count))
		return false;
	if (dst < src + count && src < dst + count)
		return false;

	run_transfer(dst, src, count, DMA_CMD_COPY);
	return true;
}

bool dma_memory_fill(unsigned long dst, byte value, unsigned long count)
{
	if (!count)
		return true;
	if (!valid_span(dst, count))
		return false;

	run_transfer(dst, value, count, DMA_CMD_FILL);
	return true;
}

bool dma_memory_copy_cart(unsigned long dst, word offset, unsigned long count)
{
	if (!count)
		return true;
	if (count > 0x10000UL - offset || !valid_span(dst, count))
		return false;

	run_transfer(dst, 0x04000000UL + offset, count, DMA_CMD_COPY);
	return true;
}

bool dma_memory_copy_rom(unsigned long dst, unsigned long src, unsigned long count)
{
	if (!count)
		return true;
	if (src < 0x00020000UL || src >= 0x00040000UL || count > 0x00040000UL - src
		|| !valid_span(dst, count))
		return false;

	run_transfer(dst, src, count, DMA_CMD_COPY);
	return true;
}
