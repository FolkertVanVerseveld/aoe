#include "../legacy.h"
#include "../../src/engine/endian.h"

#include <stdlib.h>

typedef struct slp_hdr {
	char version[4];
	int32_t frame_count;
	char comment[24];
} SlpHdr;

typedef struct slp_frame_info {
	uint32_t cmd_table_offset;
	uint32_t outline_table_offset;
	uint32_t palette_offset;
	uint32_t properties;
	int32_t width, height;
	int32_t hotspot_x, hotspot_y;
} SlpFrame;

static SlpFrame letoh_SlpFrame(const SlpFrame *from)
{
	SlpFrame f;

	f.cmd_table_offset = le32toh(from->cmd_table_offset);
	f.outline_table_offset = le32toh(from->outline_table_offset);
	f.palette_offset = le32toh(from->palette_offset);
	f.properties = le32toh(from->properties);
	f.width = le32toh(from->width);
	f.height = le32toh(from->height);
	f.hotspot_x = le32toh(from->hotspot_x);
	f.hotspot_y = le32toh(from->hotspot_y);

	return f;
}

bool load_slp(LegacyRes *res)
{
	MemView mv = res->mv;
	SlpHdr hdr;
	{
		SlpHdr *from = MemView_offset(&mv, 0, sizeof *from);
		if (!from)
			return false;

		memcpy(hdr.version, from->version, 4);
		hdr.frame_count = le32toh(from->frame_count);
		memcpy(hdr.comment, from->comment, 24);

		mv = MemView_right(&mv, sizeof(hdr));
	}
	// parse frames
	{
		// TODO stub
		if (hdr.frame_count <= 0)
			return true; // DONE

		SlpFrame *from = MemView_offset(&mv, 0, hdr.frame_count * sizeof *from);
		SlpFrame *frames = malloc(hdr.frame_count * sizeof * frames);

		if (!from || !frames)
			return false; // unexpected EOF or out of memory

		for (uint32_t i = 0; i < hdr.frame_count; ++i)
			frames[i] = letoh_SlpFrame(&from[i]);

		free(frames);
	}

	// TODO stub
	return true;
}