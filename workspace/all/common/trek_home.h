#ifndef MINUI_TREK_HOME_H
#define MINUI_TREK_HOME_H

#include <stdio.h>
#include "defines.h"
#include "api.h"

// Shared by the optional RG28XX launcher and the 640 × 480 Mac preview.
typedef struct {
	TTF_Font *display, *heading, *subheading, *body, *small;
} TrekTheme;

static const SDL_Color trekBackground = {10, 17, 27, 255};
static const SDL_Color trekPanel = {20, 34, 49, 255};
static const SDL_Color trekSelection = {30, 47, 63, 255};
static const SDL_Color trekLine = {54, 72, 87, 255};
static const SDL_Color trekWhite = {250, 241, 223, 255};
static const SDL_Color trekMuted = {180, 195, 212, 255};
static const SDL_Color trekGold = {246, 194, 116, 255};
static const SDL_Color trekCyan = {104, 206, 214, 255};
static const SDL_Color trekCrimson = {228, 122, 108, 255};
static const SDL_Color trekLavender = {164, 152, 220, 255};

static inline void Trek_fill(SDL_Surface* screen, SDL_Rect rect, SDL_Color color) {
	SDL_FillRect(screen, &rect, SDL_MapRGB(screen->format, color.r, color.g, color.b));
}

static inline void Trek_roundRect(SDL_Surface* screen, SDL_Rect box, int r, SDL_Color color) {
	if (r <= 0 || box.w < 2 * r || box.h < 2 * r) {
		Trek_fill(screen, box, color);
		return;
	}
	Uint32 px = SDL_MapRGB(screen->format, color.r, color.g, color.b);
	// Center body + left/right flat strips
	SDL_FillRect(screen, &(SDL_Rect){box.x + r, box.y, box.w - 2 * r, box.h}, px);
	SDL_FillRect(screen, &(SDL_Rect){box.x, box.y + r, r, box.h - 2 * r}, px);
	SDL_FillRect(screen, &(SDL_Rect){box.x + box.w - r, box.y + r, r, box.h - 2 * r}, px);
	// Smooth rounded corners using exact integer circle span
	for (int dy = 0; dy < r; dy++) {
		int y = r - dy - 1;
		int span = 0;
		while ((span + 1) * (span + 1) + y * y <= r * r && span < r) span++;
		if (span <= 0) continue;
		SDL_FillRect(screen, &(SDL_Rect){box.x + r - span, box.y + dy, span, 1}, px);
		SDL_FillRect(screen, &(SDL_Rect){box.x + box.w - r, box.y + dy, span, 1}, px);
		SDL_FillRect(screen, &(SDL_Rect){box.x + r - span, box.y + box.h - 1 - dy, span, 1}, px);
		SDL_FillRect(screen, &(SDL_Rect){box.x + box.w - r, box.y + box.h - 1 - dy, span, 1}, px);
	}
}

static inline void Trek_outline(SDL_Surface* screen, SDL_Rect box, SDL_Color color, int weight) {
	Trek_fill(screen, (SDL_Rect){box.x, box.y, box.w, weight}, color);
	Trek_fill(screen, (SDL_Rect){box.x, box.y + box.h - weight, box.w, weight}, color);
	Trek_fill(screen, (SDL_Rect){box.x, box.y, weight, box.h}, color);
	Trek_fill(screen, (SDL_Rect){box.x + box.w - weight, box.y, weight, box.h}, color);
}

static inline void Trek_roundOutline(SDL_Surface* screen, SDL_Rect box, int r, SDL_Color color, int weight) {
	if (r <= 1) { Trek_outline(screen, box, color, weight); return; }
	Trek_fill(screen, (SDL_Rect){box.x + r, box.y, box.w - 2 * r, weight}, color);
	Trek_fill(screen, (SDL_Rect){box.x + r, box.y + box.h - weight, box.w - 2 * r, weight}, color);
	Trek_fill(screen, (SDL_Rect){box.x, box.y + r, weight, box.h - 2 * r}, color);
	Trek_fill(screen, (SDL_Rect){box.x + box.w - weight, box.y + r, weight, box.h - 2 * r}, color);
	for (int dy = 0; dy < r; dy++) {
		int y = r - dy - 1;
		int outer = 0;
		while ((outer + 1) * (outer + 1) + y * y <= r * r && outer < r) outer++;
		int innerR = r - weight;
		int inner = 0;
		if (innerR > 0 && y < innerR) {
			while ((inner + 1) * (inner + 1) + y * y <= innerR * innerR && inner < innerR) inner++;
		}
		int w = outer - inner;
		if (w <= 0) continue;
		Trek_fill(screen, (SDL_Rect){box.x + r - outer, box.y + dy, w, 1}, color);
		Trek_fill(screen, (SDL_Rect){box.x + box.w - r + inner, box.y + dy, w, 1}, color);
		Trek_fill(screen, (SDL_Rect){box.x + r - outer, box.y + box.h - 1 - dy, w, 1}, color);
		Trek_fill(screen, (SDL_Rect){box.x + box.w - r + inner, box.y + box.h - 1 - dy, w, 1}, color);
	}
}

