#include "../legacy.h"

#include <stdlib.h>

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

static void fill_surface_with_random_pixels(SDL_Surface *surf)
{
	for (int y = 0; y < surf->h; ++y) {
		Uint8 *row = (Uint8*)surf->pixels + y * surf->pitch;

		for (int x = 0; x < surf->w; ++x)
			// TODO stub
			row[x] = SDL_rand(256);
	}
}

enum cmd_opcode {
	kOP_blockfill = 0x07,
	kOP_eol = 0x0f,
};

static bool parse_frame_rows(SDL_Surface *surf, const SlpFrameRowEdge *edges, MemView *mv_cmd)
{
	bool rectangular = true;
	size_t cmdpos = 0;

	for (int y = 0; y < surf->h; ++y) {
		Uint8 *row = (Uint8*)surf->pixels + y * surf->pitch;
		SlpFrameRowEdge edge;
		const SlpFrameRowEdge *from = &edges[y];

		edge.left_space = SDL_Swap16LE(from->left_space);
		edge.right_space = SDL_Swap16LE(from->right_space);

		if (edge.left_space == invalid_edge || edge.right_space == invalid_edge) {
			// TODO register mask
			rectangular = false;
			continue;
		}

		int line_size = surf->w - edge.left_space - edge.right_space;
		if (line_size < surf->w)
			rectangular = false;

#if 0
		// fill row with garbage so any funny bytes will be visible immediately
		for (int x = edge.left_space, w = x + line_size; x < w; ++x)
			row[x] = SDL_rand(256);
#endif

		for (int i = edge.left_space, x = i, w = x + line_size; i <= w; ++i, ++cmdpos) {
			uint8_t val, *cmd = MemView_offset(mv_cmd, cmdpos, 1);
			if (!cmd)
				break;

			unsigned bc = cmd[0], nibble = bc >> 4, cmdlen = nibble ? 2 : 3, count;

			switch (bc & 0xf) {
			case kOP_blockfill:
				if (cmdlen > mv_cmd->size - cmdpos) {
					fprintf(stderr, "%s: bad block fill %X at %d,%d\n", __func__, bc, x, y);
					goto next_line;
				}

				count = nibble ? nibble : cmd[1];
				val = cmd[cmdlen - 1];

				memset(row + x, val, count);
				x += count;

				cmdpos += cmdlen - 1;
				break;
			case kOP_eol:
next_line:
				i = w;
				continue;
			default:
				fprintf(stderr, "%s: unsupported bc %X at %d,%d\n", __func__, bc, x, y);
				goto next_line;
			}
		}
	}

fail_eof:
	return rectangular;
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
		hdr.frame_count = SDL_Swap32LE(from->frame_count);
		memcpy(hdr.comment, from->comment, 24);

		mv = MemView_right(&mv, sizeof(hdr));
	}
	// parse frames
	{
		if (hdr.frame_count <= 0)
			return true; // DONE

		SlpFrame *from = MemView_offset(&mv, 0, hdr.frame_count * sizeof *from);
		SlpFrame *frames = malloc(hdr.frame_count * sizeof * frames);

		if (!from || !frames)
			return false; // unexpected EOF or out of memory

		for (int32_t i = 0; i < hdr.frame_count; ++i)
			frames[i] = letoh_SlpFrame(&from[i]);

		// second pass
		for (int32_t i = 0; i < hdr.frame_count; ++i) {
			SlpFrame *f = &frames[i];
			SDL_Surface *surf;
			if (f->width <= 0 || f->height <= 0 ||
				!(surf = SDL_CreateSurface(f->width, f->height, SDL_PIXELFORMAT_INDEX8)))
			{
				continue;
			}

			if (!SDL_LockSurface(surf))
				goto surf_end;

			fill_surface_with_random_pixels(surf);

			//MemView f_mv = MemView_right(&res->mv, f->outline_table_offset);
			SlpFrameRowEdge *edges = MemView_offset(&res->mv, f->outline_table_offset, surf->h * sizeof *edges);
			MemView cmd = MemView_right(&res->mv, f->cmd_table_offset + f->height * sizeof *edges);

			if (!edges || !cmd.size)
				goto surf_end;

			bool rectangular = parse_frame_rows(surf, edges, &cmd);

			SDL_UnlockSurface(surf);

			// TODO parse other images
			hdr.frame_count = 1;
			res->data.slp = surf;
			break;
surf_end:
			SDL_DestroySurface(surf);
		}

		free(frames);
	}

	// TODO stub
	return true;
}