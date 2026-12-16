#define _GNU_SOURCE
#include <err.h>
#include <errno.h>
#include <linux/input-event-codes.h>
#include <poll.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <time.h>
#include <unistd.h>
#include <wayland-client.h>

#include "game.h"
#include "render.h"
#include "xdg-shell-client-protocol.h"

struct app {
	struct board board;
	struct ui_state ui;
	struct wl_display *dpy;
	struct wl_registry *reg;
	struct wl_compositor *comp;
	struct wl_shm *shm;
	struct wl_seat *seat;
	struct wl_pointer *ptr;
	struct wl_keyboard *kbd;
	struct wl_surface *surf;
	struct wl_buffer *buf;
	struct xdg_wm_base *wm;
	struct xdg_surface *xsurf;
	struct xdg_toplevel *top;
	uint32_t *fb;
	size_t fb_size;
	int scale;
	int ptr_x;
	int ptr_y;
	int lmb;
	int rmb;
	int mmb;
	int quit;
	int dirty;
	int configured;
	int buf_busy;
	uint64_t start_ms;
};

static void on_buffer_release(void *data, struct wl_buffer *buf);
static void on_ptr_enter(void *data, struct wl_pointer *ptr, uint32_t serial, struct wl_surface *surf, wl_fixed_t sx, wl_fixed_t sy);
static void on_ptr_leave(void *data, struct wl_pointer *ptr, uint32_t serial, struct wl_surface *surf);
static void on_ptr_motion(void *data, struct wl_pointer *ptr, uint32_t time, wl_fixed_t sx, wl_fixed_t sy);
static void on_ptr_button(void *data, struct wl_pointer *ptr, uint32_t serial, uint32_t time, uint32_t btn, uint32_t state);
static void on_ptr_axis(void *data, struct wl_pointer *ptr, uint32_t time, uint32_t axis, wl_fixed_t val);
static void on_kbd_keymap(void *data, struct wl_keyboard *kbd, uint32_t fmt, int32_t fd, uint32_t size);
static void on_kbd_enter(void *data, struct wl_keyboard *kbd, uint32_t serial, struct wl_surface *surf, struct wl_array *keys);
static void on_kbd_leave(void *data, struct wl_keyboard *kbd, uint32_t serial, struct wl_surface *surf);
static void on_kbd_key(void *data, struct wl_keyboard *kbd, uint32_t serial, uint32_t time, uint32_t key, uint32_t state);
static void on_kbd_modifiers(void *data, struct wl_keyboard *kbd, uint32_t serial, uint32_t dep, uint32_t lat, uint32_t lock, uint32_t grp);
static void on_seat_caps(void *data, struct wl_seat *seat, uint32_t caps);
static void on_wm_ping(void *data, struct xdg_wm_base *wm, uint32_t serial);
static void on_xsurf_configure(void *data, struct xdg_surface *xsurf, uint32_t serial);
static void on_top_configure(void *data, struct xdg_toplevel *top, int32_t w, int32_t h, struct wl_array *states);
static void on_top_close(void *data, struct xdg_toplevel *top);
static void on_reg_global(void *data, struct wl_registry *reg, uint32_t id, const char *iface, uint32_t ver);
static void on_reg_remove(void *data, struct wl_registry *reg, uint32_t id);

static const struct wl_buffer_listener buf_listener = {
	.release = on_buffer_release
};

static const struct wl_pointer_listener ptr_listener = {
	.enter = on_ptr_enter,
	.leave = on_ptr_leave,
	.motion = on_ptr_motion,
	.button = on_ptr_button,
	.axis = on_ptr_axis
};

static const struct wl_keyboard_listener kbd_listener = {
	.keymap = on_kbd_keymap,
	.enter = on_kbd_enter,
	.leave = on_kbd_leave,
	.key = on_kbd_key,
	.modifiers = on_kbd_modifiers
};

static const struct wl_seat_listener seat_listener = {
	.capabilities = on_seat_caps
};

static const struct xdg_wm_base_listener wm_listener = {
	.ping = on_wm_ping
};

static const struct xdg_surface_listener xsurf_listener = {
	.configure = on_xsurf_configure
};

static const struct xdg_toplevel_listener top_listener = {
	.configure = on_top_configure,
	.close = on_top_close
};