static inline TTF_Font* Trek_openFont(const char* dir, const char* file, int size, TTF_Font* fallback) {
	char path[MAX_PATH];
	int length = snprintf(path, sizeof(path), "%s/%s", dir, file);
	if (length < 0 || length >= (int)sizeof(path)) return fallback;
	TTF_Font* result = TTF_OpenFont(path, size);
	return result ? result : fallback;
}

static inline const TrekTheme* Trek_theme(const char* dir) {
	static TrekTheme theme;
	if (!theme.display) {
		const char* title = "BarlowCondensed-SemiBold.ttf";
		const char* reading = "AtkinsonHyperlegible-Regular.ttf";
		theme.display = Trek_openFont(dir, title, 54, font.large);
		theme.heading = Trek_openFont(dir, title, 42, font.large);
		theme.subheading = Trek_openFont(dir, title, 32, font.medium);
		theme.body = Trek_openFont(dir, reading, 25, font.medium);
		theme.small = Trek_openFont(dir, reading, 19, font.tiny);
	}
	return &theme;
}

static inline int Trek_text(SDL_Surface* screen, TTF_Font* face, const char* text,
	int x, int y, int width, SDL_Color color) {
	SDL_Surface* label = TTF_RenderUTF8_Blended_Wrapped(face, text, color, width);
	if (!label) return 0;
	SDL_BlitSurface(label, NULL, screen, &(SDL_Rect){x, y, 0, 0});
	int height = label->h;
	SDL_FreeSurface(label);
	return height;
}

static inline int Trek_image(SDL_Surface* screen, const char* dir, const char* filename,
	SDL_Rect box, int preserveRatio) {
	enum { TREK_IMG_CACHE = 16 };
	typedef struct {
		char path[MAX_PATH];
		int w, h, preserveRatio;
		Uint32 format;
		Uint32 stamp;
		SDL_Surface* surface;
	} TrekImgEntry;
	static TrekImgEntry cache[TREK_IMG_CACHE];
	static Uint32 clock = 0;

	char path[MAX_PATH];
	int length = snprintf(path, sizeof(path), "%s/%s", dir, filename);
	if (length < 0 || length >= (int)sizeof(path)) return 0;

	clock++;
	for (int i = 0; i < TREK_IMG_CACHE; i++) {
		TrekImgEntry* e = &cache[i];
		if (e->surface && e->w == box.w && e->h == box.h &&
			e->preserveRatio == preserveRatio && e->format == screen->format->format &&
			strcmp(e->path, path) == 0) {
			e->stamp = clock;
			SDL_Rect dst = {box.x + (box.w - e->surface->w) / 2,
				box.y + (box.h - e->surface->h) / 2, e->surface->w, e->surface->h};
			SDL_BlitSurface(e->surface, NULL, screen, &dst);
			return 1;
		}
	}

	SDL_Surface* original = NULL;
	// The split H700 SDL_image build supports PNG but may omit JPEG decoding.
	if (length >= 4 && strcmp(path + length - 4, ".jpg") == 0) {
		memcpy(path + length - 4, ".png", 4);
		original = IMG_Load(path);
		memcpy(path + length - 4, ".jpg", 4);
	}
	if (!original) original = IMG_Load(path);
	if (!original) return 0;
	SDL_Surface* picture = SDL_ConvertSurface(original, screen->format, 0);
	SDL_FreeSurface(original);
	if (!picture) return 0;

	int drawW = box.w, drawH = box.h;
	if (preserveRatio) {
		float scale = MIN((float)box.w / picture->w, (float)box.h / picture->h);
		drawW = MAX(1, (int)(picture->w * scale));
		drawH = MAX(1, (int)(picture->h * scale));
	}

	SDL_Surface* scaled = picture;
	if (picture->w != drawW || picture->h != drawH) {
		scaled = SDL_CreateRGBSurfaceWithFormat(0, drawW, drawH,
			screen->format->BitsPerPixel, screen->format->format);
		if (scaled) {
			SDL_Rect fill = {0, 0, drawW, drawH};
			SDL_BlitScaled(picture, NULL, scaled, &fill);
			SDL_FreeSurface(picture);
		} else {
			scaled = picture;
		}
	}

	SDL_Rect dst = {box.x + (box.w - drawW) / 2, box.y + (box.h - drawH) / 2, drawW, drawH};
	SDL_BlitScaled(scaled, NULL, screen, &dst);

	// Cache pre-scaled surfaces so card switches and menu returns skip disk/decode.
	if (scaled->w == drawW && scaled->h == drawH) {
		int slot = 0;
		for (int i = 0; i < TREK_IMG_CACHE; i++) {
			if (!cache[i].surface) { slot = i; break; }
			if (cache[i].stamp < cache[slot].stamp) slot = i;
		}
		if (cache[slot].surface) SDL_FreeSurface(cache[slot].surface);
		cache[slot] = (TrekImgEntry){
			.w = box.w, .h = box.h, .preserveRatio = preserveRatio,
			.format = screen->format->format, .stamp = clock, .surface = scaled,
		};
		memcpy(cache[slot].path, path, length + 1);
	} else {
		SDL_FreeSurface(scaled);
	}
	return 1;
}

