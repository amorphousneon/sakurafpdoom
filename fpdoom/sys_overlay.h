/* Shared *+# diagnostic overlay, clean 24-bit BMP screenshot (key '0'),
 * and 5000 ms Decline-hold exit for all fpdoom-based game runners.
 *
 * Included by fpdoom/syscode.c unless NO_SYS_OVERLAY is defined
 * (fpmenu defines -DNO_SYS_OVERLAY since it has its own overlay).
 * Zero idle overhead when closed: restores the clean bottom strip after
 * each LCD refresh so partial-redraw engines never retain ghost pixels. */
#ifndef FPDOOM_SYS_OVERLAY_H
#define FPDOOM_SYS_OVERLAY_H

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>

int keypad_read_pb(void);

#define OV_HEIGHT        26
#define OV_EXIT_HOLD_MS  5000u
#define OV_BG            0x1082
#define OV_ACCENT        0xFB56
#define OV_TXT           0xFFFF
#define OV_MUT           0xBD16
#define OV_OK            0x07E0
#define OV_ERR           0xF800

static uint16_t *ov_fb = NULL;
static uint16_t *ov_strip = NULL;
static uint16_t *ov_strip_fb = NULL;
static int ov_strip_stride = 0;
static int ov_strip_x0 = 0;
static int ov_strip_w = 0;
static unsigned ov_strip_cap = 0;
static int ov_strip_valid = 0;
static int ov_strip_y0 = 0;
static int ov_strip_h = 0;

static int ov_on = 0;
static int ov_dirty = 0;
static int ov_star_down = 0;
static uint32_t ov_star_ms = 0;
static int ov_swallow_hash = 0;
static int ov_swallow_zero = 0;
static int ov_last_key = 0;
static int ov_last_dn = 0;
static unsigned ov_frames = 0;
static unsigned ov_fps = 0;
static unsigned ov_fps_n = 0;
static uint32_t ov_fps_t0 = 0;

static void (*ov_exit_hook)(void) = NULL;

void ov_set_exit_hook(void (*fn)(void)) { ov_exit_hook = fn; }

int ov_is_active(void) {
	int r = ov_on || ov_dirty;
	if (!ov_on) ov_dirty = 0;
	return r;
}

static int ov_shot_next = 0;
static int ov_shot_ok = 0;
static uint32_t ov_shot_until = 0;
static char ov_shot_msg[24] = "";

static int ov_pb_armed = 0;
static uint32_t ov_pb_t0 = 0;

