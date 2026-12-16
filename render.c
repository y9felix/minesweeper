#define _GNU_SOURCE
#include <stdint.h>
#include <string.h>

#include "game.h"
#include "render.h"

#define COL_BG     0xFFC0C0C0U
#define COL_WHITE  0xFFFFFFFFU
#define COL_DGRAY  0xFF808080U
#define COL_BLACK  0xFF000000U
#define COL_RED    0xFFFF0000U
#define COL_DRED   0xFF400000U
#define COL_MAROON 0xFF800000U
#define COL_BLUE   0xFF0000FFU
#define COL_GREEN  0xFF008000U
#define COL_DBLUE  0xFF000080U
#define COL_TEAL   0xFF008080U
#define COL_YELLOW 0xFFFFFF00U

enum {
	BORDER_OUT = 3,
	PAD = 6,
	HDR_H = 37,
	BORDER_IN = 3,
	DROP_X = 2,
	DROP_Y = 17,
	DROP_W = 116,
	ITEM_H = 14,
	SEP_H = 5
};

struct menu_entry {
	const char *label;
	int action;
	int sep;
};

static const struct menu_entry menu_entries[] = {
	{ "New         F2", MENU_ACT_NEW, 0 },
	{ NULL, MENU_ACT_NONE, 1 },
	{ "Beginner", MENU_ACT_BEGINNER, 0 },
	{ "Intermediate", MENU_ACT_INTERMEDIATE, 0 },
	{ "Expert", MENU_ACT_EXPERT, 0 },
	{ NULL, MENU_ACT_NONE, 1 },
	{ "Marks (?)", MENU_ACT_MARKS, 0 },
	{ NULL, MENU_ACT_NONE, 1 },
	{ "Exit", MENU_ACT_EXIT, 0 }
};

static const uint8_t seg_mask[12] = {
	0x3F, 0x06, 0x5B, 0x4F, 0x66, 0x6D,
	0x7D, 0x07, 0x7F, 0x6F, 0x40, 0x00
};

static const uint32_t num_colors[9] = {
	COL_BG, COL_BLUE, COL_GREEN, COL_RED, COL_DBLUE,
	COL_MAROON, COL_TEAL, COL_BLACK, COL_DGRAY
};

static const uint16_t num_glyphs[8][12] = {
	{
		0x0180, 0x0380, 0x0780, 0x0180, 0x0180, 0x0180,
		0x0180, 0x0180, 0x0180, 0x07E0, 0x07E0, 0x0000
	},
	{
		0x07E0, 0x0FF0, 0x0C30, 0x0030, 0x0060, 0x01C0,
		0x0380, 0x0600, 0x0C00, 0x0FF0, 0x0FF0, 0x0000
	},
	{
		0x07E0, 0x0FF0, 0x0C30, 0x0030, 0x03E0, 0x03E0,
		0x0030, 0x0030, 0x0C30, 0x0FF0, 0x07E0, 0x0000
	},
	{
		0x0C30, 0x0C30, 0x0C30, 0x0C30, 0x0FF0, 0x0FF0,
		0x0030, 0x0030, 0x0030, 0x0030, 0x0030, 0x0000
	},
	{
		0x0FF0, 0x0FF0, 0x0C00, 0x0C00, 0x0FE0, 0x0FF0,
		0x0030, 0x0030, 0x0C30, 0x0FF0, 0x07E0, 0x0000
	},
	{
		0x07E0, 0x0FF0, 0x0C30, 0x0C00, 0x0FE0, 0x0FF0,
		0x0C30, 0x0C30, 0x0C30, 0x0FF0, 0x07E0, 0x0000
	},
	{
		0x0FF0, 0x0FF0, 0x0030, 0x0060, 0x00C0, 0x0180,
		0x0180, 0x0180, 0x0180, 0x0180, 0x0180, 0x0000
	},
	{
		0x07E0, 0x0FF0, 0x0C30, 0x0C30, 0x07E0, 0x07E0,
		0x0C30, 0x0C30, 0x0C30, 0x0FF0, 0x07E0, 0x0000
	}
};

