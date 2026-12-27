#include "../legacy.h"

#include <string.h>

#include <SDL3/SDL_endian.h>
#include <SDL3/SDL_surface.h>
#include <SDL3/SDL_stdinc.h>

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

typedef struct slp_frame_row_edge {
	int16_t left_space;
	int16_t right_space;
} SlpFrameRowEdge;

static SlpFrame letoh_SlpFrame(const SlpFrame *from) // Little Endian to Host
{
	SlpFrame f;

	f.cmd_table_offset = SDL_Swap32LE(from->cmd_table_offset);
	f.outline_table_offset = SDL_Swap32LE(from->outline_table_offset);
	f.palette_offset = SDL_Swap32LE(from->palette_offset);
	f.properties = SDL_Swap32LE(from->properties);
	f.width = SDL_Swap32LE(from->width);
	f.height = SDL_Swap32LE(from->height);
	f.hotspot_x = SDL_Swap32LE(from->hotspot_x);
	f.hotspot_y = SDL_Swap32LE(from->hotspot_y);

	return f;
}

static SlpFrameRowEdge letoh_row_edge(const SlpFrameRowEdge *from)
{
	SlpFrameRowEdge e;

	e.left_space  = SDL_Swap16LE(from->left_space);
	e.right_space = SDL_Swap16LE(from->right_space);

	return e;
}

static const int16_t invalid_edge = INT16_MIN;

// Interface SLPs use solid runs and transparent skips.
static bool decode_row(Uint8 *row, int width, MemView commands)
{
	const Uint8 *src = commands.data;
	size_t pos = 0;
	int x = 0;

	while (pos < commands.size) {
		unsigned op = src[pos++], nibble = op & 0xf;
		int count;

		if (op == 0x0f)
			return x == width;

		bool fill = nibble == 7;
		bool long_skip = nibble == 3;
		if (fill)
			count = op >> 4;
		else if ((op & 3) == 1)
			count = op >> 2;
		else if (long_skip)
			count = (op & 0xf0) << 4;
		else
			return false;

		if (!count || long_skip) {
			if (pos == commands.size)
				return false;
			count += src[pos++];
		}
		if (count > width - x)
			return false;
		if (fill) {
			if (pos == commands.size)
				return false;
			memset(row + x, src[pos++], count);
		}
		x += count;
	}
	return false;
}

static bool decode_frame(SDL_Surface *surf, const MemView *mv, const SlpFrame *frame)
{
	size_t bytes = (size_t)surf->h * sizeof(uint32_t);
	const SlpFrameRowEdge *edges = MemView_offset(mv, frame->outline_table_offset, bytes);
	const Uint8 *offsets = MemView_offset(mv, frame->cmd_table_offset, bytes);
	if (!edges || !offsets)
		return false;

	for (int y = 0; y < surf->h; ++y) {
		Uint8 *row = (Uint8*)surf->pixels + (size_t)y * surf->pitch;
		memset(row, 0, surf->w);

		SlpFrameRowEdge edge = letoh_row_edge(&edges[y]);
		if (edge.left_space == invalid_edge || edge.right_space == invalid_edge)
			continue;

		int width = surf->w - edge.left_space - edge.right_space;
		if (edge.left_space < 0 || edge.right_space < 0 || width < 0)
			return false;

		// Row offsets can start on a two-byte boundary.
		uint32_t offset;
		memcpy(&offset, offsets + y * sizeof offset, sizeof offset);
		MemView commands = MemView_right(mv, SDL_Swap32LE(offset));
		if (!decode_row(row + edge.left_space, width, commands))
			return false;
	}
	return true;
}

bool load_slp(LegacyRes *res, unsigned index)
{
	const MemView *mv = &res->mv;
	const SlpHdr *hdr = MemView_offset(mv, 0, sizeof *hdr);
	if (!hdr || index >= SDL_Swap32LE(hdr->frame_count))
		return false;

	const SlpFrame *from = MemView_offset(mv, sizeof *hdr + index * sizeof *from, sizeof *from);
	if (!from)
		return false;

	SlpFrame frame = letoh_SlpFrame(from);
	SDL_Surface *surf = SDL_CreateSurface(frame.width, frame.height, SDL_PIXELFORMAT_INDEX8);
	if (!surf)
		return false;

	if (!SDL_LockSurface(surf))
		goto fail;
	bool ok = decode_frame(surf, mv, &frame);
	SDL_UnlockSurface(surf);
	if (!ok)
		goto fail;

	res->data.slp = surf;
	return true;
fail:
	SDL_DestroySurface(surf);
	return false;
}