static const struct wl_registry_listener reg_listener = {
	.global = on_reg_global,
	.global_remove = on_reg_remove
};

static uint64_t
get_ticks_ms(void)
{
	struct timespec ts;

	clock_gettime(CLOCK_MONOTONIC, &ts);
	return (uint64_t)ts.tv_sec * 1000U + (uint64_t)ts.tv_nsec / 1000000U;
}

static int
parse_int_range(const char *s, int lo, int hi)
{
	char *end;
	long v;

	errno = 0;
	v = strtol(s, &end, 10);
	if (errno || *s == '\0' || *end != '\0' || v < lo || v > hi)
		errx(1, "invalid number: %s", s);
	return (int)v;
}

static void
usage(void)
{
	fprintf(stderr, "usage: %s [-hm] [-d 1|2|3] [-s 1..4]\n",
	    program_invocation_short_name);
	exit(1);
}

static void
destroy_buffer(struct app *a)
{
	if (a->buf) {
		wl_buffer_destroy(a->buf);
		a->buf = NULL;
	}
	if (a->fb) {
		munmap(a->fb, a->fb_size);
		a->fb = NULL;
		a->fb_size = 0;
	}
	a->buf_busy = 0;
}

static void
on_buffer_release(void *data, struct wl_buffer *buf)
{
	struct app *a;

	(void)buf;
	a = data;
	a->buf_busy = 0;
}

static void
update_window_size(struct app *a)
{
	int ww;
	int wh;

	ww = render_win_w(&a->board) * a->scale;
	wh = render_win_h(&a->board) * a->scale;
	if (a->top) {
		xdg_toplevel_set_min_size(a->top, ww, wh);
		xdg_toplevel_set_max_size(a->top, ww, wh);
	}
}

static void
rebuild_surface(struct app *a)
{
	int ww;
	int wh;
	int fd;
	size_t size;
	struct wl_shm_pool *pool;

	destroy_buffer(a);
	ww = render_win_w(&a->board) * a->scale;
	wh = render_win_h(&a->board) * a->scale;
	size = (size_t)ww * (size_t)wh * sizeof(*a->fb);
	if ((fd = memfd_create("minesweeper", MFD_CLOEXEC)) < 0)
		err(1, "memfd_create");
	if (ftruncate(fd, (off_t)size) < 0)
		err(1, "ftruncate");
	a->fb = mmap(NULL, size, PROT_READ | PROT_WRITE, MAP_SHARED, fd, 0);
	if (a->fb == MAP_FAILED)
		err(1, "mmap");
	a->fb_size = size;
	pool = wl_shm_create_pool(a->shm, fd, (int32_t)size);
	a->buf = wl_shm_pool_create_buffer(pool, 0, ww, wh,
	    ww * (int32_t)sizeof(*a->fb), WL_SHM_FORMAT_XRGB8888);
	wl_shm_pool_destroy(pool);
	close(fd);
	if (!a->buf)
		errx(1, "wl_shm_pool_create_buffer failed");
	wl_buffer_add_listener(a->buf, &buf_listener, a);
	update_window_size(a);
	a->dirty = 1;
}

static void
set_difficulty(struct app *a, int diff)
{
	board_init(&a->board, diff, a->board.marks_enabled);
	rebuild_surface(a);
}

static void
run_menu_action(struct app *a, int act)
{
	switch (act) {
	case MENU_ACT_NEW:
		board_reset(&a->board);
		break;
	case MENU_ACT_BEGINNER:
		set_difficulty(a, DIFF_BEGINNER);
		break;
	case MENU_ACT_INTERMEDIATE:
		set_difficulty(a, DIFF_INTERMEDIATE);
		break;
	case MENU_ACT_EXPERT:
		set_difficulty(a, DIFF_EXPERT);
		break;
	case MENU_ACT_MARKS:
		a->board.marks_enabled = !a->board.marks_enabled;
		break;
	case MENU_ACT_EXIT:
		a->quit = 1;
		break;
	default:
		break;
	}
	a->dirty = 1;
}

static void
clear_press(struct app *a)
{
	a->ui.pressed_x = -1;
	a->ui.pressed_y = -1;
	a->ui.chord_down = 0;
	a->ui.smiley_down = 0;
}