static inline SDL_Rect Trek_homeCard(int row) {
	return (SDL_Rect){58 + row * 288, 102, 272, 304};
}

static inline void Trek_lcarsFrame(SDL_Surface* screen, const TrekTheme* theme,
	const char* title, const char* badge, SDL_Color topAccent) {
	Trek_fill(screen, (SDL_Rect){0, 0, screen->w, screen->h}, trekBackground);
	// Top-left sweeping LCARS elbow + right endcap bar
	Trek_roundRect(screen, (SDL_Rect){14, 14, 612, 42}, 18, topAccent);
	Trek_fill(screen, (SDL_Rect){14, 38, 24, 428}, topAccent);
	Trek_fill(screen, (SDL_Rect){38, 46, 588, 420}, trekBackground);
	// Segmented left rail blocks (gold -> cyan -> coral -> lavender)
	Trek_fill(screen, (SDL_Rect){14, 130, 24, 6}, trekBackground);
	Trek_fill(screen, (SDL_Rect){14, 136, 24, 104}, trekCyan);
	Trek_fill(screen, (SDL_Rect){14, 240, 24, 6}, trekBackground);
	Trek_fill(screen, (SDL_Rect){14, 246, 24, 114}, trekCrimson);
	Trek_fill(screen, (SDL_Rect){14, 360, 24, 6}, trekBackground);
	Trek_fill(screen, (SDL_Rect){14, 366, 24, 100}, trekLavender);
	// Carve out title slot & dynamically size right endcap pill to badge text
	int bw = 0, bh = 0;
	if (badge && badge[0]) TTF_SizeUTF8(theme->small, badge, &bw, &bh);
	int rightCapW = (badge && badge[0]) ? MAX(104, bw + 30) : 28;
	Trek_fill(screen, (SDL_Rect){136, 14, 626 - 136 - rightCapW, 42}, trekBackground);
	char clipped[128];
	GFX_truncateText(theme->heading, title, clipped, 626 - 148 - rightCapW - 10, 0);
	Trek_text(screen, theme->heading, clipped, 148, 12, 626 - 148 - rightCapW - 4, trekWhite);
	if (badge && badge[0]) {
		int pillX = 626 - rightCapW;
		int bx = pillX + (rightCapW - bw) / 2;
		int by = 14 + (32 - bh) / 2 + 1;
		Trek_text(screen, theme->small, badge, bx, by, bw + 4, trekBackground);
	}
}

static inline void Trek_drawHome(SDL_Surface* screen, int selected, const char* assetDir) {
	const TrekTheme* theme = Trek_theme(assetDir);
	const char* names[] = {"ENCYCLOPEDIA", "MISSIONS"};
	const char* images[] = {"home-carina.jpg", "home-earthrise.jpg"};
	const char* subtitles[] = {"Crews, ships & episodes", "Play classic Star Trek games"};
	SDL_Color accents[] = {trekGold, trekCyan};
	Trek_lcarsFrame(screen, theme, "STAR TREK", "LCARS 47", trekGold);

	for (int i = 0; i < 2; i++) {
		SDL_Rect box = Trek_homeCard(i);
		int active = i == selected;
		Trek_roundRect(screen, box, 12, active ? trekSelection : trekPanel);
		Trek_image(screen, assetDir, images[i], (SDL_Rect){box.x + 6, box.y + 6, box.w - 12, 198}, 0);
		Trek_roundOutline(screen, box, 12, active ? accents[i] : trekLine, active ? 3 : 1);
		Trek_roundRect(screen, (SDL_Rect){box.x + 6, box.y + 214, 6, 70}, 3, accents[i]);
		Trek_text(screen, theme->subheading, names[i], box.x + 20, box.y + 218, 240,
			active ? accents[i] : trekWhite);
		Trek_text(screen, theme->small, subtitles[i], box.x + 20, box.y + 256, 238, trekMuted);
	}
	Trek_text(screen, theme->small, "A  OPEN", 548, 438, 72, trekGold);
}

