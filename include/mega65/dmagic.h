#ifndef MEGA65_DMAGIC_H
#define MEGA65_DMAGIC_H

#include <c64/types.h>

// DMAgic DMA controller at $D700, plus the CPU timing and audio DMA
// control bytes that follow it.  $D703-$D707, $D70E and $D710-$D711 are
// only visible in the MEGA65 I/O personality.

// $D702 list address bank, shared with the unused WITHIO flag.
// Writing $D702 clears $D704.
#define DMA_ADDRBANK_MASK		0x7f

// $D703 list format
#define DMA_MODE_F018B			0x01	// 12 byte lists with command MSB
#define DMA_MODE_NOMBWRAP		0x02	// no wrap-around at 1MB boundaries

// $D70F (R) hardware math unit state
#define DMA_MATH_MULBUSY		0x40
#define DMA_MATH_DIVBUSY		0x80

// $D710 CPU timing
#define CPU_TIMING_BADLEN		0x01	// badline emulation
#define CPU_TIMING_SLIEN		0x02	// 7 cycle 6502 interrupts
#define CPU_TIMING_VDCSEN		0x04
#define CPU_TIMING_BRCOST		0x08	// extra cycles for taken branches
#define CPU_TIMING_BADEXTRA_MASK	0x30	// badline cost minus 40 cycles

// $D711 audio DMA control
#define AUDIO_CTRL_BLKTO_MASK	0x07	// (R) debug
#define AUDIO_CTRL_PWMPDM		0x08
#define AUDIO_CTRL_NOMIX		0x10
#define AUDIO_CTRL_WRBLK		0x20
#define AUDIO_CTRL_BLKD			0x40	// (R) debug
#define AUDIO_CTRL_AUDEN		0x80	// enable audio DMA

struct DMAgic
{
	volatile byte	addr_lsb_trig;	// $D700 (W) list bits 0-7, starts an F018/F018B job
	volatile byte	addr_msb;		// $D701 list bits 8-15
	volatile byte	addr_bank;		// $D702 list bits 16-22, clears addr_mb
	volatile byte	mode;			// $D703 DMA_MODE_*
	volatile byte	addr_mb;		// $D704 list bits 20-27
	volatile byte	etrig;			// $D705 (W) list bits 0-7, starts an enhanced job, physical list
	volatile byte	etrig_mapped;	// $D706 (W) list bits 0-7, starts an enhanced job, list in CPU map
	volatile byte	etrig_inline;	// $D707 (W) starts an enhanced job inline at PC
	byte			unused_08[6];	// $D708-$D70D
	volatile byte	addr_lsb;		// $D70E list bits 0-7 without starting a job
	volatile byte	math_busy;		// $D70F (R) DMA_MATH_*
	volatile byte	cpu_timing;		// $D710 CPU_TIMING_*
	volatile byte	audio_ctrl;		// $D711 AUDIO_CTRL_*
};

#define dmagic	(*((struct DMAgic *)0xd700))

// Command LSB (byte $00 of a list entry)
#define DMA_CMD_COPY			0x00
#define DMA_CMD_MIX				0x01
#define DMA_CMD_SWAP			0x02
#define DMA_CMD_FILL			0x03
#define DMA_CMD_OP_MASK			0x03
#define DMA_CMD_CHAIN			0x04	// another list entry follows
#define DMA_CMD_YIELD			0x08	// yield to interrupts

// Command MSB (byte $09 of an F018B entry): addressing modes
#define DMA_SUB_SRC_LINEAR		0x00
#define DMA_SUB_SRC_MODULO		0x01
#define DMA_SUB_SRC_HOLD		0x02
#define DMA_SUB_SRC_MASK		0x03
#define DMA_SUB_DST_LINEAR		0x00
#define DMA_SUB_DST_MODULO		0x04
#define DMA_SUB_DST_HOLD		0x08
#define DMA_SUB_DST_MASK		0x0c

// Source and destination BANK and FLAGS bytes
#define DMA_BANK_MASK			0x0f	// 64KB bank within the selected MB
#define DMA_BANK_HOLD			0x10
#define DMA_BANK_MODULO			0x20
#define DMA_BANK_DIRECTION		0x40	// decrement instead of increment
#define DMA_BANK_IO				0x80	// I/O visible at $D000-$DFFF during the job

// Enhanced job option bytes, terminated by DMA_OPT_END
#define DMA_OPT_END				0x00
#define DMA_OPT_CROSS_MB		0x01	// allow addresses to cross MB boundaries
#define DMA_OPT_F018A			0x0a
#define DMA_OPT_F018B			0x0b
#define DMA_OPT_SRC_MB			0x80	// followed by the source MB
#define DMA_OPT_DST_MB			0x81	// followed by the destination MB

// One F018B list entry, 12 bytes.  Addresses in the entry are physical:
// 16 bit address, bank 0-15 and the MB from the options.  The fields are
// volatile because the DMA controller reads them: without it the compiler
// may move the stores across the write that starts the job.
struct DMAJobF018B
{
	volatile byte	command;		// $00 DMA_CMD_*
	volatile word	count;			// $01-$02
	volatile word	src;			// $03-$04
	volatile byte	src_bank;		// $05 DMA_BANK_*
	volatile word	dst;			// $06-$07
	volatile byte	dst_bank;		// $08 DMA_BANK_*
	volatile byte	sub_command;	// $09 DMA_SUB_*
	volatile word	modulo;			// $0A-$0B
};

// Start an enhanced DMA job whose option list begins at the physical
// address list (28 bits).  The registers are written in the order the
// hardware requires: $D702 (clears $D704), $D704, $D701, then $D705,
// which starts the job. The caller must serialize use of the DMA registers.
void dmagic_start_enhanced(unsigned long list);

#pragma compile("dmagic.c")

#endif