static void
handle_mouse_down(struct app *a, uint32_t btn)
{
	int px;
	int py;
	int cx;
	int cy;
	int act;

	px = a->ptr_x / a->scale;
	py = a->ptr_y / a->scale;
	if (btn == BTN_LEFT)
		a->lmb = 1;
	else if (btn == BTN_RIGHT)
		a->rmb = 1;
	else if (btn == BTN_MIDDLE)
		a->mmb = 1;
	a->dirty = 1;
	if (a->ui.menu_open) {
		act = render_hit_menu_item(px, py);
		a->ui.menu_open = 0;
		a->ui.menu_hover = MENU_ACT_NONE;
		if (act != MENU_ACT_NONE)
			run_menu_action(a, act);
		return;
	}
	if (btn == BTN_LEFT && render_hit_menu_bar(px, py)) {
		a->ui.menu_open = 1;
		a->ui.menu_hover = MENU_ACT_NONE;
		return;
	}
	if (btn == BTN_LEFT && render_hit_smiley(&a->board, px, py)) {
		a->ui.smiley_down = 1;
		return;
	}
	if (!render_hit_cell(&a->board, px, py, &cx, &cy))
		return;
	if (btn == BTN_RIGHT && !a->lmb) {
		board_toggle_flag(&a->board, cx, cy);
		return;
	}
	a->ui.pressed_x = cx;
	a->ui.pressed_y = cy;
	if (btn == BTN_MIDDLE || (a->lmb && a->rmb))
		a->ui.chord_down = 1;
}

static void
handle_mouse_motion(struct app *a)
{
	int px;
	int py;
	int cx;
	int cy;

	px = a->ptr_x / a->scale;
	py = a->ptr_y / a->scale;
	if (a->ui.menu_open) {
		a->ui.menu_hover = render_hit_menu_item(px, py);
		a->dirty = 1;
		return;
	}
	if (a->ui.smiley_down) {
		a->ui.smiley_down = render_hit_smiley(&a->board, px, py);
		a->dirty = 1;
		return;
	}
	if (!a->lmb && !a->mmb)
		return;
	if (render_hit_cell(&a->board, px, py, &cx, &cy)) {
		a->ui.pressed_x = cx;
		a->ui.pressed_y = cy;
	} else {
		a->ui.pressed_x = -1;
		a->ui.pressed_y = -1;
	}
	a->dirty = 1;
}

static void
handle_mouse_up(struct app *a, uint32_t btn)
{
	int px;
	int py;
	int prev_state;

	px = a->ptr_x / a->scale;
	py = a->ptr_y / a->scale;
	prev_state = a->board.state;
	if (btn == BTN_LEFT && a->ui.smiley_down) {
		if (render_hit_smiley(&a->board, px, py))
			board_reset(&a->board);
		clear_press(a);
	} else if (a->ui.chord_down && a->ui.pressed_x >= 0) {
		board_chord(&a->board, a->ui.pressed_x, a->ui.pressed_y);
		clear_press(a);
	} else if (btn == BTN_LEFT && a->ui.pressed_x >= 0) {
		board_reveal(&a->board, a->ui.pressed_x, a->ui.pressed_y);
		clear_press(a);
	}
	if (prev_state == STATE_READY && a->board.state == STATE_PLAYING)
		a->start_ms = get_ticks_ms();
	if (btn == BTN_LEFT)
		a->lmb = 0;
	else if (btn == BTN_RIGHT)
		a->rmb = 0;
	else if (btn == BTN_MIDDLE)
		a->mmb = 0;
	if (!a->lmb && !a->rmb && !a->mmb)
		clear_press(a);
	a->dirty = 1;
}

static void
set_scale(struct app *a, int delta)
{
	int next;

	next = a->scale + delta;
	if (next < 1 || next > 4)
		return;
	a->scale = next;
	rebuild_surface(a);
}