static inline SDL_Color Trek_powerColor(int pct, int charging) {
	if (pct >= 0 && pct <= 20) return trekCrimson;
	if (pct >= 80 || (charging && pct >= 100)) return trekCyan;
	return trekGold;
}

static inline void Trek_drawBatteryBadge(SDL_Surface* screen, const TrekTheme* theme,
	int x, int y, int pct, int charging) {
	SDL_Color accent = Trek_powerColor(pct, charging);
	const int segments = 5;
	const int segW = 8, segH = 12, gap = 3;
	int lit = pct < 0 ? 0 : (pct * segments + 50) / 100;
	if (pct > 0 && lit == 0) lit = 1;
	if (lit > segments) lit = segments;
	for (int i = 0; i < segments; i++) {
		Trek_roundRect(screen, (SDL_Rect){x + i * (segW + gap), y + 4, segW, segH}, 2,
			i < lit ? accent : trekLine);
	}
	char label[24];
	if (pct >= 0 && charging) snprintf(label, sizeof(label), "CHG %d%%", pct);
	else if (pct >= 0) snprintf(label, sizeof(label), "%d%%", pct);
	else if (charging) snprintf(label, sizeof(label), "CHG");
	else snprintf(label, sizeof(label), "PWR");
	Trek_text(screen, theme->small, label, x + segments * (segW + gap) + 6, y - 1, 110,
		charging ? trekGold : trekMuted);
}

static inline void Trek_drawCharging(SDL_Surface* screen, const char* assetDir, int pct) {
	const TrekTheme* theme = Trek_theme(assetDir);
	int full = (pct >= 100);
	SDL_Color accent = Trek_powerColor(pct, 1);
	Trek_lcarsFrame(screen, theme, "POWER STATUS", full ? "FULL" : "CHARGING", accent);

	SDL_Rect card = {58, 108, 558, 286};
	Trek_roundRect(screen, card, 14, trekPanel);
	Trek_roundOutline(screen, card, 14, trekLine, 1);
	Trek_roundRect(screen, (SDL_Rect){card.x + 6, card.y + 18, 8, card.h - 36}, 4, accent);

	char pctText[16];
	if (pct >= 0) snprintf(pctText, sizeof(pctText), "%d%%", pct);
	else snprintf(pctText, sizeof(pctText), "---");

	int tw = 0, th = 0;
	TTF_SizeUTF8(theme->display, pctText, &tw, &th);
	Trek_text(screen, theme->small, "EPS POWER RESERVE", card.x + 36, card.y + 28, 300, trekMuted);
	Trek_text(screen, theme->display, pctText, card.x + (card.w - tw) / 2, card.y + 62, tw + 16, accent);

	// 20-segment LCARS charge bar
	const int segments = 20;
	const int barX = card.x + 36;
	const int barY = card.y + 158;
	const int barW = card.w - 64;
	const int gap = 4;
	const int segW = (barW - gap * (segments - 1)) / segments;
	const int segH = 44;
	int lit = pct < 0 ? 0 : (pct * segments + 50) / 100;
	if (pct > 0 && lit == 0) lit = 1;
	if (lit > segments) lit = segments;
	for (int i = 0; i < segments; i++) {
		SDL_Rect seg = {barX + i * (segW + gap), barY, segW, segH};
		Trek_roundRect(screen, seg, 4, i < lit ? accent : trekSelection);
		if (i >= lit) Trek_roundOutline(screen, seg, 4, trekLine, 1);
	}

	const char* status = full
		? "RESERVE AT MAXIMUM  ·  SAFE TO UNPLUG"
		: (pct >= 0 && pct <= 20
			? "RESERVE CRITICAL  ·  EXTERNAL POWER ENGAGED"
			: "EXTERNAL POWER ENGAGED  ·  CHARGING");
	Trek_text(screen, theme->small, status, card.x + 36, card.y + 228, barW, trekMuted);

	const char* resumeHint = "ANY BUTTON  RESUME";
	int rw = 0, rh = 0;
	TTF_SizeUTF8(theme->small, resumeHint, &rw, &rh);
	Trek_text(screen, theme->small, "POWER  SLEEP", 58, 438, 180, trekWhite);
	Trek_text(screen, theme->small, resumeHint, 620 - rw, 438, rw + 8, trekGold);
}