static const uint16_t mine_bmp[16] = {
	0x0000, 0x0080, 0x0080, 0x0888, 0x07F0, 0x07F0, 0x0FF8, 0x1FF8,
	0x3FFC, 0x1FF8, 0x0FF8, 0x07F0, 0x07F0, 0x0888, 0x0080, 0x0080
};

static const uint8_t font5x7[96][5] = {
	{ 0x00, 0x00, 0x00, 0x00, 0x00 },
	{ 0x00, 0x00, 0x5F, 0x00, 0x00 },
	{ 0x00, 0x07, 0x00, 0x07, 0x00 },
	{ 0x14, 0x7F, 0x14, 0x7F, 0x14 },
	{ 0x24, 0x2A, 0x7F, 0x2A, 0x12 },
	{ 0x23, 0x13, 0x08, 0x64, 0x62 },
	{ 0x36, 0x49, 0x55, 0x22, 0x50 },
	{ 0x00, 0x05, 0x03, 0x00, 0x00 },
	{ 0x00, 0x1C, 0x22, 0x41, 0x00 },
	{ 0x00, 0x41, 0x22, 0x1C, 0x00 },
	{ 0x14, 0x08, 0x3E, 0x08, 0x14 },
	{ 0x08, 0x08, 0x3E, 0x08, 0x08 },
	{ 0x00, 0x50, 0x30, 0x00, 0x00 },
	{ 0x08, 0x08, 0x08, 0x08, 0x08 },
	{ 0x00, 0x60, 0x60, 0x00, 0x00 },
	{ 0x20, 0x10, 0x08, 0x04, 0x02 },
	{ 0x3E, 0x51, 0x49, 0x45, 0x3E },
	{ 0x00, 0x42, 0x7F, 0x40, 0x00 },
	{ 0x42, 0x61, 0x51, 0x49, 0x46 },
	{ 0x21, 0x41, 0x45, 0x4B, 0x31 },
	{ 0x18, 0x14, 0x12, 0x7F, 0x10 },
	{ 0x27, 0x45, 0x45, 0x45, 0x39 },
	{ 0x3C, 0x4A, 0x49, 0x49, 0x30 },
	{ 0x01, 0x71, 0x09, 0x05, 0x03 },
	{ 0x36, 0x49, 0x49, 0x49, 0x36 },
	{ 0x06, 0x49, 0x49, 0x29, 0x1E },
	{ 0x00, 0x36, 0x36, 0x00, 0x00 },
	{ 0x00, 0x56, 0x36, 0x00, 0x00 },
	{ 0x08, 0x14, 0x22, 0x41, 0x00 },
	{ 0x14, 0x14, 0x14, 0x14, 0x14 },
	{ 0x00, 0x41, 0x22, 0x14, 0x08 },
	{ 0x02, 0x01, 0x51, 0x09, 0x06 },
	{ 0x32, 0x49, 0x79, 0x41, 0x3E },
	{ 0x7E, 0x11, 0x11, 0x11, 0x7E },
	{ 0x7F, 0x49, 0x49, 0x49, 0x36 },
	{ 0x3E, 0x41, 0x41, 0x41, 0x22 },
	{ 0x7F, 0x41, 0x41, 0x22, 0x1C },
	{ 0x7F, 0x49, 0x49, 0x49, 0x41 },
	{ 0x7F, 0x09, 0x09, 0x09, 0x01 },
	{ 0x3E, 0x41, 0x49, 0x49, 0x7A },
	{ 0x7F, 0x08, 0x08, 0x08, 0x7F },
	{ 0x00, 0x41, 0x7F, 0x41, 0x00 },
	{ 0x20, 0x40, 0x41, 0x3F, 0x01 },
	{ 0x7F, 0x08, 0x14, 0x22, 0x41 },
	{ 0x7F, 0x40, 0x40, 0x40, 0x40 },
	{ 0x7F, 0x02, 0x0C, 0x02, 0x7F },
	{ 0x7F, 0x04, 0x08, 0x10, 0x7F },
	{ 0x3E, 0x41, 0x41, 0x41, 0x3E },
	{ 0x7F, 0x09, 0x09, 0x09, 0x06 },
	{ 0x3E, 0x41, 0x51, 0x21, 0x5E },
	{ 0x7F, 0x09, 0x19, 0x29, 0x46 },
	{ 0x46, 0x49, 0x49, 0x49, 0x31 },
	{ 0x01, 0x01, 0x7F, 0x01, 0x01 },
	{ 0x3F, 0x40, 0x40, 0x40, 0x3F },
	{ 0x1F, 0x20, 0x40, 0x20, 0x1F },
	{ 0x3F, 0x40, 0x38, 0x40, 0x3F },
	{ 0x63, 0x14, 0x08, 0x14, 0x63 },
	{ 0x07, 0x08, 0x70, 0x08, 0x07 },
	{ 0x61, 0x51, 0x49, 0x45, 0x43 },
	{ 0x00, 0x7F, 0x41, 0x41, 0x00 },
	{ 0x02, 0x04, 0x08, 0x10, 0x20 },
	{ 0x00, 0x41, 0x41, 0x7F, 0x00 },
	{ 0x04, 0x02, 0x01, 0x02, 0x04 },
	{ 0x40, 0x40, 0x40, 0x40, 0x40 },
	{ 0x00, 0x01, 0x02, 0x04, 0x00 },
	{ 0x20, 0x54, 0x54, 0x54, 0x78 },
	{ 0x7F, 0x48, 0x44, 0x44, 0x38 },
	{ 0x38, 0x44, 0x44, 0x44, 0x20 },
	{ 0x38, 0x44, 0x44, 0x48, 0x7F },
	{ 0x38, 0x54, 0x54, 0x54, 0x18 },
	{ 0x08, 0x7E, 0x09, 0x01, 0x02 },
	{ 0x0C, 0x52, 0x52, 0x52, 0x3E },
	{ 0x7F, 0x08, 0x04, 0x04, 0x78 },
	{ 0x00, 0x44, 0x7D, 0x40, 0x00 },
	{ 0x20, 0x40, 0x44, 0x3D, 0x00 },
	{ 0x7F, 0x10, 0x28, 0x44, 0x00 },
	{ 0x00, 0x41, 0x7F, 0x40, 0x00 },
	{ 0x7C, 0x04, 0x18, 0x04, 0x78 },
	{ 0x7C, 0x08, 0x04, 0x04, 0x78 },
	{ 0x38, 0x44, 0x44, 0x44, 0x38 },
	{ 0x7C, 0x14, 0x14, 0x14, 0x08 },
	{ 0x08, 0x14, 0x14, 0x18, 0x7C },
	{ 0x7C, 0x08, 0x04, 0x04, 0x08 },
	{ 0x48, 0x54, 0x54, 0x54, 0x20 },
	{ 0x04, 0x3F, 0x44, 0x40, 0x20 },
	{ 0x3C, 0x40, 0x40, 0x20, 0x7C },
	{ 0x1C, 0x20, 0x40, 0x20, 0x1C },
	{ 0x3C, 0x40, 0x30, 0x40, 0x3C },
	{ 0x44, 0x28, 0x10, 0x28, 0x44 },
	{ 0x0C, 0x50, 0x50, 0x50, 0x3C },
	{ 0x44, 0x64, 0x54, 0x4C, 0x44 },
	{ 0x00, 0x08, 0x36, 0x41, 0x00 },
	{ 0x00, 0x00, 0x7F, 0x00, 0x00 },
	{ 0x00, 0x41, 0x36, 0x08, 0x00 },
	{ 0x10, 0x08, 0x08, 0x10, 0x08 },
	{ 0x00, 0x00, 0x00, 0x00, 0x00 }
};

