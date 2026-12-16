enum {
	MENU_H = 18,
	CELL_SZ = 16,
	SMILEY_SZ = 26,
	LED_W = 41,
	LED_H = 25
};

enum {
	MENU_ACT_NONE = 0,
	MENU_ACT_NEW = 1,
	MENU_ACT_BEGINNER = 2,
	MENU_ACT_INTERMEDIATE = 3,
	MENU_ACT_EXPERT = 4,
	MENU_ACT_MARKS = 5,
	MENU_ACT_EXIT = 6
};

struct ui_state {
	int pressed_x;
	int pressed_y;
	int chord_down;
	int smiley_down;
	int menu_open;
	int menu_hover;
};

int render_win_w(const struct board *b);
int render_win_h(const struct board *b);
void render_board(uint32_t *fb, int stride, const struct board *b, const struct ui_state *ui);
int render_hit_smiley(const struct board *b, int px, int py);
int render_hit_cell(const struct board *b, int px, int py, int *cx, int *cy);
int render_hit_menu_bar(int px, int py);
int render_hit_menu_item(int px, int py);