static void
handle_key(struct app *a, uint32_t key)
{
	switch (key) {
	case KEY_F2:
	case KEY_N:
	case KEY_R:
		board_reset(&a->board);
		break;
	case KEY_1:
		set_difficulty(a, DIFF_BEGINNER);
		break;
	case KEY_2:
		set_difficulty(a, DIFF_INTERMEDIATE);
		break;
	case KEY_3:
		set_difficulty(a, DIFF_EXPERT);
		break;
	case KEY_M:
		a->board.marks_enabled = !a->board.marks_enabled;
		break;
	case KEY_EQUAL:
	case KEY_KPPLUS:
		set_scale(a, 1);
		break;
	case KEY_MINUS:
	case KEY_KPMINUS:
		set_scale(a, -1);
		break;
	case KEY_ESC:
		if (a->ui.menu_open)
			a->ui.menu_open = 0;
		else
			a->quit = 1;
		break;
	case KEY_Q:
		a->quit = 1;
		break;
	default:
		return;
	}
	a->dirty = 1;
}

static void
on_ptr_enter(void *data, struct wl_pointer *ptr, uint32_t serial, struct wl_surface *surf, wl_fixed_t sx, wl_fixed_t sy)
{
	struct app *a;

	(void)ptr;
	(void)serial;
	(void)surf;
	a = data;
	a->ptr_x = wl_fixed_to_int(sx);
	a->ptr_y = wl_fixed_to_int(sy);
}

static void
on_ptr_leave(void *data, struct wl_pointer *ptr, uint32_t serial, struct wl_surface *surf)
{
	(void)data;
	(void)ptr;
	(void)serial;
	(void)surf;
}

static void
on_ptr_motion(void *data, struct wl_pointer *ptr, uint32_t time, wl_fixed_t sx, wl_fixed_t sy)
{
	struct app *a;

	(void)ptr;
	(void)time;
	a = data;
	a->ptr_x = wl_fixed_to_int(sx);
	a->ptr_y = wl_fixed_to_int(sy);
	handle_mouse_motion(a);
}

static void
on_ptr_button(void *data, struct wl_pointer *ptr, uint32_t serial, uint32_t time, uint32_t btn, uint32_t state)
{
	struct app *a;

	(void)ptr;
	(void)serial;
	(void)time;
	a = data;
	if (state == WL_POINTER_BUTTON_STATE_PRESSED)
		handle_mouse_down(a, btn);
	else
		handle_mouse_up(a, btn);
}

static void
on_ptr_axis(void *data, struct wl_pointer *ptr, uint32_t time, uint32_t axis, wl_fixed_t val)
{
	(void)data;
	(void)ptr;
	(void)time;
	(void)axis;
	(void)val;
}

static void
on_kbd_keymap(void *data, struct wl_keyboard *kbd, uint32_t fmt, int32_t fd, uint32_t size)
{
	(void)data;
	(void)kbd;
	(void)fmt;
	(void)size;
	close(fd);
}

static void
on_kbd_enter(void *data, struct wl_keyboard *kbd, uint32_t serial, struct wl_surface *surf, struct wl_array *keys)
{
	(void)data;
	(void)kbd;
	(void)serial;
	(void)surf;
	(void)keys;
}

static void
on_kbd_leave(void *data, struct wl_keyboard *kbd, uint32_t serial, struct wl_surface *surf)
{
	(void)data;
	(void)kbd;
	(void)serial;
	(void)surf;
}

static void
on_kbd_key(void *data, struct wl_keyboard *kbd, uint32_t serial, uint32_t time, uint32_t key, uint32_t state)
{
	struct app *a;

	(void)kbd;
	(void)serial;
	(void)time;
	a = data;
	if (state == WL_KEYBOARD_KEY_STATE_PRESSED)
		handle_key(a, key);
}

static void
on_kbd_modifiers(void *data, struct wl_keyboard *kbd, uint32_t serial, uint32_t dep, uint32_t lat, uint32_t lock, uint32_t grp)
{
	(void)data;
	(void)kbd;
	(void)serial;
	(void)dep;
	(void)lat;
	(void)lock;
	(void)grp;
}

static void
on_seat_caps(void *data, struct wl_seat *seat, uint32_t caps)
{
	struct app *a;

	a = data;
	if ((caps & WL_SEAT_CAPABILITY_POINTER) && !a->ptr) {
		a->ptr = wl_seat_get_pointer(seat);
		wl_pointer_add_listener(a->ptr, &ptr_listener, a);
	}
	if ((caps & WL_SEAT_CAPABILITY_KEYBOARD) && !a->kbd) {
		a->kbd = wl_seat_get_keyboard(seat);
		wl_keyboard_add_listener(a->kbd, &kbd_listener, a);
	}
}