static void
put_px(uint32_t *fb, int stride, int x, int y, uint32_t col)
{
	fb[y * stride + x] = col;
}

static void
fill_rect(uint32_t *fb, int stride, int x, int y, int w, int h, uint32_t col)
{
	int rx;
	int ry;

	for (ry = 0; ry < h; ry++) {
		for (rx = 0; rx < w; rx++)
			put_px(fb, stride, x + rx, y + ry, col);
	}
}

static void
draw_bevel(uint32_t *fb, int stride, int x, int y, int w, int h, int thick, int raised)
{
	uint32_t tl;
	uint32_t br;
	int i;

	tl = raised ? COL_WHITE : COL_DGRAY;
	br = raised ? COL_DGRAY : COL_WHITE;
	for (i = 0; i < thick; i++) {
		fill_rect(fb, stride, x + i, y + i, w - 2 * i - 1, 1, tl);
		fill_rect(fb, stride, x + i, y + i, 1, h - 2 * i - 1, tl);
		fill_rect(fb, stride, x + i + 1, y + h - 1 - i, w - 2 * i - 1, 1, br);
		fill_rect(fb, stride, x + w - 1 - i, y + i + 1, 1, h - 2 * i - 1, br);
	}
}

static void
draw_char(uint32_t *fb, int stride, int x, int y, char ch, uint32_t col)
{
	int i;
	int c;
	int r;
	uint8_t bits;

	if (ch < 32 || ch > 126)
		ch = ' ';
	for (i = 0; i < 5 * 7; i++) {
		c = i / 7;
		r = i % 7;
		bits = font5x7[ch - 32][c];
		if (bits & (1 << r))
			put_px(fb, stride, x + c, y + r, col);
	}
}

