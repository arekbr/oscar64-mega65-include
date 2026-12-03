#include "audio.h"

static struct SID *sid_for_chip(byte chip)
{
	// Explicit addresses avoid a faulty constant-chip optimization in Oscar64 1.32.273.
	switch (chip)
	{
		case 1: return &sid1;
		case 2: return &sid2;
		case 3: return &sid3;
		case 4: return &sid4;
		default: return 0;
	}
}

bool audio_sid_play(byte chip, word frequency)
{
	struct SID *selected = sid_for_chip(chip);
	if (!selected)
		return false;

	selected->voices[0].ctrl = SID_CTRL_TRI;
	selected->voices[0].freq = frequency;
	selected->voices[0].attdec = SID_ATK_2 | SID_DKY_6;
	selected->voices[0].susrel = 0xf0;
	selected->resfilt = 0;
	selected->fmodevol = 0x0f;
	selected->voices[0].ctrl = SID_CTRL_TRI | SID_CTRL_GATE;
	return true;
}

bool audio_sid_stop(byte chip)
{
	struct SID *selected = sid_for_chip(chip);
	if (!selected)
		return false;
	selected->voices[0].ctrl = SID_CTRL_TRI;
	return true;
}