static void
on_wm_ping(void *data, struct xdg_wm_base *wm, uint32_t serial)
{
	(void)data;
	xdg_wm_base_pong(wm, serial);
}

static void
on_xsurf_configure(void *data, struct xdg_surface *xsurf, uint32_t serial)
{
	struct app *a;

	a = data;
	xdg_surface_ack_configure(xsurf, serial);
	a->configured = 1;
	a->dirty = 1;
}

static void
on_top_configure(void *data, struct xdg_toplevel *top, int32_t w, int32_t h, struct wl_array *states)
{
	(void)data;
	(void)top;
	(void)w;
	(void)h;
	(void)states;
}

static void
on_top_close(void *data, struct xdg_toplevel *top)
{
	struct app *a;

	(void)top;
	a = data;
	a->quit = 1;
}

static void
on_reg_global(void *data, struct wl_registry *reg, uint32_t id, const char *iface, uint32_t ver)
{
	struct app *a;

	(void)ver;
	a = data;
	if (strcmp(iface, wl_compositor_interface.name) == 0) {
		a->comp = wl_registry_bind(reg, id, &wl_compositor_interface, 4);
	} else if (strcmp(iface, wl_shm_interface.name) == 0) {
		a->shm = wl_registry_bind(reg, id, &wl_shm_interface, 1);
	} else if (strcmp(iface, wl_seat_interface.name) == 0) {
		a->seat = wl_registry_bind(reg, id, &wl_seat_interface, 1);
		wl_seat_add_listener(a->seat, &seat_listener, a);
	} else if (strcmp(iface, xdg_wm_base_interface.name) == 0) {
		a->wm = wl_registry_bind(reg, id, &xdg_wm_base_interface, 1);
		xdg_wm_base_add_listener(a->wm, &wm_listener, a);
	}
}

static void
on_reg_remove(void *data, struct wl_registry *reg, uint32_t id)
{
	(void)data;
	(void)reg;
	(void)id;
}

static void
scale_row(uint32_t *fb, int ww, int y, int scale)
{
	int x;
	int dx;
	int dy;
	int dst_w;
	uint32_t px;
	uint32_t *row;

	dst_w = ww * scale;
	for (x = ww - 1; x >= 0; x--) {
		px = fb[y * ww + x];
		row = &fb[(y * scale) * dst_w + x * scale];
		for (dx = 0; dx < scale; dx++)
			row[dx] = px;
	}
	row = &fb[(y * scale) * dst_w];
	for (dy = 1; dy < scale; dy++)
		memcpy(&row[dy * dst_w], row, (size_t)dst_w * sizeof(*row));
}

static void
scale_fb(uint32_t *fb, int ww, int wh, int scale)
{
	int y;

	if (scale <= 1)
		return;
	for (y = wh - 1; y >= 0; y--)
		scale_row(fb, ww, y, scale);
}

static void
draw_frame(struct app *a)
{
	int ww;
	int wh;

	if (!a->configured || a->buf_busy)
		return;
	ww = render_win_w(&a->board);
	wh = render_win_h(&a->board);
	render_board(a->fb, ww, &a->board, &a->ui);
	scale_fb(a->fb, ww, wh, a->scale);
	wl_surface_attach(a->surf, a->buf, 0, 0);
	wl_surface_damage_buffer(a->surf, 0, 0, ww * a->scale, wh * a->scale);
	wl_surface_commit(a->surf);
	a->buf_busy = 1;
	a->dirty = 0;
}

static void
parse_args(int argc, char **argv, int *diff, int *marks, int *scale)
{
	int ch;

	while ((ch = getopt(argc, argv, "d:hms:")) >= 0) {
		switch (ch) {
		case 'd':
			*diff = parse_int_range(optarg, 1, 3) - 1;
			break;
		case 'h':
			usage();
			break;
		case 'm':
			*marks = 1;
			break;
		case 's':
			*scale = parse_int_range(optarg, 1, 4);
			break;
		default:
			usage();
			break;
		}
	}
}