static void
draw_text(uint32_t *fb, int stride, int x, int y, const char *s, uint32_t col)
{
	while (*s) {
		draw_char(fb, stride, x, y, *s, col);
		x += 6;
		s++;
	}
}

static void
draw_led_digit(uint32_t *fb, int stride, int x, int y, int code)
{
	uint8_t m;
	uint32_t c;

	m = seg_mask[code];
	c = (m & 0x01) ? COL_RED : COL_DRED;
	fill_rect(fb, stride, x + 2, y + 1, 7, 2, c);
	c = (m & 0x02) ? COL_RED : COL_DRED;
	fill_rect(fb, stride, x + 9, y + 3, 2, 6, c);
	c = (m & 0x04) ? COL_RED : COL_DRED;
	fill_rect(fb, stride, x + 9, y + 12, 2, 6, c);
	c = (m & 0x08) ? COL_RED : COL_DRED;
	fill_rect(fb, stride, x + 2, y + 18, 7, 2, c);
	c = (m & 0x10) ? COL_RED : COL_DRED;
	fill_rect(fb, stride, x + 0, y + 12, 2, 6, c);
	c = (m & 0x20) ? COL_RED : COL_DRED;
	fill_rect(fb, stride, x + 0, y + 3, 2, 6, c);
	c = (m & 0x40) ? COL_RED : COL_DRED;
	fill_rect(fb, stride, x + 2, y + 9, 7, 2, c);
}

static void
draw_led_counter(uint32_t *fb, int stride, int x, int y, int val)
{
	int d[3];
	int neg;

	draw_bevel(fb, stride, x, y, LED_W, LED_H, 1, 0);
	fill_rect(fb, stride, x + 1, y + 1, LED_W - 2, LED_H - 2, COL_BLACK);
	if (val > 999)
		val = 999;
	if (val < -99)
		val = -99;
	neg = val < 0;
	if (neg)
		val = -val;
	d[2] = val % 10;
	d[1] = (val / 10) % 10;
	d[0] = neg ? 10 : (val / 100) % 10;
	draw_led_digit(fb, stride, x + 2, y + 2, d[0]);
	draw_led_digit(fb, stride, x + 15, y + 2, d[1]);
	draw_led_digit(fb, stride, x + 28, y + 2, d[2]);
}

