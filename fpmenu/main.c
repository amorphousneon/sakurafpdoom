#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <string.h>
#include "syscode.h"

#if UMS9117
#define MONOCHROME_LCD 0
#else
#define MONOCHROME_LCD (sys_data.mac & 0x100)
#endif

#if EMBEDDED == 1
static uint8_t chipram_buf[0x4000];
#define CHIPRAM_ADDR chipram_buf
#define DBG_LOG(...) printf(__VA_ARGS__)
#else
#include "sdio.h"
#if !LIBC_SDIO
#define FAT_READ_SYS \
	if (sdio_read_block(sector, buf)) break;
#include "microfat.h"
fatdata_t fatdata_glob;
#endif
#include "fatfile.h"

#undef DBG_LOG
#if MENU_DEBUG
#define DBG_LOG(...) printf(__VA_ARGS__)
#define DBG_EXTRA_ARG(x) , x
#else
#define DBG_LOG(...) (void)0
#define DBG_EXTRA_ARG(x)
#endif

extern uint8_t __image_start[];

typedef int (*printf_t)(const char *fmt, ...);
typedef void (*readbin_t)(unsigned clust, unsigned size, uint8_t *ram,
		fatdata_t *fatdata DBG_EXTRA_ARG(printf_t printf));
#endif

#include "readconf.h"

/* ---- Font: crisp 6x11 stroke-preserving font from stock VGA font8x16.h -- */
#define FONT_W      6
#define FONT_H      11
#define FONT_ADV    7   /* 6 px glyph + 1 px inter-character spacing */
static const uint8_t font_data[] = {
#include "font6x11.h"
};

/* ---- 128x160 RGB565 pinkish accent palette (tweakable) ---------------- */
#define C_BG          0x0000  /* black background */
#define C_HDR_BG      0x4065  /* deep plum/berry header & footer */
#define C_ACCENT      0xFB56  /* sakura/hot pink (borders, scrollbar thumb) */
#define C_SEL_BG      0x90CB  /* rich magenta selected row bar */
#define C_SEL_FG      0xFFFF  /* white selected text */
#define C_SEL_PIP     0xFD1A  /* pastel pink left accent pip */
#define C_TEXT        0xFFFF  /* white unselected text */
#define C_DIV         0x4085  /* dark plum normal row divider */
#define C_TRACK       0x3065  /* dark plum scrollbar track */
#define C_MUTED       0xBD16  /* rose-gray footer / counter text */

/* Category break line & dot colors */
#define C_CAT_NATIVE  0xFB56  /* hot pink   (fpj2me, doom, heretic, retris, wolf3d) */
#define C_CAT_GB      0x7FE8  /* soft mint  (gnuboy.bin) */
#define C_CAT_SNES    0xB4BF  /* lavender   (snes9x*.bin) */
#define C_CAT_NES     0xFCAC  /* warm peach (infones.bin) */

/* ---- Marquee timing for overflowing selected title -------------------- */
#define MQ_PAUSE_MS   700u
#define MQ_MS_PER_PX  35u

/* ---- Entries & categories --------------------------------------------- */
#define MAX_ENTRIES   256
#define MAX_ICONS     32

enum {
	CAT_NATIVE = 0,
	CAT_GB     = 1,
	CAT_SNES   = 2,
	CAT_NES    = 3
};

typedef struct {
	char *item;        /* pointer to item node inside parse_config() buffer */
	const char *name;  /* display name (item + 4) */
	uint8_t cat;       /* CAT_NATIVE / CAT_GB / CAT_SNES / CAT_NES */
} menu_entry_t;

typedef struct {
	int idx;
	int8_t state;      /* 0 = empty, 1 = loaded, -1 = missing/invalid */
	uint16_t px[8 * 8];
} icon_slot_t;

static menu_entry_t entries[MAX_ENTRIES];
static icon_slot_t icon_cache[MAX_ICONS];
static int has_icons_dir = -1;

/* Optional memory guard hook (simple malloc check in standalone fpmenu) */
static int icon_can_alloc(size_t n) {
	void *p = malloc(n);
	if (!p) return 0;
	free(p);
	return 1;
}

static uint16_t cat_color(uint8_t cat) {
	switch (cat) {
	case CAT_GB:   return C_CAT_GB;
	case CAT_SNES: return C_CAT_SNES;
	case CAT_NES:  return C_CAT_NES;
	default:       return C_CAT_NATIVE;
	}
}

static int ascii_lower(int c) {
	return (c >= 'A' && c <= 'Z') ? (c + 32) : c;
}

static int str_contains_ci(const char *hay, const char *needle) {
	size_t nlen = strlen(needle);
	if (!hay || !nlen) return 0;
	for (; *hay; hay++) {
		size_t i = 0;
		while (i < nlen && hay[i] && ascii_lower((unsigned char)hay[i]) == ascii_lower((unsigned char)needle[i]))
			i++;
		if (i == nlen) return 1;
	}
	return 0;
}

static uint8_t detect_cat_from_bin(const char *bin) {
	const char *base = bin, *p;
	if (!bin) return CAT_NATIVE;
	for (p = bin; *p; p++)
		if (*p == '/' || *p == '\\') base = p + 1;
	if (str_contains_ci(base, "gnuboy"))  return CAT_GB;
	if (str_contains_ci(base, "snes9x"))  return CAT_SNES;
	if (str_contains_ci(base, "infones")) return CAT_NES;
	return CAT_NATIVE;
}

/* Parse selectable entries from config buffer, skipping empty-command section headers. */
static unsigned build_entries(char *menu) {
	char *p = menu;
	unsigned n = 0;
	for (;;) {
		uint32_t next = *(uint32_t*)p;
		char *name, *args, *bin;
		if (!next) break;
		p += next;
		name = p + 4;
		args = name;
		while (*args++);
		bin = get_first_arg(args);
		if (!bin) {
			/* Section header / separator (e.g., |\\AmorphN//|, |//GameBoy\\|): skip as selectable row */
			continue;
		}
		if (n >= MAX_ENTRIES) break;
		entries[n].item = p;
		entries[n].name = name;
		entries[n].cat = detect_cat_from_bin(bin);
		n++;
	}
	return n;
}

void lcd_appinit(void) {
	struct sys_display *disp = &sys_data.display;
	disp->w2 = disp->w1;
	disp->h2 = disp->h1;
}

typedef struct {
	uint8_t *framebuf_mem; uint16_t *framebuf;
	char *menu0;
	unsigned st, w, h, flags;
	unsigned hdr_h, foot_h, row_h, list_y0, rows;
	unsigned icon_sz, icon_x, text_x, sb_w;
	unsigned sel, msel, mrows;
	union { uint16_t u16[2]; uint32_t u32; } pal[2];
	struct { unsigned clust, size; } fatfile;
	uint16_t bg_col, text_col, sel_bg_col, sel_text_col;
	char hdr_title[32];
	char foot_text[32];
} draw_t;