static void
init_wayland(struct app *a)
{
	if (!(a->dpy = wl_display_connect(NULL)))
		errx(1, "wl_display_connect failed");
	a->reg = wl_display_get_registry(a->dpy);
	wl_registry_add_listener(a->reg, &reg_listener, a);
	wl_display_roundtrip(a->dpy);
	if (!a->comp || !a->shm || !a->wm)
		errx(1, "missing required wayland globals");
	a->surf = wl_compositor_create_surface(a->comp);
	a->xsurf = xdg_wm_base_get_xdg_surface(a->wm, a->surf);
	xdg_surface_add_listener(a->xsurf, &xsurf_listener, a);
	a->top = xdg_surface_get_toplevel(a->xsurf);
	xdg_toplevel_add_listener(a->top, &top_listener, a);
	xdg_toplevel_set_title(a->top, "Minesweeper");
	xdg_toplevel_set_app_id(a->top, "minesweeper");
	rebuild_surface(a);
	wl_surface_commit(a->surf);
	wl_display_roundtrip(a->dpy);
}

static void
cleanup_wayland(struct app *a)
{
	destroy_buffer(a);
	if (a->top)
		xdg_toplevel_destroy(a->top);
	if (a->xsurf)
		xdg_surface_destroy(a->xsurf);
	if (a->surf)
		wl_surface_destroy(a->surf);
	if (a->ptr)
		wl_pointer_destroy(a->ptr);
	if (a->kbd)
		wl_keyboard_destroy(a->kbd);
	if (a->seat)
		wl_seat_destroy(a->seat);
	if (a->wm)
		xdg_wm_base_destroy(a->wm);
	if (a->shm)
		wl_shm_destroy(a->shm);
	if (a->comp)
		wl_compositor_destroy(a->comp);
	if (a->reg)
		wl_registry_destroy(a->reg);
	wl_display_disconnect(a->dpy);
}

static int
next_timeout_ms(const struct app *a)
{
	uint64_t elapsed;
	uint64_t next;

	if (a->board.state != STATE_PLAYING || a->board.elapsed >= 999)
		return -1;
	elapsed = get_ticks_ms() - a->start_ms;
	next = (uint64_t)(a->board.elapsed + 1) * 1000U;
	if (elapsed >= next)
		return 0;
	return (int)(next - elapsed);
}

static void
update_elapsed(struct app *a)
{
	int sec;

	if (a->board.state != STATE_PLAYING)
		return;
	sec = (int)((get_ticks_ms() - a->start_ms) / 1000U);
	if (sec > 999)
		sec = 999;
	if (sec != a->board.elapsed) {
		a->board.elapsed = sec;
		a->dirty = 1;
	}
}

static int
poll_wayland(struct app *a, struct pollfd *pfd)
{
	int ret;

	while (wl_display_prepare_read(a->dpy) != 0)
		wl_display_dispatch_pending(a->dpy);
	if (wl_display_flush(a->dpy) < 0 && errno != EAGAIN) {
		wl_display_cancel_read(a->dpy);
		return -1;
	}
	ret = poll(pfd, 1, next_timeout_ms(a));
	if (ret < 0) {
		wl_display_cancel_read(a->dpy);
		return errno == EINTR ? 0 : -1;
	}
	if (ret > 0 && (pfd->revents & POLLIN)) {
		if (wl_display_read_events(a->dpy) < 0)
			return -1;
		wl_display_dispatch_pending(a->dpy);
	} else {
		wl_display_cancel_read(a->dpy);
	}
	return 0;
}

static void
run_loop(struct app *a)
{
	struct pollfd pfd;

	pfd.fd = wl_display_get_fd(a->dpy);
	pfd.events = POLLIN;
	while (!a->quit) {
		if (a->dirty)
			draw_frame(a);
		if (poll_wayland(a, &pfd) < 0)
			break;
		update_elapsed(a);
	}
}

int
main(int argc, char **argv)
{
	struct app a;
	int diff;
	int marks;
	int scale;

	diff = DIFF_BEGINNER;
	marks = 0;
	scale = 2;
	parse_args(argc, argv, &diff, &marks, &scale);
	srand((unsigned int)time(NULL));
	memset(&a, 0, sizeof(a));
	a.scale = scale;
	clear_press(&a);
	board_init(&a.board, diff, marks);
	init_wayland(&a);
	run_loop(&a);
	cleanup_wayland(&a);
	return 0;
}