static void
draw_smiley_face(uint32_t *fb, int stride, int x, int y, int mode)
{
	int i;
	int dx;
	int dy;
	int r2;

	for (i = 0; i < 15 * 15; i++) {
		dx = (i % 15) - 7;
		dy = (i / 15) - 7;
		r2 = dx * dx + dy * dy;
		if (r2 <= 52)
			put_px(fb, stride, x + dx, y + dy, COL_YELLOW);
		if (r2 > 42 && r2 <= 56)
			put_px(fb, stride, x + dx, y + dy, COL_BLACK);
	}
	if (mode == 2) {
		fill_rect(fb, stride, x - 5, y - 3, 4, 3, COL_BLACK);
		fill_rect(fb, stride, x + 2, y - 3, 4, 3, COL_BLACK);
		fill_rect(fb, stride, x - 1, y - 2, 3, 1, COL_BLACK);
		fill_rect(fb, stride, x - 3, y + 3, 7, 1, COL_BLACK);
		put_px(fb, stride, x - 4, y + 2, COL_BLACK);
		put_px(fb, stride, x + 4, y + 2, COL_BLACK);
	} else if (mode == 3) {
		put_px(fb, stride, x - 4, y - 3, COL_BLACK);
		put_px(fb, stride, x - 2, y - 3, COL_BLACK);
		put_px(fb, stride, x - 3, y - 2, COL_BLACK);
		put_px(fb, stride, x - 4, y - 1, COL_BLACK);
		put_px(fb, stride, x - 2, y - 1, COL_BLACK);
		put_px(fb, stride, x + 2, y - 3, COL_BLACK);
		put_px(fb, stride, x + 4, y - 3, COL_BLACK);
		put_px(fb, stride, x + 3, y - 2, COL_BLACK);
		put_px(fb, stride, x + 2, y - 1, COL_BLACK);
		put_px(fb, stride, x + 4, y - 1, COL_BLACK);
		fill_rect(fb, stride, x - 2, y + 2, 5, 1, COL_BLACK);
		put_px(fb, stride, x - 3, y + 3, COL_BLACK);
		put_px(fb, stride, x + 3, y + 3, COL_BLACK);
	} else if (mode == 1) {
		fill_rect(fb, stride, x - 3, y - 3, 2, 2, COL_BLACK);
		fill_rect(fb, stride, x + 2, y - 3, 2, 2, COL_BLACK);
		fill_rect(fb, stride, x - 1, y + 1, 3, 4, COL_BLACK);
	} else {
		fill_rect(fb, stride, x - 3, y - 3, 2, 2, COL_BLACK);
		fill_rect(fb, stride, x + 2, y - 3, 2, 2, COL_BLACK);
		fill_rect(fb, stride, x - 2, y + 3, 5, 1, COL_BLACK);
		put_px(fb, stride, x - 3, y + 2, COL_BLACK);
		put_px(fb, stride, x + 3, y + 2, COL_BLACK);
	}
}

static void
draw_smiley_btn(uint32_t *fb, int stride, const struct board *b, const struct ui_state *ui)
{
	int bx;
	int by;
	int mode;
	int off;

	bx = (render_win_w(b) - SMILEY_SZ) / 2;
	by = MENU_H + BORDER_OUT + PAD + 6;
	fill_rect(fb, stride, bx, by, SMILEY_SZ, SMILEY_SZ, COL_BLACK);
	fill_rect(fb, stride, bx + 1, by + 1, SMILEY_SZ - 2, SMILEY_SZ - 2, COL_BG);
	if (ui->smiley_down) {
		draw_bevel(fb, stride, bx + 1, by + 1, SMILEY_SZ - 2, SMILEY_SZ - 2, 1, 0);
		off = 1;
	} else {
		draw_bevel(fb, stride, bx + 1, by + 1, SMILEY_SZ - 2, SMILEY_SZ - 2, 2, 1);
		off = 0;
	}
	mode = 0;
	if (b->state == STATE_WON)
		mode = 2;
	else if (b->state == STATE_LOST)
		mode = 3;
	else if (ui->pressed_x >= 0 && !ui->smiley_down)
		mode = 1;
	draw_smiley_face(fb, stride, bx + 13 + off, by + 13 + off, mode);
}

