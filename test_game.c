#define _GNU_SOURCE
#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>

#include "game.h"

static void
test_init_and_first_click_safe(void)
{
	struct board b;
	int i;

	srand(1);
	for (i = 0; i < 20; i++) {
		board_init(&b, DIFF_BEGINNER, 0);
		assert(b.w == 8 && b.h == 8 && b.mines == 10);
		assert(b.state == STATE_READY);
		board_reveal(&b, 3, 4);
		assert(b.state == STATE_PLAYING || b.state == STATE_WON);
		assert(!board_cell(&b, 3, 4)->mine);
	}
}

static void
test_flags_and_marks(void)
{
	struct board b;

	board_init(&b, DIFF_BEGINNER, 1);
	assert(board_mines_left(&b) == 10);
	board_toggle_flag(&b, 0, 0);
	assert(board_cell(&b, 0, 0)->state == CELL_FLAGGED);
	assert(board_mines_left(&b) == 9);
	board_toggle_flag(&b, 0, 0);
	assert(board_cell(&b, 0, 0)->state == CELL_QUESTION);
	assert(board_mines_left(&b) == 10);
	board_toggle_flag(&b, 0, 0);
	assert(board_cell(&b, 0, 0)->state == CELL_HIDDEN);
	board_init(&b, DIFF_BEGINNER, 0);
	board_toggle_flag(&b, 1, 1);
	board_toggle_flag(&b, 1, 1);
	assert(board_cell(&b, 1, 1)->state == CELL_HIDDEN);
}

static void
test_flood_and_win(void)
{
	struct board b;

	board_init(&b, DIFF_BEGINNER, 0);
	b.mines = 1;
	b.cells[0].mine = 1;
	b.cells[1].adj = 1;
	b.cells[8].adj = 1;
	b.cells[9].adj = 1;
	b.state = STATE_PLAYING;
	board_reveal(&b, 7, 7);
	assert(b.state == STATE_WON);
	assert(b.revealed == 63);
	assert(board_cell(&b, 0, 0)->state == CELL_FLAGGED);
	assert(board_mines_left(&b) == 0);
}

static void
test_chord_reveal_and_loss(void)
{
	struct board b;

	board_init(&b, DIFF_BEGINNER, 0);
	b.mines = 1;
	b.cells[0].mine = 1;
	b.cells[1].adj = 1;
	b.cells[8].adj = 1;
	b.cells[9].adj = 1;
	b.state = STATE_PLAYING;
	board_reveal(&b, 1, 1);
	assert(board_cell(&b, 1, 1)->state == CELL_REVEALED);
	board_toggle_flag(&b, 0, 0);
	board_chord(&b, 1, 1);
	assert(b.state == STATE_WON);

	board_init(&b, DIFF_BEGINNER, 0);
	b.mines = 1;
	b.cells[0].mine = 1;
	b.cells[1].adj = 1;
	b.cells[8].adj = 1;
	b.cells[9].adj = 1;
	b.state = STATE_PLAYING;
	board_reveal(&b, 1, 1);
	board_toggle_flag(&b, 1, 0);
	board_chord(&b, 1, 1);
	assert(b.state == STATE_LOST);
	assert(board_cell(&b, 0, 0)->hit == 1);
}

int
main(void)
{
	test_init_and_first_click_safe();
	test_flags_and_marks();
	test_flood_and_win();
	test_chord_reveal_and_loss();
	printf("all tests passed\n");
	return 0;
}