static inline void Trek_drawWelcome(SDL_Surface* screen, const char* assetDir,
	const char* greeting, int progressPct) {
	const TrekTheme* theme = Trek_theme(assetDir);
	Trek_lcarsFrame(screen, theme, "STARFLEET OS", "LCARS 47", trekGold);

	SDL_Rect card = {58, 108, 558, 286};
	Trek_roundRect(screen, card, 14, trekPanel);
	Trek_roundOutline(screen, card, 14, trekLine, 1);
	Trek_roundRect(screen, (SDL_Rect){card.x + 6, card.y + 18, 8, card.h - 36}, 4, trekCyan);

	const char* eyebrow = "UNITED FEDERATION OF PLANETS  ·  PERSONAL PADD";
	Trek_text(screen, theme->small, eyebrow, card.x + 36, card.y + 28, card.w - 64, trekMuted);

	int tw = 0, th = 0;
	TTF_SizeUTF8(theme->display, greeting, &tw, &th);
	Trek_text(screen, theme->display, greeting, card.x + (card.w - tw) / 2, card.y + 74, tw + 20, trekGold);

	const char* sub = progressPct >= 100
		? "AUTHORIZATION CONFIRMED  ·  READY"
		: "AUTHORIZATION CONFIRMED  ·  INITIALIZING";
	int sw = 0, sh = 0;
	TTF_SizeUTF8(theme->small, sub, &sw, &sh);
	Trek_text(screen, theme->small, sub, card.x + (card.w - sw) / 2, card.y + 148, sw + 16, trekWhite);

	// 20-segment animated LCARS boot bar
	const int segments = 20;
	const int barX = card.x + 36;
	const int barY = card.y + 200;
	const int barW = card.w - 64;
	const int gap = 4;
	const int segW = (barW - gap * (segments - 1)) / segments;
	const int segH = 34;
	int lit = (progressPct * segments + 50) / 100;
	if (lit > segments) lit = segments;
	for (int i = 0; i < segments; i++) {
		SDL_Rect seg = {barX + i * (segW + gap), barY, segW, segH};
		SDL_Color color = (i < lit) ? (i < 12 ? trekGold : trekCyan) : trekSelection;
		Trek_roundRect(screen, seg, 4, color);
		if (i >= lit) Trek_roundOutline(screen, seg, 4, trekLine, 1);
	}

	const char* skipHint = "ANY BUTTON  SKIP";
	int kw = 0, kh = 0;
	TTF_SizeUTF8(theme->small, skipHint, &kw, &kh);
	Trek_text(screen, theme->small, "STARDATE READY", 58, 438, 220, trekMuted);
	Trek_text(screen, theme->small, skipHint, 620 - kw, 438, kw + 8, trekGold);
}

static inline void Trek_drawPowerOff(SDL_Surface* screen, const char* assetDir,
	const char* title, const char* badge, const char* headline, const char* sub,
	SDL_Color accent) {
	const TrekTheme* theme = Trek_theme(assetDir);
	Trek_lcarsFrame(screen, theme, title, badge, accent);

	SDL_Rect card = {58, 118, 558, 256};
	Trek_roundRect(screen, card, 14, trekPanel);
	Trek_roundOutline(screen, card, 14, trekLine, 1);
	Trek_roundRect(screen, (SDL_Rect){card.x + 6, card.y + 18, 8, card.h - 36}, 4, accent);

	int hw = 0, hh = 0;
	TTF_SizeUTF8(theme->display, headline, &hw, &hh);
	Trek_text(screen, theme->display, headline, card.x + (card.w - hw) / 2, card.y + 62, hw + 20, accent);

	int sw = 0, sh = 0;
	TTF_SizeUTF8(theme->small, sub, &sw, &sh);
	Trek_text(screen, theme->small, sub, card.x + (card.w - sw) / 2, card.y + 140, sw + 16, trekMuted);

	// 12-segment horizontal status bar
	const int segments = 12;
	const int barX = card.x + 118;
	const int barY = card.y + 188;
	const int barW = card.w - 236;
	const int gap = 5;
	const int segW = (barW - gap * (segments - 1)) / segments;
	for (int i = 0; i < segments; i++) {
		Trek_roundRect(screen, (SDL_Rect){barX + i * (segW + gap), barY, segW, 12}, 3, accent);
	}

	Trek_text(screen, theme->small, "STARFLEET OS", 58, 438, 200, trekMuted);
}

#endif