static void
draw_flag(uint32_t *fb, int stride, int x, int y)
{
	fill_rect(fb, stride, x + 8, y + 3, 1, 9, COL_BLACK);
	fill_rect(fb, stride, x + 5, y + 11, 7, 2, COL_BLACK);
	fill_rect(fb, stride, x + 4, y + 12, 9, 1, COL_BLACK);
	fill_rect(fb, stride, x + 7, y + 3, 2, 5, COL_RED);
	fill_rect(fb, stride, x + 5, y + 4, 2, 3, COL_RED);
	put_px(fb, stride, x + 4, y + 5, COL_RED);
}

static void
draw_mine(uint32_t *fb, int stride, int x, int y, int cross)
{
	int i;
	int r;
	int c;

	for (i = 0; i < 16 * 16; i++) {
		r = i / 16;
		c = i % 16;
		if (mine_bmp[r] & (1 << (15 - c)))
			put_px(fb, stride, x + c, y + r, COL_BLACK);
	}
	fill_rect(fb, stride, x + 5, y + 6, 2, 2, COL_WHITE);
	if (cross) {
		for (r = 2; r < 14; r++) {
			put_px(fb, stride, x + r, y + r, COL_RED);
			put_px(fb, stride, x + r + 1, y + r, COL_RED);
			put_px(fb, stride, x + 15 - r, y + r, COL_RED);
			put_px(fb, stride, x + 14 - r, y + r, COL_RED);
		}
	}
}

static void
draw_number(uint32_t *fb, int stride, int x, int y, int num)
{
	int i;
	int r;
	int c;
	uint32_t col;

	if (num < 1 || num > 8)
		return;
	col = num_colors[num];
	for (i = 0; i < 12 * 16; i++) {
		r = i / 16;
		c = i % 16;
		if (num_glyphs[num - 1][r] & (1 << (15 - c)))
			put_px(fb, stride, x + c, y + 3 + r, col);
	}
}

static int
is_cell_depressed(const struct ui_state *ui, int cx, int cy)
{
	int dx;
	int dy;

	if (ui->pressed_x < 0)
		return 0;
	if (!ui->chord_down)
		return cx == ui->pressed_x && cy == ui->pressed_y;
	dx = cx - ui->pressed_x;
	dy = cy - ui->pressed_y;
	return dx >= -1 && dx <= 1 && dy >= -1 && dy <= 1;
}

static void
draw_cell(uint32_t *fb, int stride, const struct board *b, const struct ui_state *ui, int cx, int cy)
{
	const struct cell *c;
	int px;
	int py;
	int depressed;

	c = board_cell(b, cx, cy);
	px = BORDER_OUT + PAD + BORDER_IN + cx * CELL_SZ;
	py = MENU_H + BORDER_OUT + PAD + HDR_H + PAD + BORDER_IN + cy * CELL_SZ;
	if (b->state == STATE_LOST && c->state == CELL_FLAGGED && !c->mine) {
		fill_rect(fb, stride, px, py, CELL_SZ, CELL_SZ, COL_BG);
		fill_rect(fb, stride, px, py, CELL_SZ, 1, COL_DGRAY);
		fill_rect(fb, stride, px, py, 1, CELL_SZ, COL_DGRAY);
		draw_mine(fb, stride, px, py, 1);
		return;
	}
	if (c->state == CELL_REVEALED) {
		fill_rect(fb, stride, px, py, CELL_SZ, CELL_SZ, c->hit ? COL_RED : COL_BG);
		fill_rect(fb, stride, px, py, CELL_SZ, 1, COL_DGRAY);
		fill_rect(fb, stride, px, py, 1, CELL_SZ, COL_DGRAY);
		if (c->mine)
			draw_mine(fb, stride, px, py, 0);
		else
			draw_number(fb, stride, px, py, c->adj);
		return;
	}
	depressed = (c->state == CELL_HIDDEN || c->state == CELL_QUESTION) &&
	    is_cell_depressed(ui, cx, cy);
	fill_rect(fb, stride, px, py, CELL_SZ, CELL_SZ, COL_BG);
	if (depressed) {
		fill_rect(fb, stride, px, py, CELL_SZ, 1, COL_DGRAY);
		fill_rect(fb, stride, px, py, 1, CELL_SZ, COL_DGRAY);
		if (c->state == CELL_QUESTION)
			draw_char(fb, stride, px + 6, py + 5, '?', COL_BLACK);
		return;
	}
	draw_bevel(fb, stride, px, py, CELL_SZ, CELL_SZ, 2, 1);
	if (c->state == CELL_FLAGGED)
		draw_flag(fb, stride, px, py);
	else if (c->state == CELL_QUESTION)
		draw_char(fb, stride, px + 5, py + 4, '?', COL_BLACK);
}