static void copy_cfg_text(char *dst, size_t cap, char *args, const char *fallback) {
	size_t n = 0;
	if (args) {
		char *d = (char*)CHIPRAM_ADDR;
		extract_args_t x = { 0, 0, d + 0x1000 };
		if (extract_args(0, &x, args, d + 6) && x.argc > 0) {
			char *p = d + 6;
			int a;
			for (a = 0; a < x.argc && n + 1 < cap; a++) {
				if (a > 0 && n + 1 < cap) dst[n++] = ' ';
				while (*p && n + 1 < cap) dst[n++] = *p++;
				while (*p++);
			}
			dst[n] = 0;
			return;
		}
	}
	if (fallback) {
		while (*fallback && n + 1 < cap) dst[n++] = *fallback++;
	}
	dst[n] = 0;
}

static void compute_layout(draw_t *draw, unsigned w, unsigned h) {
	unsigned list_h, pad = 2;
	int show_hdr = (draw->hdr_title[0] != 0);
	draw->w = w;
	draw->h = h;
	draw->st = w;
	draw->hdr_h = show_hdr ? (FONT_H + 3) : 0;
	draw->foot_h = FONT_H + 3;
	draw->row_h = FONT_H + 3;
	if (draw->hdr_h + draw->foot_h + draw->row_h > h) {
		draw->hdr_h = show_hdr ? (FONT_H + 2) : 0;
		draw->foot_h = FONT_H + 2;
		draw->row_h = FONT_H + 2;
		pad = 0;
	}
	draw->list_y0 = draw->hdr_h + pad;
	list_h = (h > draw->list_y0 + draw->foot_h) ? (h - draw->list_y0 - draw->foot_h) : draw->row_h;
	draw->rows = list_h / draw->row_h;
	if (draw->rows < 1) draw->rows = 1;
	draw->icon_sz = (draw->row_h >= 12) ? 8 : 6;
	draw->icon_x = 6;
	draw->text_x = draw->icon_x + draw->icon_sz + 3;
	draw->sb_w = 3;
}

static unsigned list_area_w(const draw_t *draw) {
	int has_scroll = draw->mrows > draw->rows;
	if (has_scroll && draw->w > draw->sb_w + 2) return draw->w - draw->sb_w - 2;
	return (draw->w > 2) ? (draw->w - 2) : draw->w;
}

static int text_clip_w(const draw_t *draw) {
	unsigned lw = list_area_w(draw);
	if (lw <= draw->text_x + 2) return 0;
	return (int)(lw - draw->text_x - 2);
}

/* ---- Low-level pixel drawing primitives ------------------------------- */
static void fill_rect(draw_t *draw, int x, int y, int rw, int rh, uint16_t col) {
	int x0 = x < 0 ? 0 : x;
	int y0 = y < 0 ? 0 : y;
	int x1 = x + rw;
	int y1 = y + rh;
	int yy, xx;
	if (x1 > (int)draw->w) x1 = (int)draw->w;
	if (y1 > (int)draw->h) y1 = (int)draw->h;
	if (x0 >= x1 || y0 >= y1) return;
	if (MONOCHROME_LCD) {
		uint8_t v = col ? 0x00 : 0xff;
		for (yy = y0; yy < y1; yy++)
			memset((uint8_t*)draw->framebuf + yy * draw->st + x0, v, (size_t)(x1 - x0));
	} else {
		for (yy = y0; yy < y1; yy++) {
			uint16_t *row = draw->framebuf + yy * draw->st;
			for (xx = x0; xx < x1; xx++) row[xx] = col;
		}
	}
}

static void fill_rrect(draw_t *draw, int x, int y, int rw, int rh, uint16_t col) {
	if (rw <= 0 || rh <= 0) return;
	if (rw < 3 || rh < 3) { fill_rect(draw, x, y, rw, rh, col); return; }
	fill_rect(draw, x + 1, y, rw - 2, 1, col);
	fill_rect(draw, x, y + 1, rw, rh - 2, col);
	fill_rect(draw, x + 1, y + rh - 1, rw - 2, 1, col);
}

static void draw_glyph_clip(draw_t *draw, int x, int y, unsigned ch, uint16_t col, int cx0, int cx1) {
	const uint8_t *bm;
	unsigned r, c;
	if (ch < 0x20 || ch >= 0x80) ch = '?';
	if (x + FONT_W <= cx0 || x >= cx1) return;
	bm = font_data + (ch - 0x20) * FONT_H;
	for (r = 0; r < FONT_H; r++) {
		int yy = y + (int)r;
		unsigned bits = bm[r];
		if (yy < 0 || yy >= (int)draw->h) continue;
		for (c = 0; c < FONT_W; c++, bits <<= 1) {
			if (bits & 0x80) {
				int xx = x + (int)c;
				if (xx < cx0 || xx >= cx1 || xx < 0 || xx >= (int)draw->w) continue;
				if (MONOCHROME_LCD)
					((uint8_t*)draw->framebuf)[yy * draw->st + xx] = col ? 0x00 : 0xff;
				else
					draw->framebuf[yy * draw->st + xx] = col;
			}
		}
	}
}

static int str_px_w(const char *s) {
	int n = 0;
	if (!s) return 0;
	while (s[n]) n++;
	return n ? (n * FONT_ADV - 1) : 0;
}

static void draw_str(draw_t *draw, int x, int y, const char *s, uint16_t col) {
	if (!s) return;
	for (; *s; s++, x += FONT_ADV)
		draw_glyph_clip(draw, x, y, (unsigned char)*s, col, 0, (int)draw->w);
}

static void draw_str_r(draw_t *draw, int x_right, int y, const char *s, uint16_t col) {
	draw_str(draw, x_right - str_px_w(s), y, s, col);
}

static void draw_str_clip(draw_t *draw, int x, int y, int max_w, const char *s, uint16_t col) {
	int ell_w = FONT_ADV * 2 - 1;
	int used = 0;
	if (!s || max_w <= 0) return;
	if (str_px_w(s) <= max_w) {
		draw_str(draw, x, y, s, col);
		return;
	}
	if (max_w < ell_w) {
		if (max_w >= FONT_W) draw_glyph_clip(draw, x, y, '.', col, x, x + max_w);
		return;
	}
	for (; *s; s++) {
		if (used + FONT_ADV + ell_w > max_w) {
			draw_glyph_clip(draw, x, y, '.', col, x, x + max_w - used);
			draw_glyph_clip(draw, x + FONT_ADV, y, '.', col, x, x + max_w - used);
			return;
		}
		draw_glyph_clip(draw, x, y, (unsigned char)*s, col, 0, (int)draw->w);
		x += FONT_ADV;
		used += FONT_ADV;
	}
}

