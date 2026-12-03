#include <mega65/audio.h>
#include <mega65/controls.h>
#include <mega65/dma_memory.h>
#include <mega65/kernal.h>
#include <mega65/video.h>

#pragma region(main, 0x2080, 0x8000, , , {code, data, bss, heap, stack})

#define IMAGE_SIZE 64
#define FILE_HEADER_SIZE 4
#define SID_CHIP 4
#define ENTRY_X 88
#define ENTRY_Y 164

static byte resource[FILE_HEADER_SIZE + IMAGE_SIZE];
static byte image_space[IMAGE_SIZE + 63];
static byte table_space[16 + 15];

// Save exactly the VIC-IV registers touched by the demo.
static volatile byte *const sprite_registers[] = {
	&vic4.sprptr_lo, &vic4.sprptr_hi, &vic4.sprptr_bank,
	(volatile byte *)0xd000, (volatile byte *)0xd001, (volatile byte *)0xd027,
	&vic4.spr_msbx, &vic4.spr_xsmsbs, &vic4.spr_ymsbs, &vic4.spr_ysmsbs,
	&vic4.spr_expand_x, &vic4.spr_expand_y, &vic4.spr_multi, &vic4.spr_priority,
	&vic4.spr16_en, &vic4.spr_x64_en, &vic4.spr_hgt_en, &vic4.spr_alpha_en,
	&vic4.spr_v400_en, &vic4.sidebdr_hi, &vic4.spr_enable,
};

#define REGISTER_COUNT (sizeof(sprite_registers) / sizeof(sprite_registers[0]))
static byte saved_registers[REGISTER_COUNT];
static const byte step_x[] = { 120, 166, 212 };
static const word tones[] = { 0x1168, 0x15ef, 0x1a19 };

static void print(const char *text)
{
	while (*text)
		m65_kernal_put(*text++);
}

static byte pause_irqs(void)
{
	return (byte)__asm {
		php
		sei
		pla
		sta accu
	};
}

static void resume_irqs(byte saved_status)
{
	if (!(saved_status & 4))
	{
		__asm { cli }
	}
}

static void sprite_begin(volatile byte *table, word image_address)
{
	for (byte index = 0; index < REGISTER_COUNT; ++index)
		saved_registers[index] = *sprite_registers[index];

	vic4.spr_enable = 0;
	video_sprite_pointer_write(table, 0, image_address);
	video_sprite_table16_set((word)table);
	vic4.spr_msbx &= 0xfe;
	vic4.spr_xsmsbs &= 0xfe;
	vic4.spr_ymsbs &= 0xfe;
	vic4.spr_ysmsbs &= 0xfe;
	vic4.spr_expand_x &= 0xfe;
	vic4.spr_expand_y &= 0xfe;
	vic4.spr_multi &= 0xfe;
	vic4.spr_priority &= 0xfe;
	vic4.spr16_en &= 0xfe;
	vic4.spr_x64_en &= 0xfe;
	vic4.spr_hgt_en &= 0xfe;
	vic4.spr_alpha_en &= 0xfe;
	vic4.spr_v400_en &= 0xfe;
	vic4.spr_color[0] = 1;
	vic4.spr_pos[0].x = ENTRY_X;
	vic4.spr_pos[0].y = ENTRY_Y;
	vic4.spr_enable = 1;
}

static void sprite_end(void)
{
	vic4.spr_enable = 0;
	for (byte index = 0; index < REGISTER_COUNT; ++index)
		*sprite_registers[index] = saved_registers[index];
}

int main(void)
{
	word size;
	byte error = m65_kernal_read_seq(8, 5, "ASSET,S,R", resource, sizeof(resource), &size);
	if (error || size != sizeof(resource)
		|| resource[0] != 0x4d || resource[1] != 0x36
		|| resource[2] != 0x35 || resource[3] != 1)
	{
		print("\rP7 ASSET ERROR\r");
		return 0;
	}

	print("\rFLIGHT MARKER. 1 2 3 MOVE AND PLAY. 4 EXITS.\r");
	word image_address = ((word)image_space + 63) & 0xffc0;
	volatile byte *table = (volatile byte *)(((word)table_space + 15) & 0xfff0);
	byte saved_status = pause_irqs();

	if (!dma_memory_copy(image_address, (word)(resource + FILE_HEADER_SIZE), IMAGE_SIZE))
	{
		resume_irqs(saved_status);
		print("\rP7 DMA ERROR\r");
		return 0;
	}
	sprite_begin(table, image_address);
	while (controls_key_read())
		;
	for (;;)
	{
		byte key = controls_key_read();
		if (key == '4')
			break;
		if (key >= '1' && key <= '3')
		{
			byte step = key - '1';
			if (audio_sid_play(SID_CHIP, tones[step]))
				vic4.spr_pos[0].x = step_x[step];
		}
	}

	audio_sid_stop(SID_CHIP);
	sid4.fmodevol = 0;
	sprite_end();
	resume_irqs(saved_status);
	print("\rP7 COMPLETE\r");
	return 0;
}