static void
draw_checkmark(uint32_t *fb, int stride, int x, int y, uint32_t col)
{
	put_px(fb, stride, x + 0, y + 3, col);
	put_px(fb, stride, x + 1, y + 4, col);
	put_px(fb, stride, x + 2, y + 5, col);
	put_px(fb, stride, x + 3, y + 4, col);
	put_px(fb, stride, x + 4, y + 3, col);
	put_px(fb, stride, x + 5, y + 2, col);
	put_px(fb, stride, x + 6, y + 1, col);
}

static int
item_checked(const struct board *b, int action)
{
	if (action == MENU_ACT_BEGINNER)
		return b->difficulty == DIFF_BEGINNER;
	if (action == MENU_ACT_INTERMEDIATE)
		return b->difficulty == DIFF_INTERMEDIATE;
	if (action == MENU_ACT_EXPERT)
		return b->difficulty == DIFF_EXPERT;
	if (action == MENU_ACT_MARKS)
		return b->marks_enabled;
	return 0;
}

static void
draw_dropdown(uint32_t *fb, int stride, const struct board *b, const struct ui_state *ui)
{
	int n;
	int total_h;
	int i;
	int y;
	uint32_t bg;
	uint32_t fg;

	n = (int)(sizeof(menu_entries) / sizeof(menu_entries[0]));
	total_h = 4;
	for (i = 0; i < n; i++)
		total_h += menu_entries[i].sep ? SEP_H : ITEM_H;
	fill_rect(fb, stride, DROP_X, DROP_Y, DROP_W, total_h, COL_BLACK);
	fill_rect(fb, stride, DROP_X + 1, DROP_Y + 1, DROP_W - 2, total_h - 2, COL_WHITE);
	y = DROP_Y + 2;
	for (i = 0; i < n; i++) {
		if (menu_entries[i].sep) {
			fill_rect(fb, stride, DROP_X + 2, y + 2, DROP_W - 4, 1, COL_DGRAY);
			y += SEP_H;
			continue;
		}
		bg = (ui->menu_hover == menu_entries[i].action) ? COL_DBLUE : COL_WHITE;
		fg = (ui->menu_hover == menu_entries[i].action) ? COL_WHITE : COL_BLACK;
		fill_rect(fb, stride, DROP_X + 1, y, DROP_W - 2, ITEM_H, bg);
		if (item_checked(b, menu_entries[i].action))
			draw_checkmark(fb, stride, DROP_X + 5, y + 4, fg);
		draw_text(fb, stride, DROP_X + 15, y + 4, menu_entries[i].label, fg);
		y += ITEM_H;
	}
}

int
render_win_w(const struct board *b)
{
	return BORDER_OUT + PAD + BORDER_IN + b->w * CELL_SZ + BORDER_IN + PAD + BORDER_OUT;
}

int
render_win_h(const struct board *b)
{
	return MENU_H + BORDER_OUT + PAD + HDR_H + PAD + BORDER_IN +
	    b->h * CELL_SZ + BORDER_IN + PAD + BORDER_OUT;
}

