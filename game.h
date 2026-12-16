enum {
	MAX_W = 30,
	MAX_H = 24,
	MAX_CELLS = MAX_W * MAX_H
};

enum {
	DIFF_BEGINNER = 0,
	DIFF_INTERMEDIATE = 1,
	DIFF_EXPERT = 2
};

enum {
	STATE_READY = 0,
	STATE_PLAYING = 1,
	STATE_WON = 2,
	STATE_LOST = 3
};

enum {
	CELL_HIDDEN = 0,
	CELL_REVEALED = 1,
	CELL_FLAGGED = 2,
	CELL_QUESTION = 3
};

struct cell {
	uint8_t state;
	uint8_t mine;
	uint8_t adj;
	uint8_t hit;
};

struct board {
	int w;
	int h;
	int mines;
	int flags;
	int revealed;
	int state;
	int difficulty;
	int marks_enabled;
	int elapsed;
	struct cell cells[MAX_CELLS];
};

void board_init(struct board *b, int difficulty, int marks_enabled);
void board_reset(struct board *b);
int board_in_bounds(const struct board *b, int x, int y);
const struct cell *board_cell(const struct board *b, int x, int y);
void board_reveal(struct board *b, int x, int y);
void board_toggle_flag(struct board *b, int x, int y);
void board_chord(struct board *b, int x, int y);
int board_mines_left(const struct board *b);