static void draw_str_scroll(draw_t *draw, int x, int y, int max_w, int scroll_px, const char *s, uint16_t col) {
	int cx0 = x < 0 ? 0 : x;
	int cx1 = x + max_w;
	int cx;
	if (!s || max_w <= 0) return;
	if (cx1 > (int)draw->w) cx1 = (int)draw->w;
	if (cx0 >= cx1) return;
	cx = x - (scroll_px > 0 ? scroll_px : 0);
	for (; *s; s++, cx += FONT_ADV) {
		if (cx >= cx1) break;
		draw_glyph_clip(draw, cx, y, (unsigned char)*s, col, cx0, cx1);
	}
}

/* ---- Optional tiny 24-bit BMP icon loader (<fpbin>/icons/<name>.bmp) -- */
static uint16_t rd16le(const uint8_t *p) { return (uint16_t)(p[0] | (p[1] << 8)); }
static uint32_t rd32le(const uint8_t *p) {
	return (uint32_t)p[0] | ((uint32_t)p[1] << 8) | ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24);
}

static int load_bmp_icon_8x8(const char *path, uint16_t out[64]) {
	FILE *f;
	uint8_t hdr[54];
	int32_t rw, rh, w, h, top_down;
	uint32_t doff, stride;
	uint8_t *buf;
	int dx, dy;

	f = fopen(path, "rb");
	if (!f) return 0;
	if (fread(hdr, 1, 54, f) != 54 || hdr[0] != 'B' || hdr[1] != 'M') { fclose(f); return 0; }
	doff = rd32le(hdr + 10);
	rw = (int32_t)rd32le(hdr + 18);
	rh = (int32_t)rd32le(hdr + 22);
	if (rd32le(hdr + 14) < 40u || rd16le(hdr + 26) != 1u || rd16le(hdr + 28) != 24u || rd32le(hdr + 30) != 0u) {
		fclose(f); return 0;
	}
	if (rw <= 0 || rw > 64 || rh == 0 || rh < -64 || rh > 64 || doff < 54u || doff > 4096u) {
		fclose(f); return 0;
	}
	top_down = rh < 0;
	w = rw;
	h = top_down ? -rh : rh;
	stride = ((uint32_t)w * 3u + 3u) & ~3u;
	if (!icon_can_alloc((size_t)stride * (size_t)h + 64u)) { fclose(f); return 0; }
	buf = (uint8_t*)malloc((size_t)stride * (size_t)h);
	if (!buf) { fclose(f); return 0; }
	if (fseek(f, (long)doff, SEEK_SET) != 0 || fread(buf, 1, (size_t)stride * (size_t)h, f) != (size_t)stride * (size_t)h) {
		free(buf); fclose(f); return 0;
	}
	fclose(f);
	for (dy = 0; dy < 8; dy++) {
		int sy = (dy * h) / 8;
		int row_i = top_down ? sy : (h - 1 - sy);
		const uint8_t *sr = buf + (size_t)row_i * stride;
		for (dx = 0; dx < 8; dx++) {
			int sx = (dx * w) / 8;
			unsigned b = sr[sx * 3], g = sr[sx * 3 + 1], r = sr[sx * 3 + 2];
			out[dy * 8 + dx] = (uint16_t)(((r & 0xf8u) << 8) | ((g & 0xfcu) << 3) | (b >> 3));
		}
	}
	free(buf);
	return 1;
}

