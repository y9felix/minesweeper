#define _GNU_SOURCE
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "game.h"

struct diff_spec {
	int w;
	int h;
	int mines;
};

static const struct diff_spec diff_table[] = {
	{ 8, 8, 10 },
	{ 16, 16, 40 },
	{ 30, 16, 99 }
};

static struct cell *
cell_at(struct board *b, int x, int y)
{
	return &b->cells[y * b->w + x];
}

static int
count_adj_mines(const struct board *b, int x, int y)
{
	int i;
	int nx;
	int ny;
	int count;

	count = 0;
	for (i = 0; i < 9; i++) {
		if (i == 4)
			continue;
		nx = x + (i % 3) - 1;
		ny = y + (i / 3) - 1;
		if (board_in_bounds(b, nx, ny) && b->cells[ny * b->w + nx].mine)
			count++;
	}
	return count;
}

static void
place_mines(struct board *b, int safe_x, int safe_y)
{
	int total;
	int placed;
	int idx;
	int x;
	int y;

	total = b->w * b->h;
	placed = 0;
	while (placed < b->mines) {
		idx = rand() % total;
		x = idx % b->w;
		y = idx / b->w;
		if (x == safe_x && y == safe_y)
			continue;
		if (b->cells[idx].mine)
			continue;
		b->cells[idx].mine = 1;
		placed++;
	}
	for (y = 0; y < b->h; y++) {
		for (x = 0; x < b->w; x++)
			cell_at(b, x, y)->adj = (uint8_t)count_adj_mines(b, x, y);
	}
}

static void
flag_all_mines(struct board *b)
{
	int i;
	int total;

	total = b->w * b->h;
	for (i = 0; i < total; i++) {
		if (b->cells[i].mine && b->cells[i].state != CELL_FLAGGED) {
			b->cells[i].state = CELL_FLAGGED;
			b->flags++;
		}
	}
}

static void
check_win(struct board *b)
{
	int safe_cells;

	safe_cells = b->w * b->h - b->mines;
	if (b->revealed == safe_cells) {
		b->state = STATE_WON;
		flag_all_mines(b);
	}
}

static void
reveal_all_mines(struct board *b)
{
	int i;
	int total;

	total = b->w * b->h;
	for (i = 0; i < total; i++) {
		if (b->cells[i].mine && b->cells[i].state != CELL_FLAGGED)
			b->cells[i].state = CELL_REVEALED;
	}
}

static void
flood_step(struct board *b, int cur, int *queue, int *tail)
{
	int i;
	int nx;
	int ny;
	struct cell *c;

	for (i = 0; i < 9; i++) {
		if (i == 4)
			continue;
		nx = (cur % b->w) + (i % 3) - 1;
		ny = (cur / b->w) + (i / 3) - 1;
		if (!board_in_bounds(b, nx, ny))
			continue;
		c = cell_at(b, nx, ny);
		if (c->state != CELL_HIDDEN && c->state != CELL_QUESTION)
			continue;
		c->state = CELL_REVEALED;
		b->revealed++;
		if (c->adj == 0)
			queue[(*tail)++] = ny * b->w + nx;
	}
}

static void
flood_reveal(struct board *b, int start_x, int start_y)
{
	int queue[MAX_CELLS];
	int head;
	int tail;
	struct cell *c;

	head = 0;
	tail = 0;
	c = cell_at(b, start_x, start_y);
	c->state = CELL_REVEALED;
	b->revealed++;
	if (c->adj == 0)
		queue[tail++] = start_y * b->w + start_x;
	while (head < tail)
		flood_step(b, queue[head++], queue, &tail);
}

static int
count_adj_flags(const struct board *b, int x, int y)
{
	int i;
	int nx;
	int ny;
	int count;

	count = 0;
	for (i = 0; i < 9; i++) {
		if (i == 4)
			continue;
		nx = x + (i % 3) - 1;
		ny = y + (i / 3) - 1;
		if (board_in_bounds(b, nx, ny) && b->cells[ny * b->w + nx].state == CELL_FLAGGED)
			count++;
	}
	return count;
}

void
board_init(struct board *b, int difficulty, int marks_enabled)
{
	if (difficulty < DIFF_BEGINNER || difficulty > DIFF_EXPERT)
		difficulty = DIFF_BEGINNER;
	b->difficulty = difficulty;
	b->marks_enabled = marks_enabled ? 1 : 0;
	b->w = diff_table[difficulty].w;
	b->h = diff_table[difficulty].h;
	b->mines = diff_table[difficulty].mines;
	board_reset(b);
}

void
board_reset(struct board *b)
{
	b->flags = 0;
	b->revealed = 0;
	b->state = STATE_READY;
	b->elapsed = 0;
	memset(b->cells, 0, sizeof(b->cells));
}

int
board_in_bounds(const struct board *b, int x, int y)
{
	return x >= 0 && x < b->w && y >= 0 && y < b->h;
}

const struct cell *
board_cell(const struct board *b, int x, int y)
{
	return &b->cells[y * b->w + x];
}

void
board_reveal(struct board *b, int x, int y)
{
	struct cell *c;

	if (!board_in_bounds(b, x, y))
		return;
	if (b->state == STATE_WON || b->state == STATE_LOST)
		return;
	c = cell_at(b, x, y);
	if (c->state == CELL_REVEALED || c->state == CELL_FLAGGED)
		return;
	if (b->state == STATE_READY) {
		place_mines(b, x, y);
		b->state = STATE_PLAYING;
	}
	if (c->mine) {
		c->hit = 1;
		c->state = CELL_REVEALED;
		b->state = STATE_LOST;
		reveal_all_mines(b);
		return;
	}
	flood_reveal(b, x, y);
	check_win(b);
}

void
board_toggle_flag(struct board *b, int x, int y)
{
	struct cell *c;

	if (!board_in_bounds(b, x, y))
		return;
	if (b->state == STATE_WON || b->state == STATE_LOST)
		return;
	c = cell_at(b, x, y);
	if (c->state == CELL_REVEALED)
		return;
	if (c->state == CELL_HIDDEN) {
		c->state = CELL_FLAGGED;
		b->flags++;
	} else if (c->state == CELL_FLAGGED) {
		b->flags--;
		c->state = b->marks_enabled ? CELL_QUESTION : CELL_HIDDEN;
	} else if (c->state == CELL_QUESTION) {
		c->state = CELL_HIDDEN;
	}
}

void
board_chord(struct board *b, int x, int y)
{
	struct cell *c;
	int i;
	int nx;
	int ny;
	int hit_mine;

	if (!board_in_bounds(b, x, y))
		return;
	if (b->state != STATE_PLAYING)
		return;
	c = cell_at(b, x, y);
	if (c->state != CELL_REVEALED || c->adj == 0)
		return;
	if (count_adj_flags(b, x, y) != c->adj)
		return;
	hit_mine = 0;
	for (i = 0; i < 9; i++) {
		if (i == 4)
			continue;
		nx = x + (i % 3) - 1;
		ny = y + (i / 3) - 1;
		if (!board_in_bounds(b, nx, ny))
			continue;
		c = cell_at(b, nx, ny);
		if (c->state != CELL_HIDDEN && c->state != CELL_QUESTION)
			continue;
		if (c->mine) {
			c->hit = 1;
			c->state = CELL_REVEALED;
			hit_mine = 1;
		} else {
			flood_reveal(b, nx, ny);
		}
	}
	if (hit_mine) {
		b->state = STATE_LOST;
		reveal_all_mines(b);
	} else {
		check_win(b);
	}
}

int
board_mines_left(const struct board *b)
{
	return b->mines - b->flags;
}