void
render_board(uint32_t *fb, int stride, const struct board *b, const struct ui_state *ui)
{
	int ww;
	int wh;
	int hdr_w;
	int hdr_x;
	int hdr_y;
	int cx;
	int cy;

	ww = render_win_w(b);
	wh = render_win_h(b);
	fill_rect(fb, stride, 0, 0, ww, MENU_H - 1, COL_WHITE);
	fill_rect(fb, stride, 0, MENU_H - 1, ww, 1, COL_BLACK);
	if (ui->menu_open) {
		fill_rect(fb, stride, 2, 1, 32, MENU_H - 3, COL_DBLUE);
		draw_text(fb, stride, 6, 5, "Game", COL_WHITE);
	} else {
		draw_text(fb, stride, 6, 5, "Game", COL_BLACK);
	}
	fill_rect(fb, stride, 0, MENU_H, ww, wh - MENU_H, COL_BG);
	draw_bevel(fb, stride, 0, MENU_H, ww, wh - MENU_H, BORDER_OUT, 1);
	hdr_x = BORDER_OUT + PAD;
	hdr_y = MENU_H + BORDER_OUT + PAD;
	hdr_w = ww - 2 * (BORDER_OUT + PAD);
	draw_bevel(fb, stride, hdr_x, hdr_y, hdr_w, HDR_H, 2, 0);
	draw_led_counter(fb, stride, hdr_x + 6, hdr_y + 6, board_mines_left(b));
	draw_led_counter(fb, stride, hdr_x + hdr_w - 6 - LED_W, hdr_y + 6, b->elapsed);
	draw_smiley_btn(fb, stride, b, ui);
	draw_bevel(fb, stride, hdr_x, hdr_y + HDR_H + PAD,
	    b->w * CELL_SZ + 2 * BORDER_IN, b->h * CELL_SZ + 2 * BORDER_IN, BORDER_IN, 0);
	for (cy = 0; cy < b->h; cy++) {
		for (cx = 0; cx < b->w; cx++)
			draw_cell(fb, stride, b, ui, cx, cy);
	}
	if (ui->menu_open)
		draw_dropdown(fb, stride, b, ui);
}

int
render_hit_smiley(const struct board *b, int px, int py)
{
	int bx;
	int by;

	bx = (render_win_w(b) - SMILEY_SZ) / 2;
	by = MENU_H + BORDER_OUT + PAD + 6;
	return px >= bx && px < bx + SMILEY_SZ && py >= by && py < by + SMILEY_SZ;
}

int
render_hit_cell(const struct board *b, int px, int py, int *cx, int *cy)
{
	int ox;
	int oy;
	int gx;
	int gy;

	ox = BORDER_OUT + PAD + BORDER_IN;
	oy = MENU_H + BORDER_OUT + PAD + HDR_H + PAD + BORDER_IN;
	if (px < ox || py < oy)
		return 0;
	gx = (px - ox) / CELL_SZ;
	gy = (py - oy) / CELL_SZ;
	if (!board_in_bounds(b, gx, gy))
		return 0;
	*cx = gx;
	*cy = gy;
	return 1;
}

int
render_hit_menu_bar(int px, int py)
{
	return px >= 2 && px < 36 && py >= 0 && py < MENU_H;
}

int
render_hit_menu_item(int px, int py)
{
	int n;
	int i;
	int y;

	if (px < DROP_X + 1 || px >= DROP_X + DROP_W - 1)
		return MENU_ACT_NONE;
	n = (int)(sizeof(menu_entries) / sizeof(menu_entries[0]));
	y = DROP_Y + 2;
	for (i = 0; i < n; i++) {
		if (menu_entries[i].sep) {
			y += SEP_H;
			continue;
		}
		if (py >= y && py < y + ITEM_H)
			return menu_entries[i].action;
		y += ITEM_H;
	}
	return MENU_ACT_NONE;
}