static void sanitize_icon_name(const char *src, char *dst, size_t cap) {
	size_t i = 0;
	for (; src[i] && i + 1 < cap; i++) {
		unsigned char c = (unsigned char)src[i];
		if ((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '-' || c == '_')
			dst[i] = (char)c;
		else
			dst[i] = '_';
	}
	dst[i] = 0;
}

static const icon_slot_t *get_icon(int idx) {
	icon_slot_t *slot;
	char sname[40], path[80];
	if (idx < 0 || idx >= MAX_ENTRIES || has_icons_dir == 0) return NULL;
	slot = &icon_cache[idx & (MAX_ICONS - 1)];
	if (slot->idx == idx && slot->state != 0) return slot;
	slot->idx = idx;
	if (has_icons_dir < 0) {
		/* Probe icons directory once using a dummy fopen check; avoid disk churn when absent */
		FILE *p = fopen(FPBIN_DIR "icons/.ok", "rb");
		if (p) { fclose(p); has_icons_dir = 1; }
		else { has_icons_dir = 0; slot->state = -1; return NULL; }
	}
	sanitize_icon_name(entries[idx].name, sname, sizeof sname);
	snprintf(path, sizeof path, FPBIN_DIR "icons/%s.bmp", sname);
	slot->state = load_bmp_icon_8x8(path, slot->px) ? 1 : -1;
	return slot;
}

static void draw_icon(draw_t *draw, int x, int y, int idx, uint8_t cat, int selected) {
	const icon_slot_t *slot = get_icon(idx);
	if (slot && slot->state == 1 && !MONOCHROME_LCD) {
		int r, c;
		for (r = 0; r < (int)draw->icon_sz && r < 8; r++) {
			int yy = y + r;
			if (yy < 0 || yy >= (int)draw->h) continue;
			for (c = 0; c < (int)draw->icon_sz && c < 8; c++) {
				int xx = x + c;
				if (xx >= 0 && xx < (int)draw->w)
					draw->framebuf[yy * draw->st + xx] = slot->px[r * 8 + c];
			}
		}
		return;
	}
	/* Crisp category-tinted rounded dot */
	{
		int ds = selected ? 6 : 4;
		int off = ((int)draw->icon_sz - ds) / 2;
		uint16_t col = selected ? C_SEL_PIP : cat_color(cat);
		fill_rrect(draw, x + off, y + off, ds, ds, col);
	}
}

/* ---- Marquee calculation ---------------------------------------------- */
static int calc_marquee_px(int overflow, uint32_t elapsed_ms) {
	uint32_t slide_ms, half_ms, cycle_ms, ph;
	if (overflow <= 0) return 0;
	slide_ms = (uint32_t)overflow * MQ_MS_PER_PX;
	half_ms = MQ_PAUSE_MS + slide_ms;
	cycle_ms = half_ms * 2u;
	ph = elapsed_ms % cycle_ms;
	if (ph < MQ_PAUSE_MS) return 0;
	if (ph < half_ms) return (int)((ph - MQ_PAUSE_MS) / MQ_MS_PER_PX);
	ph -= half_ms;
	if (ph < MQ_PAUSE_MS) return overflow;
	return overflow - (int)((ph - MQ_PAUSE_MS) / MQ_MS_PER_PX);
}

/* ---- Rendering -------------------------------------------------------- */
#if EMBEDDED != 1
extern int keypad_read_pb(void);
#endif

static int dbg_decline_pressed(void) {
#if EMBEDDED != 1
	return keypad_read_pb() ? 1 : 0;
#else
	return 0;
#endif
}

/* ---- *+# Debug Overlay, 24-bit BMP Screenshot & 5s Decline Hold ------- */
#define DBG_OVERLAY_H      26
#define DBG_EXIT_HOLD_MS   5000u
#define DBG_BG             0x1082
#define DBG_OK_COL         0x07E0
#define DBG_ERR_COL        0xF800
#define DBG_TXT_COL        0xFFFF
#define DBG_MUT_COL        0xBD16

static int dbg_on = 0;
static int dbg_star_down = 0;
static uint32_t dbg_star_ms = 0;
static int dbg_last_key = 0;
static int dbg_last_dn = 0;
static unsigned dbg_pres_cnt = 0;
static int dbg_shot_next = 0;
static int dbg_shot_ok = 0;
static uint32_t dbg_shot_until = 0;
static char dbg_shot_msg[24] = "";
static int dbg_pb_armed = 0;
static uint32_t dbg_pb_t0 = 0;
static int dbg_key_exit_down = 0;
static uint32_t dbg_key_exit_t0 = 0;
static uint16_t *dbg_strip = NULL;
static unsigned dbg_strip_cap = 0;

/* Compact 3x5 bitmap font (each row is 3 bits in bits 2..0, 5 rows packed in 15 bits) */
static uint16_t dbg_glyph3x5(int c) {
	if (c >= 'a' && c <= 'z') c -= 32;
	switch (c) {
	case '0': return 0x7B6F; case '1': return 0x2C97; case '2': return 0x73E7;
	case '3': return 0x72CF; case '4': return 0x5BC9; case '5': return 0x79CF;
	case '6': return 0x79EF; case '7': return 0x7249; case '8': return 0x7BEF;
	case '9': return 0x7BCF;
	case 'A': return 0x2BED; case 'B': return 0x6BAE; case 'C': return 0x7927;
	case 'D': return 0x6B6E; case 'E': return 0x79E7; case 'F': return 0x79E4;
	case 'G': return 0x796F; case 'H': return 0x5BED; case 'I': return 0x7497;
	case 'J': return 0x126E; case 'K': return 0x5AED; case 'L': return 0x4927;
	case 'M': return 0x5FED; case 'N': return 0x7B6D; case 'O': return 0x7B6F;
	case 'P': return 0x7BE4; case 'Q': return 0x7B6A; case 'R': return 0x6BAD;
	case 'S': return 0x79CF; case 'T': return 0x7492; case 'U': return 0x5B6F;
	case 'V': return 0x5B6A; case 'W': return 0x5BFA; case 'X': return 0x5AAD;
	case 'Y': return 0x5AA4; case 'Z': return 0x72A7;
	case ':': return 0x0410; case '.': return 0x0002; case '/': return 0x12A4;
	case '-': return 0x01C0; case '>': return 0x4454; case '*': return 0x55D5;
	case '#': return 0x5F7D; case '!': return 0x2482; case '_': return 0x0007;
	default:  return 0x0000;
	}
}

static void dbg_draw_str3x5(draw_t *draw, int x, int y, const char *s, uint16_t col) {
	if (!s || MONOCHROME_LCD) return;
	for (; *s; s++, x += 4) {
		uint16_t g = dbg_glyph3x5((unsigned char)*s);
		int r, c;
		if (x >= (int)draw->w) break;
		for (r = 0; r < 5; r++) {
			int yy = y + r;
			unsigned bits = (g >> ((4 - r) * 3)) & 7u;
			if (yy < 0 || yy >= (int)draw->h || !bits) continue;
			for (c = 0; c < 3; c++) {
				int xx = x + c;
				if (xx >= 0 && xx < (int)draw->w && (bits & (4u >> c)))
					draw->framebuf[yy * draw->st + xx] = col;
			}
		}
	}
}

static void dbg_capture_strip(const draw_t *draw) {
	int h = (int)draw->h > DBG_OVERLAY_H ? DBG_OVERLAY_H : (int)draw->h;
	int y0 = (int)draw->h - h;
	unsigned need = (unsigned)draw->w * (unsigned)h;
	if (!draw->framebuf || MONOCHROME_LCD || need == 0) return;
	if (need > dbg_strip_cap) {
		if (!icon_can_alloc(need * sizeof(uint16_t) + 256)) return;
		free(dbg_strip);
		dbg_strip = malloc(need * sizeof(uint16_t));
		if (!dbg_strip) { dbg_strip_cap = 0; return; }
		dbg_strip_cap = need;
	}
	for (int y = 0; y < h; y++)
		memcpy(dbg_strip + (unsigned)y * draw->w,
		       draw->framebuf + (unsigned)(y0 + y) * draw->st,
		       (size_t)draw->w * sizeof(uint16_t));
}

static int dbg_save_bmp_buf(const char *path, const draw_t *draw, const uint16_t *clean_strip, int strip_y0, int strip_h) {
	int pw = (int)draw->w, ph = (int)draw->h;
	uint32_t row_bytes, row_stride, img_size, file_size;
	uint8_t *rowbuf, hdr[54];
	FILE *f;
	int y, x, ok;
	if (!path || !draw->framebuf || MONOCHROME_LCD || pw <= 0 || ph <= 0 || pw > 1024 || ph > 1024)
		return 0;
	row_bytes = (uint32_t)pw * 3u;
	row_stride = (row_bytes + 3u) & ~3u;
	img_size = row_stride * (uint32_t)ph;
	file_size = 54u + img_size;
	if (!icon_can_alloc(row_stride + 256)) return 0;
	rowbuf = malloc(row_stride);
	if (!rowbuf) return 0;
	f = fopen(path, "wb");
	if (!f) { free(rowbuf); return 0; }
	memset(hdr, 0, sizeof hdr);
	hdr[0] = 'B'; hdr[1] = 'M';
	hdr[2] = (uint8_t)(file_size);       hdr[3] = (uint8_t)(file_size >> 8);
	hdr[4] = (uint8_t)(file_size >> 16); hdr[5] = (uint8_t)(file_size >> 24);
	hdr[10] = 54; hdr[14] = 40;
	hdr[18] = (uint8_t)(pw);       hdr[19] = (uint8_t)(pw >> 8);
	hdr[20] = (uint8_t)(pw >> 16); hdr[21] = (uint8_t)(pw >> 24);
	hdr[22] = (uint8_t)(ph);       hdr[23] = (uint8_t)(ph >> 8);
	hdr[24] = (uint8_t)(ph >> 16); hdr[25] = (uint8_t)(ph >> 24);
	hdr[26] = 1; hdr[28] = 24;
	hdr[34] = (uint8_t)(img_size);       hdr[35] = (uint8_t)(img_size >> 8);
	hdr[36] = (uint8_t)(img_size >> 16); hdr[37] = (uint8_t)(img_size >> 24);
	ok = (fwrite(hdr, 1, 54, f) == 54);
	if (row_stride > row_bytes) memset(rowbuf + row_bytes, 0, row_stride - row_bytes);
	for (y = ph - 1; ok && y >= 0; y--) {
		const uint16_t *src = (clean_strip && y >= strip_y0 && y < strip_y0 + strip_h)
			? clean_strip + (unsigned)(y - strip_y0) * draw->w
			: draw->framebuf + (unsigned)y * draw->st;
		uint8_t *d = rowbuf;
		for (x = 0; x < pw; x++) {
			uint16_t p = src[x];
			unsigned r = (p >> 11) & 31u;
			unsigned g = (p >> 5) & 63u;
			unsigned b = p & 31u;
			d[0] = (uint8_t)((b << 3) | (b >> 2));
			d[1] = (uint8_t)((g << 2) | (g >> 4));
			d[2] = (uint8_t)((r << 3) | (r >> 2));
			d += 3;
		}
		if (fwrite(rowbuf, 1, row_stride, f) != row_stride) ok = 0;
	}
	if (fclose(f) != 0) ok = 0;
	free(rowbuf);
	return ok;
}

static void dbg_take_shot(const draw_t *draw) {
	int ok = 0, idx = dbg_shot_next, tries;
	int h = (int)draw->h > DBG_OVERLAY_H ? DBG_OVERLAY_H : (int)draw->h;
	int y0 = (int)draw->h - h;
	const uint16_t *strip = (dbg_strip && dbg_strip_cap >= draw->w * (unsigned)h) ? dbg_strip : NULL;
	char path[64];
	/* Try /fpbin/shots/ first; fall back to /fpbin/ if shots/ dir does not exist.
	 * Filename must be strict 8.3 (microfat make_dos_name rejects names > 8 chars before '.'). */
	for (tries = 0; tries < 2 && !ok; tries++) {
		const char *fmt = (tries == 0) ? ("/" FPBIN_DIR "shots/SHOT%04d.BMP") : ("/" FPBIN_DIR "SHOT%04d.BMP");
		int i, found = 0;
		idx = dbg_shot_next;
		path[0] = 0;
		for (i = 0; i < 1000 && idx + i < 10000; i++) {
			FILE *probe;
			snprintf(path, sizeof path, fmt, idx + i);
			probe = fopen(path, "rb");
			if (probe) { fclose(probe); continue; }
			idx += i;
			found = 1;
			break;
		}
		if (!found) continue;
		ok = dbg_save_bmp_buf(path, draw, strip, y0, h);
		if (ok) dbg_shot_next = idx + 1;
	}
	dbg_shot_ok = ok;
	snprintf(dbg_shot_msg, sizeof dbg_shot_msg, "%s", ok ? "BMP OK" : "BMP ERR");
	dbg_shot_until = sys_timer_ms() + 2000u;
}

static const char *cat_short_name(uint8_t cat) {
	switch (cat) {
	case CAT_GB:   return "GB";
	case CAT_SNES: return "SNES";
	case CAT_NES:  return "NES";
	default:       return "NAT";
	}
}

static void dbg_draw_overlay(draw_t *draw, uint32_t now) {
	int h, y0;
	char line[36];
	uint32_t hold_elapsed = 0;
	if (!dbg_on || !draw->framebuf || MONOCHROME_LCD) return;
	h = (int)draw->h > DBG_OVERLAY_H ? DBG_OVERLAY_H : (int)draw->h;
	y0 = (int)draw->h - h;
	fill_rect(draw, 0, y0, (int)draw->w, 1, C_ACCENT);
	fill_rect(draw, 0, y0 + 1, (int)draw->w, h - 1, DBG_BG);

	snprintf(line, sizeof line, "K:0X%02X %s S:%u/%u",
	         (unsigned)(dbg_last_key & 0xff), dbg_last_dn ? "DN" : "UP",
	         draw->mrows ? (draw->sel + 1) : 0u, draw->mrows);
	dbg_draw_str3x5(draw, 2, y0 + 3, line, DBG_TXT_COL);

	snprintf(line, sizeof line, "P:%u R:%u CAT:%s",
	         dbg_pres_cnt, draw->rows,
	         (draw->mrows && draw->sel < draw->mrows) ? cat_short_name(entries[draw->sel].cat) : "-");
	dbg_draw_str3x5(draw, 2, y0 + 11, line, DBG_MUT_COL);

	if (dbg_pb_t0) hold_elapsed = now - dbg_pb_t0;
	else if (dbg_key_exit_t0) hold_elapsed = now - dbg_key_exit_t0;

	if (hold_elapsed > 0) {
		unsigned rem_s = (hold_elapsed < DBG_EXIT_HOLD_MS)
			? (unsigned)((DBG_EXIT_HOLD_MS - hold_elapsed + 999u) / 1000u) : 0u;
		snprintf(line, sizeof line, "EXIT HOLD %uS", rem_s);
		dbg_draw_str3x5(draw, 2, y0 + 19, line, DBG_ERR_COL);
	} else if (dbg_shot_until && (int32_t)(dbg_shot_until - now) > 0) {
		dbg_draw_str3x5(draw, 2, y0 + 19, dbg_shot_msg, dbg_shot_ok ? DBG_OK_COL : DBG_ERR_COL);
	} else {
		dbg_shot_until = 0;
		dbg_draw_str3x5(draw, 2, y0 + 19, "0:BMP END5S:EXIT", DBG_MUT_COL);
	}
}

static void draw_row(draw_t *draw, unsigned row_i, int mq_px) {
	unsigned idx = draw->msel + row_i;
	unsigned lw = list_area_w(draw);
	int tmax = text_clip_w(draw);
	int y = (int)(draw->list_y0 + row_i * draw->row_h);
	int ty = y + (int)((draw->row_h - 1 - FONT_H) / 2);
	int iy = y + (int)((draw->row_h - 1 - draw->icon_sz) / 2);
	int selected = (idx == draw->sel);
	const char *label;
	uint8_t cat;

	if (ty < y) ty = y;
	if (iy < y) iy = y;
	if (idx >= draw->mrows) return;

	label = entries[idx].name;
	cat = entries[idx].cat;

	fill_rect(draw, 0, y, (int)lw, (int)draw->row_h, draw->bg_col);

	if (selected) {
		fill_rrect(draw, 2, y, (int)lw - 3, (int)draw->row_h - 1, draw->sel_bg_col);
		fill_rect(draw, 2, y + 2, 2, (int)draw->row_h - 5, C_SEL_PIP);
		draw_icon(draw, (int)draw->icon_x, iy, (int)idx, cat, 1);
		if (str_px_w(label) > tmax)
			draw_str_scroll(draw, (int)draw->text_x, ty, tmax, mq_px, label, draw->sel_text_col);
		else
			draw_str_clip(draw, (int)draw->text_x, ty, tmax, label, draw->sel_text_col);
	} else {
		draw_icon(draw, (int)draw->icon_x, iy, (int)idx, cat, 0);
		draw_str_clip(draw, (int)draw->text_x, ty, tmax, label, draw->text_col);
	}

	/* Divider below row: bright category-colored break on section change, else subtle plum hairline */
	if (row_i + 1 < draw->rows && idx + 1 < draw->mrows) {
		if (entries[idx + 1].cat != cat) {
			fill_rect(draw, 3, y + (int)draw->row_h - 1, (int)lw - 4, 1, cat_color(entries[idx + 1].cat));
		} else if (!selected && idx + 1 != draw->sel) {
			fill_rect(draw, (int)draw->text_x, y + (int)draw->row_h - 1, (int)lw - (int)draw->text_x - 2, 1, C_DIV);
		}
	}
}

static void draw_screen(draw_t *draw, int mq_px) {
	char buf[32];
	unsigned i;
	int hdr_ty = (int)((draw->hdr_h - 1 - FONT_H) / 2);
	int foot_y = (int)(draw->h - draw->foot_h);
	int foot_ty = foot_y + 1 + (int)((draw->foot_h - 1 - FONT_H) / 2);
	if (hdr_ty < 0) hdr_ty = 0;

	fill_rect(draw, 0, 0, (int)draw->w, (int)draw->h, draw->bg_col);

	/* Header bar (hidden completely if $_title is empty) */
	if (draw->hdr_h > 0) {
		fill_rect(draw, 0, 0, (int)draw->w, (int)draw->hdr_h - 1, C_HDR_BG);
		fill_rect(draw, 0, (int)draw->hdr_h - 1, (int)draw->w, 1, C_ACCENT);
		if (draw->mrows > 0) snprintf(buf, sizeof buf, "%u/%u", draw->sel + 1, draw->mrows);
		else snprintf(buf, sizeof buf, "0/0");
		draw_str_r(draw, (int)draw->w - 4, hdr_ty, buf, C_MUTED);
		draw_str_clip(draw, 4, hdr_ty, (int)draw->w - 8 - str_px_w(buf) - 4,
				draw->hdr_title, C_SEL_FG);
	}

	/* Rows (or empty state) */
	if (draw->mrows == 0) {
		int ey = (int)(draw->list_y0 + (draw->rows * draw->row_h) / 2 - FONT_H / 2);
		draw_str(draw, ((int)draw->w - str_px_w("No entries")) / 2, ey, "No entries", C_MUTED);
	} else {
		for (i = 0; i < draw->rows && draw->msel + i < draw->mrows; i++)
			draw_row(draw, i, (draw->msel + i == draw->sel) ? mq_px : 0);
	}

	/* Right-edge proportional scrollbar */
	if (draw->mrows > draw->rows) {
		int track_x = (int)(draw->w - draw->sb_w - 1);
		int track_y = (int)draw->list_y0 + 1;
		int track_h = (int)(draw->rows * draw->row_h) - 2;
		int max_top = (int)(draw->mrows - draw->rows);
		int thumb_h = (track_h * (int)draw->rows) / (int)draw->mrows;
		int thumb_y;
		if (thumb_h < 8) thumb_h = 8;
		if (thumb_h > track_h) thumb_h = track_h;
		thumb_y = track_y + (max_top > 0 ? ((track_h - thumb_h) * (int)draw->msel) / max_top : 0);
		fill_rect(draw, track_x, track_y, (int)draw->sb_w, track_h, C_TRACK);
		fill_rect(draw, track_x, thumb_y, (int)draw->sb_w, thumb_h, C_ACCENT);
	}

	/* Footer bar */
	fill_rect(draw, 0, foot_y, (int)draw->w, 1, C_ACCENT);
	fill_rect(draw, 0, foot_y + 1, (int)draw->w, (int)draw->foot_h - 1, C_HDR_BG);
	snprintf(buf, sizeof buf, "%u game%s", draw->mrows, draw->mrows == 1 ? "" : "s");
	draw_str(draw, 4, foot_ty, buf, C_MUTED);
	if (draw->foot_text[0]) {
		int foot_max_w = (int)draw->w - 8 - str_px_w(buf) - FONT_ADV;
		if (foot_max_w > 0) {
			if (str_px_w(draw->foot_text) > foot_max_w)
				draw_str_clip(draw, (int)draw->w - 4 - foot_max_w, foot_ty, foot_max_w, draw->foot_text, C_SEL_PIP);
			else
				draw_str_r(draw, (int)draw->w - 4, foot_ty, draw->foot_text, C_SEL_PIP);
		}
	}
}

static void draw_menu_adv(draw_t *draw, int adv) {
	if (draw->mrows == 0) return;
	if (adv < 0) {
		if (draw->sel > 0) {
			draw->sel--;
			if (draw->sel < draw->msel) draw->msel = draw->sel;
		} else {
			draw->sel = draw->mrows - 1;
			draw->msel = (draw->mrows > draw->rows) ? (draw->mrows - draw->rows) : 0;
		}
	} else {
		if (draw->sel + 1 < draw->mrows) {
			draw->sel++;
			if (draw->sel - draw->msel >= draw->rows) draw->msel = draw->sel - draw->rows + 1;
		} else {
			draw->sel = 0;
			draw->msel = 0;
		}
	}
}

/* 888 -> 565 */
#define RGB565(v) \
	(((v) >> 8 & 0xf800) | ((v) >> 5 & 0x7e0) | ((v) >> 3 & 0x1f))

static char* item_args(char *p) {
	p += 4;
	while (*p++);
	return p;
}

static void do_fat_init(void) {
#if !LIBC_SDIO && EMBEDDED != 1
	static int init_done = 0;
	if (init_done) return;
	init_done = 1;
	sdio_init();
	if (sdcard_init()) {
		printf("!!! sdcard_init failed\n");
		exit(1);
	}
	fatdata_glob.buf = (uint8_t*)CHIPRAM_ADDR + 0x9000;
	if (fat_init(&fatdata_glob, 0)) {
		printf("!!! fat_init failed\n");
		exit(1);
	}
#endif
}

static int run_binary(draw_t *draw) {
	char *args, *name;
	char *d = (char*)CHIPRAM_ADDR;
	int argc;

	if (draw->mrows == 0 || draw->sel >= draw->mrows) return 0;
	args = item_args(entries[draw->sel].item);
	name = get_first_arg(args);
	if (!name) return 0;
	if (!strcmp(name, "exit")) return 1;

	DBG_LOG("bin: \"%s\"\n", name);
	{
		extract_args_t x = { 0, 1, d + 0x1000 };
		if (!extract_args(0, &x, args, d + 6)) {
			DBG_LOG("too many args\n");
			return 0;
		}
		argc = x.argc;
	}
	*(short*)(d + 4) = argc;
#if MENU_DEBUG
	d += 6; printf("args:");
	while (argc--) {
		printf(" \"%s\"", d);
		while (*d++);
	}
	printf("\n");
#endif
	do_fat_init();
#if EMBEDDED == 1
	return 0;
#else
	{
		unsigned clust, size;
		fat_entry_t *p = fat_find_path(&fatdata_glob, name);
		if (!p || (p->entry.attr & FAT_ATTR_DIR)) {
			DBG_LOG("file not found\n");
			return 0;
		}
		clust = fat_entry_clust(p);
		size = p->entry.size;
		DBG_LOG("start = 0x%x, size = 0x%x\n", clust, size);
		if (size == 0 || clust < 2 || size > (2 << 20) - 0x10000) {
			DBG_LOG("invalid binary\n");
			return 0;
		}
		draw->fatfile.clust = clust;
		draw->fatfile.size = size;
	}
	return 1;
#endif
}

static void drain_events(void) {
	int key, lim = 64;
	while (lim-- > 0 && sys_event(&key) != EVENT_END);
}

int main(int argc, char **argv) {
	char *menu; draw_t draw;
	unsigned key_time[2] = { 0 };
	unsigned scroll_len = 0;
	int redraw = 1, redraw_sel_only = 0;
	uint32_t mq_t0;
	int mq_px = 0;
	int i;
	(void)argc; (void)argv;

	memset(&draw, 0, sizeof draw);
	for (i = 0; i < MAX_ICONS; i++) icon_cache[i].idx = -1;

	{
		FILE *fi;
		fi = fopen(FPBIN_DIR "config.txt", "rb");
		if (!fi) {
			DBG_LOG("config not found\n");
			return 1;
		}
		menu = parse_config(fi, 0x10000);
		fclose(fi);
	}
	if (!menu) return 1;

	draw.menu0 = menu;
	draw.mrows = build_entries(menu);

	if (MENU_DEBUG) {
		unsigned k;
		printf("Menu (%u selectable):\n", draw.mrows);
		for (k = 0; k < draw.mrows; k++)
			printf("%u: [cat %u] \"%s\"\n", k, (unsigned)entries[k].cat, entries[k].name);
	}

	/* Default pinkish accent palette; still honor explicit $_colors in config.txt */
	draw.bg_col = C_BG;
	draw.text_col = C_TEXT;
	draw.sel_bg_col = C_SEL_BG;
	draw.sel_text_col = C_SEL_FG;
	draw.pal[0].u16[0] = C_BG;
	draw.pal[0].u16[1] = C_TEXT;
	draw.pal[1].u16[0] = C_SEL_BG;
	draw.pal[1].u16[1] = C_SEL_FG;
	{
		char *vars = menu + *(uint32_t*)(menu + 4);
		char *args = find_var("_colors", vars);
		copy_cfg_text(draw.hdr_title, sizeof draw.hdr_title,
				find_var("_title", vars), "");
		copy_cfg_text(draw.foot_text, sizeof draw.foot_text,
				find_var("_footer", vars), "");
		if (args) {
			char *d = (char*)CHIPRAM_ADDR;
			extract_args_t x = { 0, 0, d + 0x1000 };
			if (!extract_args(0, &x, args, d + 6)) {
				DBG_LOG("too many args\n");
			} else if (x.argc != 4) {
				DBG_LOG("wrong number of args (%d)\n", x.argc);
			} else {
				unsigned c; char *p = d + 6;
				for (c = 0; c < 4; c++) {
					unsigned v = (unsigned)strtol(p, NULL, 0);
					((uint16_t*)draw.pal)[c] = RGB565(v);
					while (*p++);
				}
				draw.bg_col = draw.pal[0].u16[0];
				draw.text_col = draw.pal[0].u16[1];
				draw.sel_bg_col = draw.pal[1].u16[0];
				draw.sel_text_col = draw.pal[1].u16[1];
			}
		}
	}

	{
		struct sys_display *disp = &sys_data.display;
		int w = disp->w2, h = disp->h2;
		unsigned size = (unsigned)(w * h); uint8_t *p;

		compute_layout(&draw, (unsigned)w, (unsigned)h);
		p = malloc(size * 2 + 31);
		if (!p) return 1;
		draw.framebuf_mem = p;
		p += -(intptr_t)p & 31;
		draw.framebuf = (uint16_t*)p;
	}

	if (MONOCHROME_LCD)
		sys_data.mac &= ~1;
	sys_framebuffer(draw.framebuf);
	sys_start();
	drain_events();

	mq_t0 = sys_timer_ms();

	for (;;) {
		uint32_t now_ms = sys_timer_ms();
		/* Dirty render: flush LCD ONLY when full screen, marquee row, or overlay actually changed */
		if (redraw_sel_only && dbg_on) redraw = 1;
		if (redraw) {
			sys_wait_refresh();
			draw_screen(&draw, mq_px);
			if (dbg_on) { dbg_capture_strip(&draw); dbg_draw_overlay(&draw, now_ms); }
			sys_start_refresh();
			dbg_pres_cnt++;
			redraw = 0;
			redraw_sel_only = 0;
		} else if (redraw_sel_only && draw.mrows > 0 && draw.sel >= draw.msel && draw.sel < draw.msel + draw.rows) {
			sys_wait_refresh();
			draw_row(&draw, draw.sel - draw.msel, mq_px);
			if (dbg_on) { dbg_capture_strip(&draw); dbg_draw_overlay(&draw, now_ms); }
			sys_start_refresh();
			dbg_pres_cnt++;
			redraw_sel_only = 0;
		}

		sys_wait_ms(16);
		if (!(draw.flags & 6)) scroll_len = 0;
		for (;;) {
			int type, key;
			type = sys_event(&key);
#if EMBEDDED == 1
			if (type == EVENT_QUIT) { free(dbg_strip); free(draw.framebuf_mem); return 1; }
#endif
			if (type == EVENT_END) break;
			if (type == EVENT_KEYUP || type == EVENT_KEYDOWN) {
				int down = (type == EVENT_KEYDOWN);
				dbg_last_key = key;
				dbg_last_dn = down;
				if (key == '*') {
					dbg_star_down = down;
					if (down) dbg_star_ms = sys_timer_ms();
				}
				if (key == '#' && down && (dbg_star_down || (dbg_star_ms != 0 && (sys_timer_ms() - dbg_star_ms) < 600u))) {
					dbg_on = !dbg_on;
					dbg_star_ms = 0;
					dbg_pb_armed = dbg_on ? !dbg_decline_pressed() : 0;
					dbg_pb_t0 = 0;
					dbg_key_exit_down = 0;
					dbg_key_exit_t0 = 0;
					redraw = 1;
					continue;
				}
				if (dbg_on && key == '0') {
					if (down) { dbg_take_shot(&draw); redraw = 1; }
					continue;
				}
				if (dbg_on && (key == 0x0f || key == 0x1b)) {
					if (down) {
						if (!dbg_key_exit_down) {
							dbg_key_exit_down = 1;
							dbg_key_exit_t0 = sys_timer_ms();
							redraw = 1;
						}
					} else if (dbg_key_exit_down || dbg_key_exit_t0) {
						dbg_key_exit_down = 0;
						dbg_key_exit_t0 = 0;
						redraw = 1;
					}
					continue;
				}
				if (dbg_on) redraw = 1;
			}
			if (type == EVENT_KEYUP) {
				switch (key) {
				case 0x32:
				case 0x04:
					draw.flags &= ~2; break;
				case 0x35:
				case 0x05:
					draw.flags &= ~4; break;
				}
				continue;
			}
			if (type == EVENT_KEYDOWN) {
				DBG_LOG("key = 0x%02x\n", key);
				switch (key) {
				case 0x32: /* 2 */
				case 0x04: /* UP */
					draw.flags |= 2; draw_menu_adv(&draw, -1);
					key_time[0] = sys_timer_ms();
					mq_t0 = key_time[0]; mq_px = 0;
					redraw = 1;
					break;
				case 0x35: /* 5 */
				case 0x05: /* DOWN */
					draw.flags |= 4; draw_menu_adv(&draw, 1);
					key_time[1] = sys_timer_ms();
					mq_t0 = key_time[1]; mq_px = 0;
					redraw = 1;
					break;
				case 0x01: /* DIAL */
				case 0x08: /* LSOFT */
				case 0x09: /* RSOFT */
				case 0x0d: /* CENTER */
					if (draw.mrows == 0) {
						if (key == 0x09) goto loop_end;
						break;
					}
					if (run_binary(&draw)) goto loop_end;
					drain_events();
					draw.flags &= ~6;
					mq_t0 = sys_timer_ms(); mq_px = 0;
					redraw = 1;
					break;
				}
			}
		}

		/* Overlay-only: 5000 ms Decline / End hold returns cleanly from fpmenu */
		if (dbg_on) {
			uint32_t t = sys_timer_ms();
			int pb = dbg_decline_pressed();
			if (!pb) {
				dbg_pb_armed = 1;
				if (dbg_pb_t0) { dbg_pb_t0 = 0; redraw = 1; }
			} else if (dbg_pb_armed) {
				if (!dbg_pb_t0) { dbg_pb_t0 = t; redraw = 1; }
				else if (t - dbg_pb_t0 >= DBG_EXIT_HOLD_MS) {
					draw.fatfile.size = 0;
					goto loop_end;
				} else {
					redraw = 1;
				}
			}
			if (dbg_key_exit_down && dbg_key_exit_t0) {
				if (t - dbg_key_exit_t0 >= DBG_EXIT_HOLD_MS) {
					draw.fatfile.size = 0;
					goto loop_end;
				}
				redraw = 1;
			}
			if (dbg_shot_until && (int32_t)(dbg_shot_until - t) <= 0) {
				dbg_shot_until = 0;
				redraw = 1;
			}
		}

		/* Auto-repeat while UP/DOWN held */
		if (draw.flags & 6) {
			unsigned k, time = sys_timer_ms();
			unsigned scroll_delay = scroll_len ? 50 : 350;
			for (k = 0; k < 2; k++)
			if ((draw.flags >> k) & 2)
			if (time - key_time[k] > scroll_delay) {
				key_time[k] += scroll_delay;
				draw_menu_adv(&draw, k ? 1 : -1);
				if (scroll_len < 20) scroll_len++;
				mq_t0 = time; mq_px = 0;
				redraw = 1;
			}
		}

		/* Ping-pong marquee update: wakes ONLY when selected overflowing title steps a pixel */
		if (!redraw && draw.mrows > 0 && draw.sel < draw.mrows) {
			int overflow = str_px_w(entries[draw.sel].name) - text_clip_w(&draw);
			if (overflow > 0) {
				int npx = calc_marquee_px(overflow, sys_timer_ms() - mq_t0);
				if (npx != mq_px) {
					mq_px = npx;
					redraw_sel_only = 1;
				}
			} else if (mq_px != 0) {
				mq_px = 0;
				redraw_sel_only = 1;
			}
		}
	}
loop_end:
	free(dbg_strip);
	dbg_strip = NULL;
	dbg_strip_cap = 0;
	free(draw.framebuf_mem);
#if EMBEDDED != 1
	sys_brightness(0);
	if (draw.fatfile.size) {
#if UMS9117
		uint8_t *ram = (uint8_t*)0x80100000;
		uint32_t size = *(uint32_t*)(ram + 0x204) - 0x208;
		void *readbin = ram + 0x208;
#else
		uint8_t *ram = (uint8_t*)((intptr_t)__image_start & 0xfc000000);
		uint32_t size = *(uint32_t*)(ram + 4) - 8;
		void *readbin = ram + 8;
#endif
		uint8_t *dst = (uint8_t*)CHIPRAM_ADDR + 0x4000;
		DBG_LOG("readbin = %p, size = 0x%x\n", readbin, size);
		memcpy(dst, readbin, size);
		clean_dcache();
		invalidate_icache();
		((readbin_t)dst)(draw.fatfile.clust, draw.fatfile.size, ram,
				&fatdata_glob DBG_EXTRA_ARG(&printf));
	}
#endif
	return 0;
}

void keytrn_init(void) {
	uint8_t keymap[64];
	int i, flags = sys_getkeymap(keymap);
	(void)flags;

	for (i = 0; i < 64; i++)
		sys_data.keytrn[0][i] = keymap[i];
	/* ignore combinations with the power key */
	for (i = 0; i < 64; i++)
		sys_data.keytrn[1][i] = 0;
}