static uint16_t ov_glyph3x5(int c) {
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

static void ov_draw_str3x5(uint16_t *fb, int stride, int vw, int h, int x, int y, const char *s, uint16_t col) {
	if (!s) return;
	for (; *s; s++, x += 4) {
		uint16_t g = ov_glyph3x5((unsigned char)*s);
		int r, c;
		if (x >= vw) break;
		for (r = 0; r < 5; r++) {
			int yy = y + r;
			unsigned bits = (g >> ((4 - r) * 3)) & 7u;
			if (yy < 0 || yy >= h || !bits) continue;
			for (c = 0; c < 3; c++) {
				int xx = x + c;
				if (xx >= 0 && xx < vw && (bits & (4u >> c)))
					fb[yy * stride + xx] = col;
			}
		}
	}
}

static void ov_geom(int *ox, int *vw, int *vh, int *stride) {
	int w1 = sys_data.display.w1;
	int h1 = sys_data.display.h1;
	int w2 = sys_data.display.w2;
	int h2 = sys_data.display.h2;
	int s = w2 > 0 ? w2 : w1;
	int w = (w1 > 0 && w1 <= s) ? w1 : s;
	int h = (h1 > 0 && h2 > 0 && h1 < h2) ? h1 : (h2 > 0 ? h2 : h1);
	*ox = (w2 > w) ? ((w2 - w) >> 1) : 0;
	*vw = w;
	*vh = h;
	*stride = s;
}

/* Read raw unrotated *, #, 0 matrix indices carried across part1->part2 in sys_data.ov_keys. */
static int ov_raw_char(uint32_t raw_k) {
	uint32_t ok = sys_data.ov_keys;
	if ((ok >> 24) != 0xA5u || raw_k >= 64u) return 0;
	if (raw_k == (ok & 0xffu)) return '*';
	if (raw_k == ((ok >> 8) & 0xffu)) return '#';
	if (raw_k == ((ok >> 16) & 0xffu)) return '0';
	return 0;
}

static int ov_save_bmp(const uint16_t *fb) {
#if LIBC_SDIO
	int ox, pw, ph, stride;
	uint32_t row_bytes, row_stride, img_size, file_size;
	uint8_t *rowbuf, hdr[54];
	char path[64];
	int tries, idx = ov_shot_next, ok = 0, err = 1;
	ov_geom(&ox, &pw, &ph, &stride);
	if (!fb || pw <= 0 || ph <= 0 || pw > 1024 || ph > 1024 || stride < pw) return -1;
	row_bytes = (uint32_t)pw * 3u;
	row_stride = (row_bytes + 3u) & ~3u;
	img_size = row_stride * (uint32_t)ph;
	file_size = 54u + img_size;
	rowbuf = malloc(row_stride);
	if (!rowbuf) return -2;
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
	if (row_stride > row_bytes) memset(rowbuf + row_bytes, 0, row_stride - row_bytes);

	/* Leading '/' is required because runners launched with --dir games/... change fatdata->curdir.
	 * Filename must be strict 8.3 (microfat make_dos_name rejects names > 8 chars before '.'). */
	for (tries = 0; tries < 2 && !ok; tries++) {
		const char *fmt = (tries == 0) ? ("/" FPBIN_DIR "shots/SHOT%04d.BMP") : ("/" FPBIN_DIR "SHOT%04d.BMP");
		FILE *f;
		int i, y, x, found = 0;
		idx = ov_shot_next;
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
		if (!found) { err = 6; continue; }
		f = fopen(path, "wb");
		if (!f) { err = 3; continue; }
		ok = (fwrite(hdr, 1, 54, f) == 54);
		if (!ok) err = 4;
		for (y = ph - 1; ok && y >= 0; y--) {
			const uint16_t *src = (ov_strip_valid && ov_strip && ov_strip_fb == fb &&
			                       ov_strip_w == pw && y >= ov_strip_y0 && y < ov_strip_y0 + ov_strip_h)
				? ov_strip + (unsigned)(y - ov_strip_y0) * (unsigned)pw
				: fb + (unsigned)y * (unsigned)stride + ox;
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
			if (fwrite(rowbuf, 1, row_stride, f) != row_stride) { ok = 0; err = 4; }
		}
		if (fclose(f) != 0) { ok = 0; err = 5; }
		if (ok) ov_shot_next = idx + 1;
	}
	free(rowbuf);
	return ok ? 1 : -err;
#else
	(void)fb;
	return -9;
#endif
}

static void ov_set_fb(void *base) {
	ov_fb = (uint16_t *)base;
	ov_strip_valid = 0;
}

static void ov_restore_strip(void) {
	int y;
	if (!ov_strip_valid || !ov_strip_fb || !ov_strip || ov_strip_stride <= 0 || ov_strip_w <= 0) return;
	for (y = 0; y < ov_strip_h; y++) {
		memcpy(ov_strip_fb + (unsigned)(ov_strip_y0 + y) * (unsigned)ov_strip_stride + ov_strip_x0,
		       ov_strip + (unsigned)y * (unsigned)ov_strip_w,
		       (unsigned)ov_strip_w * sizeof(uint16_t));
	}
	ov_strip_valid = 0;
}

static void ov_before_refresh(void) {
	int ox, w, h, stride, ovh, y0, y;
	unsigned need;
	uint32_t now;
	uint16_t *vfb;
	char line[36];
	if (!ov_on || !ov_fb || (sys_data.mac & 0x100)) return;
	ov_geom(&ox, &w, &h, &stride);
	if (w <= 0 || h <= 0 || stride < w) return;
	now = sys_timer_ms();
	ov_frames++;
	ov_fps_n++;
	if (!ov_fps_t0) ov_fps_t0 = now;
	else if (now - ov_fps_t0 >= 1000u) {
		ov_fps = (ov_fps_n * 1000u) / (now - ov_fps_t0);
		ov_fps_n = 0;
		ov_fps_t0 = now;
	}

	ovh = h > OV_HEIGHT ? OV_HEIGHT : h;
	y0 = h - ovh;
	need = (unsigned)w * (unsigned)ovh;
	if (need > ov_strip_cap) {
		uint16_t *ns = malloc(need * sizeof(uint16_t));
		if (ns) { free(ov_strip); ov_strip = ns; ov_strip_cap = need; }
	}
	if (!ov_strip || ov_strip_cap < need) return;
	for (y = 0; y < ovh; y++) {
		memcpy(ov_strip + (unsigned)y * (unsigned)w,
		       ov_fb + (unsigned)(y0 + y) * (unsigned)stride + ox,
		       (unsigned)w * sizeof(uint16_t));
	}
	ov_strip_fb = ov_fb;
	ov_strip_stride = stride;
	ov_strip_x0 = ox;
	ov_strip_w = w;
	ov_strip_y0 = y0;
	ov_strip_h = ovh;
	ov_strip_valid = 1;

	/* Draw inside the visible LCD window (width w, stride stride) */
	vfb = ov_fb + ox;
	for (y = y0; y < y0 + ovh; y++) {
		uint16_t col = (y == y0) ? OV_ACCENT : OV_BG;
		uint16_t *row = vfb + y * stride;
		int x;
		for (x = 0; x < w; x++) row[x] = col;
	}

	snprintf(line, sizeof line, "K:0X%02X %s F:%u",
	         (unsigned)(ov_last_key & 0xff), ov_last_dn ? "DN" : "UP", ov_fps);
	ov_draw_str3x5(vfb, stride, w, h, 2, y0 + 3, line, OV_TXT);

	snprintf(line, sizeof line, "P:%u %dX%d", ov_frames, w, h);
	ov_draw_str3x5(vfb, stride, w, h, 2, y0 + 11, line, OV_MUT);

	if (ov_pb_t0) {
		uint32_t el = now - ov_pb_t0;
		unsigned rem = (el < OV_EXIT_HOLD_MS) ? (unsigned)((OV_EXIT_HOLD_MS - el + 999u) / 1000u) : 0u;
		snprintf(line, sizeof line, "EXIT HOLD %uS", rem);
		ov_draw_str3x5(vfb, stride, w, h, 2, y0 + 19, line, OV_ERR);
	} else if (ov_shot_until && (int32_t)(ov_shot_until - now) > 0) {
		ov_draw_str3x5(vfb, stride, w, h, 2, y0 + 19, ov_shot_msg, ov_shot_ok ? OV_OK : OV_ERR);
	} else {
		ov_shot_until = 0;
		ov_draw_str3x5(vfb, stride, w, h, 2, y0 + 19, "0:BMP END5S:EXIT", OV_MUT);
	}
}

static void ov_tick_exit(void) {
	uint32_t t;
	int pb;
	if (!ov_on) return;
	t = sys_timer_ms();
	pb = keypad_read_pb() ? 1 : 0;
	if (!pb) {
		ov_pb_armed = 1;
		ov_pb_t0 = 0;
	} else if (ov_pb_armed) {
		if (!ov_pb_t0) ov_pb_t0 = t;
		else if (t - ov_pb_t0 >= OV_EXIT_HOLD_MS) {
			sys_wait_refresh();
			if (ov_exit_hook) ov_exit_hook();
			exit(0);
		}
	}
}

/* Intercept raw unrotated *, #, 0 directly from sys_data.keymap_addr BEFORE keytrn[] remaps them.
 * Returns 1 if the key event should be swallowed by the overlay. */
static int ov_on_raw_key(uint32_t raw_k, int down) {
	int ch = ov_raw_char(raw_k);
	if (ch == '*') {
		ov_last_key = ch;
		ov_last_dn = down;
		ov_star_down = down;
		if (down) ov_star_ms = sys_timer_ms();
		return 0;
	}
	if (ch == '#') {
		ov_last_key = ch;
		ov_last_dn = down;
		if (!down) {
			if (ov_swallow_hash) {
				ov_swallow_hash = 0;
				return 1;
			}
			return 0;
		}
		if (ov_star_down || (ov_star_ms != 0 && (sys_timer_ms() - ov_star_ms) < 1000u)) {
			ov_on = !ov_on;
			ov_star_ms = 0;
			ov_swallow_hash = 1;
			ov_pb_armed = ov_on ? !keypad_read_pb() : 0;
			ov_pb_t0 = 0;
			if (ov_on) {
				ov_fps = 0;
				ov_fps_n = 0;
				ov_fps_t0 = 0;
			} else {
				ov_star_down = 0;
				ov_restore_strip();
				ov_dirty = 1;
			}
			return 1;
		}
		return 0;
	}
	if (ch == '0') {
		if (!down && ov_swallow_zero) {
			ov_last_key = ch;
			ov_last_dn = 0;
			ov_swallow_zero = 0;
			return 1;
		}
		if (ov_on && down) {
			int rc = ov_save_bmp(ov_fb);
			ov_last_key = ch;
			ov_last_dn = 1;
			ov_swallow_zero = 1;
			ov_shot_ok = (rc > 0);
			if (rc > 0) snprintf(ov_shot_msg, sizeof ov_shot_msg, "BMP OK");
			else snprintf(ov_shot_msg, sizeof ov_shot_msg, "BMP E%d", -rc);
			ov_shot_until = sys_timer_ms() + 2000u;
			return 1;
		}
	}
	return 0;
}

static void ov_note_mapped_key(int key, int down) {
	ov_last_key = key;
	ov_last_dn = down;
}

#endif /* FPDOOM_SYS_OVERLAY_H */
