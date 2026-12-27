#include <ctype.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <time.h>

#include "defines.h"
#include "api.h"
#include "msettings.h"
#include "trek_home.h"
#include "trek_sound.h"
#ifdef TREK_MAC_PREVIEW
#include "preview_macos.h"
#endif

typedef struct {
	const char* name;
	const char* text;
	const char* image;
	const char* caption;
	const char* aired;
	const char* teaser;
	int category, show, season, episode, year, popularity;
	int firstLink, linkCount;
} Article;

typedef struct { int year, article, track; } TimedEvent;
typedef struct { int target; const char* label; unsigned char strength; } Connection;

#include "catalog.h"

#define LENGTH(array) ((int)(sizeof(array) / sizeof((array)[0])))
#define ARTICLES_PER_PAGE 8
#define EDGE 32

enum Page { PORTAL, MISSIONS, HOME, DATABASE, CATEGORY, SHOWS, SEASONS, EPISODES, TIMELINES, TIMELINE, RELATED, BOOKMARKS, QUIZ, READING };

typedef struct {
	enum Page page;
	int subject, season, cursor;
} View;

typedef struct {
	int id;
	const char* label;
	int number;
	const char* relation;
	unsigned char strength;
} Item;

static int drawTextRight(SDL_Surface* screen, TTF_Font* face, const char* text,
	int rightX, int y, SDL_Color color) {
	if (!text || !text[0]) return 0;
	int w = 0, h = 0;
	if (TTF_SizeUTF8(face, text, &w, &h) != 0) return 0;
	return Trek_text(screen, face, text, rightX - w, y, w + 4, color);
}

static void drawUpper(char* out, size_t size, const char* src) {
	size_t i = 0;
	for (; src[i] && i + 1 < size; i++) out[i] = (char)toupper((unsigned char)src[i]);
	out[i] = '\0';
}

static SDL_Color timelineColor(int track) {
	if (track < 0 || track >= LENGTH(timelineNames)) return trekGold;
	if (strcmp(timelineNames[track], "Kelvin") == 0) return trekCyan;
	if (strcmp(timelineNames[track], "Mirror Universe") == 0) return trekCrimson;
	return trekGold;
}

static void drawThemeHeader(SDL_Surface* screen, const TrekTheme* theme,
	const char* section, const char* title, const char* meta, SDL_Color accentColor) {
	(void)section;
	char upper[128], badge[64] = "";
	drawUpper(upper, sizeof(upper), title);
	if (meta && meta[0]) drawUpper(badge, sizeof(badge), meta);
	Trek_lcarsFrame(screen, theme, upper, badge[0] ? badge : "LCARS 47", accentColor);
}

static void drawThemeFooter(SDL_Surface* screen, const TrekTheme* theme,
	const char* backLabel, const char* middle, const char* right) {
	char buf[96];
	if (backLabel && backLabel[0]) {
		drawUpper(buf, sizeof(buf), backLabel);
		Trek_text(screen, theme->small, buf, 58, 438, 160, trekWhite);
	}
	if (middle && middle[0]) {
		drawUpper(buf, sizeof(buf), middle);
		int mw = 0;
		TTF_SizeUTF8(theme->small, buf, &mw, NULL);
		Trek_text(screen, theme->small, buf, 340 - mw / 2, 438, mw + 4, trekMuted);
	}
	if (right && right[0]) {
		drawUpper(buf, sizeof(buf), right);
		drawTextRight(screen, theme->small, buf, 616, 438, trekGold);
	}
}

static void formatArticleStats(const Article* article, char* out, size_t size) {
	if (article->show >= 0) {
		if (article->aired && article->season > 0)
			snprintf(out, size, "Season %d  ·  Episode %02d  ·  First aired %s",
				article->season, article->episode, article->aired);
		else if (article->aired)
			snprintf(out, size, "Pilot  ·  First aired %s", article->aired);
		else if (article->season > 0)
			snprintf(out, size, "Season %d  ·  Episode %02d", article->season, article->episode);
		else
			snprintf(out, size, "Pilot");
		return;
	}
	int len = 0;
	if (article->year > 0)
		len += snprintf(out + len, size - len, "Year %d", article->year);
	if (article->image)
		len += snprintf(out + len, size - len, "%sIllustrated", len ? "  ·  " : "");
	if (article->linkCount > 0)
		len += snprintf(out + len, size - len, "%s%d related", len ? "  ·  " : "", article->linkCount);
	if (!len)
		snprintf(out, size, "%s entry", categories[article->category]);
}

static int isBookmarked(int articleId);

static void drawArticle(SDL_Surface* screen, const Article* article, const char* imageDir,
	const char* artDir, int* top, int articleId, int pos, int total) {
	const TrekTheme* theme = Trek_theme(artDir);
	char section[160], upper[160], stats[160], clipped[256];
	if (article->show >= 0 && article->season > 0)
		snprintf(section, sizeof(section), "%s  /  S%d E%02d",
			shows[article->show], article->season, article->episode);
	else if (article->show >= 0)
		snprintf(section, sizeof(section), "%s  /  Pilot", shows[article->show]);
	else snprintf(section, sizeof(section), "%s", categories[article->category]);

	SDL_Color sectionColor = (article->show >= 0) ? trekCyan : trekGold;
	int saved = isBookmarked(articleId);
	char badge[48] = "LCARS 47";
	if (saved && pos > 0 && total > 1)
		snprintf(badge, sizeof(badge), "SAVED %d/%d", pos, total);
	else if (saved)
		snprintf(badge, sizeof(badge), "SAVED");
	else if (pos > 0 && total > 1)
		snprintf(badge, sizeof(badge), "%d / %d", pos, total);
	drawUpper(upper, sizeof(upper), article->name);
	Trek_lcarsFrame(screen, theme, upper, badge, sectionColor);

	formatArticleStats(article, stats, sizeof(stats));
	drawUpper(upper, sizeof(upper), stats);
	GFX_truncateText(theme->small, upper, clipped, 558, 0);
	Trek_text(screen, theme->small, clipped, 58, 70, 558, sectionColor);
	Trek_fill(screen, (SDL_Rect){58, 94, 558, 1}, trekLine);

	int textWidth = 542;
	int barX = 613;
	if (article->image) {
		SDL_Rect portrait = {395, 108, 221, 232};
		Trek_roundRect(screen, (SDL_Rect){391, 104, 229, 240}, 10, trekPanel);
		if (Trek_image(screen, imageDir, article->image, portrait, 1)) {
			Trek_roundOutline(screen, (SDL_Rect){391, 104, 229, 240}, 10, trekLine, 1);
			if (article->caption)
				Trek_text(screen, theme->small, article->caption, 395, 352, 221, trekMuted);
			textWidth = 314;
			barX = 378;
		}
	}

	SDL_Rect viewport = {58, 106, textWidth + 6, 314};
	int last = 0;
	if (article->text) {
		SDL_Surface* prose = TTF_RenderUTF8_Blended_Wrapped(theme->body, article->text, trekWhite, textWidth - 6);
		if (prose) {
			last = MAX(0, prose->h - viewport.h);
			*top = MAX(0, MIN(*top, last));
			SDL_SetClipRect(screen, &viewport);
			SDL_BlitSurface(prose, NULL, screen, &(SDL_Rect){58, viewport.y - *top, 0, 0});
			SDL_SetClipRect(screen, NULL);
			SDL_FreeSurface(prose);
		}
	}
	if (last) {
		int thumb = MAX(18, viewport.h * viewport.h / (last + viewport.h));
		int offset = *top * (viewport.h - thumb) / last;
		Trek_fill(screen, (SDL_Rect){barX, viewport.y, 3, viewport.h}, trekLine);
		Trek_fill(screen, (SDL_Rect){barX, viewport.y + offset, 3, thumb}, sectionColor);
	}
	drawThemeFooter(screen, theme, "B  Back",
		saved ? "Y  Remove saved" : (last ? "Up/Down · Y Save" : "L/R · Y Save"),
		article->linkCount ? "A  Related" : "");
}

static void drawFeaturedShip(SDL_Surface* screen, const Article* article, const char* artDir, int* top) {
	const TrekTheme* theme = Trek_theme(artDir);
	Trek_lcarsFrame(screen, theme, "ENTERPRISE-D", "NCC-1701-D", trekCyan);
	Trek_text(screen, theme->small, isBookmarked(featuredShip) ? "GALAXY CLASS  ·  SAVED" : "GALAXY CLASS", 58, 70, 500, trekGold);
	Trek_fill(screen, (SDL_Rect){58, 94, 558, 1}, trekLine);

	const int photoHeight = 190;
	const int bodyStart = photoHeight + 48;
	SDL_Rect viewport = {58, 106, 558, 314};
	SDL_Surface* prose = TTF_RenderUTF8_Blended_Wrapped(theme->body, article->text, trekWhite, 536);
	int last = MAX(0, bodyStart + (prose ? prose->h : 0) - viewport.h);
	*top = MAX(0, MIN(*top, last));
	int y = viewport.y - *top;
	SDL_SetClipRect(screen, &viewport);
	if (y + photoHeight > viewport.y) {
		SDL_Rect photo = {58, y, 558, photoHeight};
		Trek_roundRect(screen, photo, 10, trekPanel);
		Trek_image(screen, artDir, "enterprise-d.jpg", photo, 0);
		Trek_roundOutline(screen, photo, 10, trekLine, 1);
	}
	Trek_text(screen, theme->small, "Filming model · Joetography LLC", 58, y + photoHeight + 7, 520, trekMuted);
	Trek_fill(screen, (SDL_Rect){58, y + photoHeight + 35, 558, 1}, trekLine);
	if (prose) {
		SDL_BlitSurface(prose, NULL, screen, &(SDL_Rect){58, y + bodyStart, 0, 0});
		SDL_FreeSurface(prose);
	}
	SDL_SetClipRect(screen, NULL);
	if (last) {
		int thumb = viewport.h * viewport.h / (last + viewport.h);
		int offset = *top * (viewport.h - thumb) / last;
		Trek_fill(screen, (SDL_Rect){613, viewport.y, 3, viewport.h}, trekLine);
		Trek_fill(screen, (SDL_Rect){613, viewport.y + offset, 3, thumb}, trekGold);
	}
	drawThemeFooter(screen, theme, "B  Back", "Up / Down  Read", "A  Related");
}

static void drawFigure(SDL_Surface* screen, const Article* article, const char* imageDir,
	const char* artDir, int* top) {
	drawArticle(screen, article, imageDir, artDir, top, -1, 0, 0);
}

static int isTimelineView(const View* view) {
	return view->page == TIMELINE;
}

static void drawClippedTeaser(SDL_Surface* screen, TTF_Font* face, const char* teaser,
	int x, int y, int width, int maxHeight, SDL_Color color);

static void drawTimeline(SDL_Surface* screen, const View* view, const Item* items, int count,
	const char* artDir, const char* imageDir) {
	const TrekTheme* theme = Trek_theme(artDir);
	SDL_Color accentColor = timelineColor(view->subject);
	int start = view->cursor / ARTICLES_PER_PAGE * ARTICLES_PER_PAGE;
	int end = MIN(start + ARTICLES_PER_PAGE, count);
	char title[64], meta[48];
	snprintf(title, sizeof(title), "%s", timelineNames[view->subject]);
	snprintf(meta, sizeof(meta), "%d %s", count, count == 1 ? "EVENT" : "EVENTS");
	drawThemeHeader(screen, theme, "IN-UNIVERSE TIMELINE", title, meta, accentColor);
	for (int i = start; i < end; i++) {
		int y = 92 + (i - start) * 41;
		int active = i == view->cursor;
		Trek_roundRect(screen, (SDL_Rect){58, y, 322, 36}, 8, active ? trekSelection : trekPanel);
		if (active) Trek_roundRect(screen, (SDL_Rect){58, y, 8, 36}, 4, accentColor);
		Trek_fill(screen, (SDL_Rect){74, y, 1, 41}, trekLine);
		Trek_fill(screen, (SDL_Rect){71, y + 15, 7, 7}, active ? accentColor : trekMuted);
		char year[12], label[256];
		snprintf(year, sizeof(year), "%d", items[i].number);
		GFX_truncateText(theme->small, items[i].label, label, 232, 0);
		Trek_text(screen, theme->small, year, 86, y + 7, 52, active ? accentColor : trekMuted);
		Trek_text(screen, theme->small, label, 139, y + 7, 232, active ? trekWhite : trekMuted);
	}
	if (count) {
		SDL_Rect card = {394, 92, 222, 326};
		Trek_roundRect(screen, card, 12, trekPanel);
		Trek_roundOutline(screen, card, 12, accentColor, 1);
		const Item* current = &items[view->cursor];
		const Article* a = &articles[current->id];
		char year[12];
		snprintf(year, sizeof(year), "%d", current->number);
		Trek_text(screen, theme->display, year, 406, 114, 190, accentColor);
		int y = 166;
		if (strcmp(timelineNames[view->subject], "Kelvin") == 0 && current->number == 2233) {
			y += Trek_text(screen, theme->small, "DIVERGENCE", 408, y, 194, accentColor) + 2;
		} else {
			const char* era = current->number < 2150 ? "EARLY EARTH" :
				current->number < 2245 ? "ENTERPRISE ERA" :
				current->number < 2320 ? "TOS / FILM ERA" :
				current->number < 2380 ? "TNG / DS9 / VOY" :
				current->number < 2500 ? "POST-DOMINION" : "31ST–32ND CENTURY";
			y += Trek_text(screen, theme->small, era, 408, y, 194, accentColor) + 2;
		}
		int hasThumb = 0;
		if (a->image && imageDir) {
			SDL_Rect thumb = {408, y, 194, 96};
			if (Trek_image(screen, imageDir, a->image, thumb, 1)) {
				Trek_outline(screen, thumb, trekLine, 1);
				y += 104;
				hasThumb = 1;
			}
		}
		y += 2 + Trek_text(screen, theme->subheading, current->label, 408, y, 194, trekWhite);
		const char* teaser = a->teaser;
		if (!hasThumb && teaser && y + 27 < 386) {
			drawClippedTeaser(screen, theme->small, teaser, 408, y + 4, 194, 386 - (y + 4), trekMuted);
		}
		// Sleek horizontal timeline position bar at bottom of card
		int barX = 408, barY = 398, barW = 194;
		Trek_roundRect(screen, (SDL_Rect){barX, barY, barW, 5}, 2, trekLine);
		int pct = (count > 1) ? (view->cursor * (barW - 14)) / (count - 1) : (barW - 14) / 2;
		Trek_roundRect(screen, (SDL_Rect){barX + pct, barY - 2, 14, 9}, 4, accentColor);
	}
	drawThemeFooter(screen, theme, "B  Back",
		count > ARTICLES_PER_PAGE ? "Left / Right  Page" : "Up / Down  Browse", "A  Open");
}

static int sortPopular = 1;
static int relatedMapMode = 1;
static int bookmarks[64];
static int bookmarkCount = 0;

typedef struct {
	char prompt[160];
	char options[4][96];
	int answer;
	int selected;
	int revealed;
	int score;
	int asked;
	int streak;
} QuizState;

static QuizState quiz;

static void generateQuizQuestion(void) {
	quiz.selected = 0;
	quiz.revealed = 0;
	// 50% relationship questions, 50% timeline year questions
	if ((rand() % 2) == 0 && LENGTH(timeline) >= 4) {
		int idx = rand() % LENGTH(timeline);
		int correctYear = timeline[idx].year;
		const char* eventName = articles[timeline[idx].article].name;
		snprintf(quiz.prompt, sizeof(quiz.prompt), "In what year did “%s” occur?", eventName);
		int used[4] = {correctYear, 0, 0, 0};
		int slot = rand() % 4;
		quiz.answer = slot;
		snprintf(quiz.options[slot], sizeof(quiz.options[slot]), "%d", correctYear);
		int filled = 1;
		for (int guard = 0; guard < 200 && filled < 4; guard++) {
			int pick = timeline[rand() % LENGTH(timeline)].year;
			int dup = 0;
			for (int k = 0; k < filled; k++) if (used[k] == pick) dup = 1;
			if (dup) continue;
			used[filled++] = pick;
			int targetSlot = 0;
			for (int s = 0; s < 4; s++) {
				if (s != slot && quiz.options[s][0] == '\0') { targetSlot = s; break; }
			}
			// Find next unfilled slot cleanly
			for (int s = 0; s < 4; s++) {
				int taken = 0;
				if (s == slot) taken = 1;
				for (int j = 0; j < filled - 1; j++) {
					char tmp[16];
					snprintf(tmp, sizeof(tmp), "%d", used[j]);
					if (strcmp(quiz.options[s], tmp) == 0) taken = 1;
				}
				if (!taken) { targetSlot = s; break; }
			}
			snprintf(quiz.options[targetSlot], sizeof(quiz.options[targetSlot]), "%d", pick);
		}
		return;
	}
	// Relationship question from curated links with explicit labels
	int cand[LENGTH(articles)];
	int candCount = 0;
	for (int i = 0; i < LENGTH(articles); i++) {
		const Article* a = &articles[i];
		for (int j = 0; j < a->linkCount; j++) {
			if (relatedArticles[a->firstLink + j].label) {
				cand[candCount++] = i;
				break;
			}
		}
	}
	if (!candCount) return;
	int src = cand[rand() % candCount];
	const Article* a = &articles[src];
	int target = -1;
	const char* rel = NULL;
	for (int j = 0; j < a->linkCount; j++) {
		Connection c = relatedArticles[a->firstLink + j];
		if (c.label) { target = c.target; rel = c.label; break; }
	}
	snprintf(quiz.prompt, sizeof(quiz.prompt), "%s of %s?", rel, a->name);
	int correctCat = articles[target].category;
	int pool[LENGTH(articles)];
	int poolCount = 0;
	for (int i = 0; i < LENGTH(articles); i++) {
		if (i != target && articles[i].category == correctCat && articles[i].popularity >= 1000)
			pool[poolCount++] = i;
	}
	if (poolCount < 3) {
		for (int i = 0; i < LENGTH(articles) && poolCount < 20; i++)
			if (i != target && articles[i].category >= 0) pool[poolCount++] = i;
	}
	int slot = rand() % 4;
	quiz.answer = slot;
	for (int s = 0; s < 4; s++) quiz.options[s][0] = '\0';
	snprintf(quiz.options[slot], sizeof(quiz.options[slot]), "%s", articles[target].name);
	int picked[3] = {-1, -1, -1};
	int np = 0;
	for (int s = 0; s < 4; s++) {
		if (s == slot) continue;
		int choice = pool[0];
		for (int guard = 0; guard < 100; guard++) {
			int idx = pool[rand() % poolCount];
			int dup = 0;
			for (int k = 0; k < np; k++) if (picked[k] == idx) dup = 1;
			if (!dup) { choice = idx; break; }
		}
		picked[np++] = choice;
		snprintf(quiz.options[s], sizeof(quiz.options[s]), "%s", articles[choice].name);
	}
}

static void startQuiz(void) {
	memset(&quiz, 0, sizeof(quiz));
	generateQuizQuestion();
}

static void drawQuiz(SDL_Surface* screen, const char* artDir) {
	const TrekTheme* theme = Trek_theme(artDir);
	char meta[64];
	snprintf(meta, sizeof(meta), "SCORE %d/%d  ·  STREAK %d", quiz.score, quiz.asked, quiz.streak);
	drawThemeHeader(screen, theme, "TRIVIA QUIZ", "TRIVIA QUIZ", meta, trekCyan);
	SDL_Rect qbox = {58, 92, 558, 96};
	Trek_roundRect(screen, qbox, 12, trekPanel);
	Trek_roundOutline(screen, qbox, 12, trekLine, 1);
	Trek_roundRect(screen, (SDL_Rect){qbox.x + 2, qbox.y + 12, 6, qbox.h - 24}, 3, trekCyan);
	Trek_text(screen, theme->subheading, quiz.prompt, 78, 106, 520, trekWhite);

	for (int i = 0; i < 4; i++) {
		SDL_Rect area = {58, 204 + i * 52, 558, 44};
		int active = (i == quiz.selected);
		SDL_Color border = active ? trekGold : trekLine;
		SDL_Color fillCol = active ? trekSelection : trekPanel;
		SDL_Color textCol = active ? trekWhite : trekMuted;
		if (quiz.revealed) {
			if (i == quiz.answer) {
				border = trekCyan;
				fillCol = (SDL_Color){20, 56, 62, 255};
				textCol = trekWhite;
			} else if (active) {
				border = trekCrimson;
				fillCol = (SDL_Color){64, 28, 30, 255};
				textCol = trekWhite;
			}
		}
		Trek_fill(screen, area, fillCol);
		Trek_outline(screen, area, border, active || (quiz.revealed && i == quiz.answer) ? 2 : 1);
		char num[8], clipped[128];
		snprintf(num, sizeof(num), "%d", i + 1);
		Trek_text(screen, theme->body, num, area.x + 16, area.y + 9, 28, border);
		GFX_truncateText(theme->body, quiz.options[i], clipped, area.w - 64, 0);
		Trek_text(screen, theme->body, clipped, area.x + 48, area.y + 9, area.w - 64, textCol);
	}
	drawThemeFooter(screen, theme, "B  Back",
		quiz.revealed ? (quiz.selected == quiz.answer ? "Correct!" : "Missed it") : "Up / Down  Choose",
		quiz.revealed ? "A  Next" : "A  Answer");
}

static void bookmarkPath(const char* imageDir, char* out, size_t size) {
#ifdef TREK_MAC_PREVIEW
	(void)imageDir;
	const char* home = getenv("HOME");
	snprintf(out, size, "%s/.minui-trek-bookmarks.txt", home ? home : ".");
#else
	snprintf(out, size, "%s/../bookmarks.txt", imageDir);
#endif
}

static int isBookmarked(int articleId) {
	for (int i = 0; i < bookmarkCount; i++)
		if (bookmarks[i] == articleId) return 1;
	return 0;
}

static void saveBookmarks(const char* imageDir) {
	char path[MAX_PATH];
	bookmarkPath(imageDir, path, sizeof(path));
	FILE* fp = fopen(path, "w");
	if (!fp) return;
	for (int i = 0; i < bookmarkCount; i++) {
		const Article* a = &articles[bookmarks[i]];
		fprintf(fp, "%d\t%d\t%d\t%d\t%s\n", a->category, a->show, a->season, a->episode, a->name);
	}
	fclose(fp);
}

static void loadBookmarks(const char* imageDir) {
	bookmarkCount = 0;
	char path[MAX_PATH];
	bookmarkPath(imageDir, path, sizeof(path));
	FILE* fp = fopen(path, "r");
	if (!fp) return;
	int cat = -1, show = -1, season = -1, ep = -1;
	char line[320];
	while (fgets(line, sizeof(line), fp) && bookmarkCount < LENGTH(bookmarks)) {
		size_t len = strlen(line);
		while (len && (line[len - 1] == '\n' || line[len - 1] == '\r')) line[--len] = '\0';
		char name[256] = "";
		if (sscanf(line, "%d\t%d\t%d\t%d\t%255[^\n]", &cat, &show, &season, &ep, name) == 5) {
			for (int i = 0; i < LENGTH(articles); i++) {
				const Article* a = &articles[i];
				if (a->category == cat && a->show == show && a->season == season &&
				    a->episode == ep && strcmp(a->name, name) == 0) {
					if (!isBookmarked(i)) bookmarks[bookmarkCount++] = i;
					break;
				}
			}
		}
	}
	fclose(fp);
}

static void toggleBookmark(const char* imageDir, int articleId) {
	for (int i = 0; i < bookmarkCount; i++) {
		if (bookmarks[i] == articleId) {
			for (int j = i; j + 1 < bookmarkCount; j++) bookmarks[j] = bookmarks[j + 1];
			bookmarkCount--;
			saveBookmarks(imageDir);
			return;
		}
	}
	if (bookmarkCount < LENGTH(bookmarks)) {
		bookmarks[bookmarkCount++] = articleId;
		saveBookmarks(imageDir);
	}
}

static int randomCuratedArticle(void) {
	int candidates[LENGTH(articles)];
	int total = 0;
	for (int i = 0; i < LENGTH(articles); i++) {
		if (articles[i].category >= 0 && articles[i].popularity >= 1000)
			candidates[total++] = i;
	}
	if (!total) return 0;
	return candidates[rand() % total];
}

static int comparePopular(const void* a, const void* b) {
	const Item* ia = (const Item*)a;
	const Item* ib = (const Item*)b;
	int diff = articles[ib->id].popularity - articles[ia->id].popularity;
	if (diff) return diff;
	return strcasecmp(ia->label, ib->label);
}

static int getItems(const View* view, Item* items) {
	int count = 0;
	switch (view->page) {
	case PORTAL:
		items[count++] = (Item){0, "Encyclopedia", 0};
		items[count++] = (Item){1, "Missions", 0};
		break;
	case HOME:
		items[count++] = (Item){0, "Database", 0};
		items[count++] = (Item){1, "Episodes", 0};
		items[count++] = (Item){2, "Timelines", 0};
		items[count++] = (Item){3, "Trivia Quiz", 0};
		break;
	case DATABASE:
		for (int i = 0; i < LENGTH(categories); i++) items[count++] = (Item){i, categories[i], 0};
		break;
	case SHOWS:
		for (int i = 0; i < LENGTH(shows); i++) items[count++] = (Item){i, shows[i], 0};
		break;
	case SEASONS:
		for (int i = 1; i <= showSeasons[view->subject][0]; i++) {
			int season = showSeasons[view->subject][i];
			items[count++] = (Item){season, season ? "Season" : "Pilot", season};
		}
		break;
	case CATEGORY:
	case EPISODES:
		for (int i = 0; i < LENGTH(articles); i++) {
			const Article* a = &articles[i];
			if (view->page == CATEGORY ? a->category == view->subject :
				a->show == view->subject && a->season == view->season)
				items[count++] = (Item){i, a->name, a->episode};
		}
		if (view->page == CATEGORY && sortPopular && count > 1)
			qsort(items, count, sizeof(Item), comparePopular);
		break;
	case TIMELINES:
		for (int i = 0; i < LENGTH(timelineNames); i++) items[count++] = (Item){i, timelineNames[i], 0};
		break;
	case TIMELINE:
		for (int i = 0; i < LENGTH(timeline); i++) {
			if (timeline[i].track != view->subject) continue;
			int id = timeline[i].article;
			items[count++] = (Item){id, articles[id].name, timeline[i].year};
		}
		break;
	case RELATED: {
		const Article* a = &articles[view->subject];
		for (int i = 0; i < a->linkCount; i++) {
			Connection connection = relatedArticles[a->firstLink + i];
			items[count++] = (Item){connection.target, articles[connection.target].name, 0,
				connection.label, connection.strength};
		}
		break;
	}
	case BOOKMARKS:
		for (int i = 0; i < bookmarkCount; i++) {
			int id = bookmarks[i];
			items[count++] = (Item){id, articles[id].name, 0, NULL};
		}
		break;
	case QUIZ:
	case MISSIONS:
	case READING:
		break;
	}
	return count;
}

static int countCategory(int category) {
	int total = 0;
	for (int i = 0; i < LENGTH(articles); i++)
		if (articles[i].category == category) total++;
	return total;
}

static int countEpisodesForShow(int show) {
	int total = 0;
	for (int i = 0; i < LENGTH(articles); i++)
		if (articles[i].show == show) total++;
	return total;
}

static int countEpisodesForSeason(int show, int season) {
	int total = 0;
	for (int i = 0; i < LENGTH(articles); i++)
		if (articles[i].show == show && articles[i].season == season) total++;
	return total;
}

static void timelineStats(int track, int* outCount, int* outMin, int* outMax) {
	int n = 0, lo = 99999, hi = -99999;
	for (int i = 0; i < LENGTH(timeline); i++) {
		if (timeline[i].track != track) continue;
		n++;
		if (timeline[i].year < lo) lo = timeline[i].year;
		if (timeline[i].year > hi) hi = timeline[i].year;
	}
	*outCount = n;
	*outMin = n ? lo : 0;
	*outMax = n ? hi : 0;
}

static SDL_Rect rowArea(const SDL_Surface* screen, enum Page page, int row) {
	(void)screen;
	if (page == PORTAL) return Trek_homeCard(row);
	if (page == HOME)
		return (SDL_Rect){58 + (row % 2) * 288, 96 + (row / 2) * 164, 272, 148};
	if (page == DATABASE)
		return (SDL_Rect){58 + (row % 2) * 284, 78 + (row / 2) * 68, 272, 56};
	if (page == TIMELINES)
		return (SDL_Rect){58, 96 + row * 102, 558, 86};
	return (SDL_Rect){58, 86 + row * 42, 558, 36};
}

static void drawClippedTeaser(SDL_Surface* screen, TTF_Font* face, const char* teaser,
	int x, int y, int width, int maxHeight, SDL_Color color) {
	if (!teaser || maxHeight <= 0) return;
	char first[380];
	const char* stop = strstr(teaser, ". ");
	int len = stop ? (int)(stop - teaser) + 1 : (int)strlen(teaser);
	snprintf(first, sizeof(first), "%.*s", len, teaser);
	SDL_Surface* rendered = TTF_RenderUTF8_Blended_Wrapped(face, first, color, width);
	if (!rendered) return;
	int drawH = rendered->h;
	if (drawH > maxHeight) {
		int singleH = 0;
		TTF_SizeUTF8(face, "Ag", NULL, &singleH);
		if (singleH <= 0) singleH = 20;
		int maxLines = maxHeight / singleH;
		drawH = maxLines > 0 ? MIN(rendered->h, maxLines * singleH) : 0;
	}
	if (drawH > 0) {
		SDL_Rect src = {0, 0, rendered->w, drawH};
		SDL_BlitSurface(rendered, &src, screen, &(SDL_Rect){x, y, 0, 0});
	}
	SDL_FreeSurface(rendered);
}

static void drawCategoryBrowser(SDL_Surface* screen, const View* view, const Item* items, int count,
	const char* artDir, const char* imageDir) {
	const TrekTheme* theme = Trek_theme(artDir);
	int pageCount = (count + ARTICLES_PER_PAGE - 1) / ARTICLES_PER_PAGE;
	int currentPage = view->cursor / ARTICLES_PER_PAGE + 1;
	int start = view->cursor / ARTICLES_PER_PAGE * ARTICLES_PER_PAGE;
	int end = MIN(start + ARTICLES_PER_PAGE, count);
	char meta[64];
	snprintf(meta, sizeof(meta), "%s  ·  %d/%d",
		sortPopular ? "POPULAR" : "A–Z", currentPage, MAX(1, pageCount));
	drawThemeHeader(screen, theme, "DATABASE", categories[view->subject], meta, trekGold);

	for (int i = start; i < end; i++) {
		int y = 92 + (i - start) * 41;
		int active = i == view->cursor;
		Trek_roundRect(screen, (SDL_Rect){58, y, 316, 36}, 8, active ? trekSelection : trekPanel);
		if (active) {
			Trek_roundOutline(screen, (SDL_Rect){58, y, 316, 36}, 8, trekGold, 1);
			Trek_roundRect(screen, (SDL_Rect){61, y + 7, 5, 22}, 2, trekGold);
		}
		char clipped[256];
		GFX_truncateText(theme->body, items[i].label, clipped, 286, 0);
		Trek_text(screen, theme->body, clipped, 76, y + 3, 286, active ? trekWhite : trekMuted);
	}

	if (count) {
		SDL_Rect card = {390, 92, 226, 326};
		Trek_roundRect(screen, card, 12, trekPanel);
		Trek_roundOutline(screen, card, 12, trekGold, 1);
		const Article* a = &articles[items[view->cursor].id];
		int y = 108;
		if (a->image && imageDir) {
			SDL_Rect frame = {406, y, 194, 134};
			Trek_fill(screen, frame, trekBackground);
			if (Trek_image(screen, imageDir, a->image, frame, 1)) {
				Trek_outline(screen, frame, trekLine, 1);
				y += 144;
			}
		}
		char title[128];
		GFX_truncateText(theme->subheading, a->name, title, 194, 0);
		y += Trek_text(screen, theme->subheading, title, 406, y, 194, trekWhite) + 4;
		if (a->teaser && y + 18 < 406)
			drawClippedTeaser(screen, theme->small, a->teaser, 406, y, 194, 406 - y, trekMuted);
	}

	drawThemeFooter(screen, theme, "B  Back",
		sortPopular ? "X  Sort: A–Z" : "X  Sort: Popular",
		count ? "A  Open" : NULL);
}

static void drawSpoke(SDL_Surface* screen, int x0, int y0, int x1, int y1, SDL_Color color, int weight) {
	int dx = abs(x1 - x0), sx = x0 < x1 ? 1 : -1;
	int dy = -abs(y1 - y0), sy = y0 < y1 ? 1 : -1;
	int err = dx + dy;
	int half = weight / 2;
	Uint32 pixel = SDL_MapRGB(screen->format, color.r, color.g, color.b);
	for (;;) {
		SDL_Rect dot = {x0 - half, y0 - half, weight, weight};
		SDL_FillRect(screen, &dot, pixel);
		if (x0 == x1 && y0 == y1) break;
		int e2 = 2 * err;
		if (e2 >= dy) { err += dy; x0 += sx; }
		if (e2 <= dx) { err += dx; y0 += sy; }
	}
}

static void drawStarMap(SDL_Surface* screen, const View* view, const Item* items, int count,
	const char* artDir, const char* imageDir) {
	const TrekTheme* theme = Trek_theme(artDir);
	static TTF_Font *roleFont = NULL, *nameFont = NULL;
	if (!roleFont) {
		roleFont = Trek_openFont(artDir, "AtkinsonHyperlegible-Regular.ttf", 14, theme->small);
		nameFont = Trek_openFont(artDir, "AtkinsonHyperlegible-Regular.ttf", 19, theme->body);
	}
	const Article* center = &articles[view->subject];
	if (view->cursor >= count) ((View*)view)->cursor = MAX(0, count - 1);

	char meta[64];
	snprintf(meta, sizeof(meta), "%d / %d", count ? view->cursor + 1 : 0, count);
	drawThemeHeader(screen, theme, "CONNECTIONS", center->name, meta, trekGold);

	// Compact source strip showing current entry + active link strength
	SDL_Rect strip = {58, 72, 558, 46};
	Trek_roundRect(screen, strip, 10, trekPanel);
	Trek_roundOutline(screen, strip, 10, trekLine, 1);
	if (center->image && imageDir)
		Trek_image(screen, imageDir, center->image, (SDL_Rect){66, 77, 36, 36}, 1);
	char stripLbl[128], clipped[128];
	snprintf(stripLbl, sizeof(stripLbl), "CONNECTIONS FOR %s", center->name);
	drawUpper(clipped, sizeof(clipped), stripLbl);
	GFX_truncateText(theme->small, clipped, stripLbl, 380, 0);
	Trek_text(screen, theme->small, stripLbl, 114, 84, 380, trekMuted);
	if (count > 0) {
		const Item* sel = &items[view->cursor];
		const char* stLbl = sel->strength >= 3 ? "ICONIC" : (sel->strength == 2 ? "MAJOR" : "MENTION");
		drawTextRight(screen, theme->small, stLbl, 602, 84, sel->strength >= 3 ? trekGold : trekCyan);
	}

	// Sliding window of 3 big trading cards (176 x 272)
	int start = 0;
	if (count > 3) {
		start = view->cursor - 1;
		if (start < 0) start = 0;
		if (start > count - 3) start = count - 3;
	}
	int visible = MIN(3, count);
	for (int k = 0; k < visible; k++) {
		int idx = start + k;
		int active = (idx == view->cursor);
		int x = 58 + k * 191;
		int y = 132;
		SDL_Rect card = {x, y, 176, 272};
		const Item* item = &items[idx];
		const Article* target = &articles[item->id];
		SDL_Color accentCol = item->strength >= 3 ? trekGold : (item->strength == 2 ? trekCyan : trekLine);

		Trek_roundRect(screen, card, 14, active ? trekSelection : trekPanel);
		Trek_fill(screen, (SDL_Rect){x + 14, y, 148, 5}, active ? trekGold : accentCol);
		Trek_roundOutline(screen, card, 14, active ? trekGold : trekLine, active ? 3 : 1);

		SDL_Rect photo = {x + 10, y + 14, 156, 150};
		Trek_fill(screen, photo, trekBackground);
		if (target->image && imageDir)
			Trek_image(screen, imageDir, target->image, photo, 1);
		Trek_outline(screen, photo, trekLine, 1);

		const char* rawRole = item->relation ? item->relation :
			(target->category >= 0 ? categories[target->category] : "Episode");
		char role[48], shortRole[64];
		drawUpper(role, sizeof(role), rawRole);
		GFX_truncateText(roleFont, role, shortRole, 154, 0);
		Trek_text(screen, roleFont, shortRole, x + 12, y + 174, 154,
			active ? trekGold : (item->strength >= 2 ? trekCyan : trekMuted));

		char cardName[128];
		snprintf(cardName, sizeof(cardName), "%s", target->name);
		char* paren = strstr(cardName, " (");
		if (paren && target->category >= 0 && strcmp(categories[target->category], "Series & Films") == 0)
			*paren = '\0';
		drawClippedTeaser(screen, nameFont, cardName, x + 12, y + 196, 154, 62,
			active ? trekWhite : trekMuted);
	}

	drawThemeFooter(screen, theme, "B  BACK", "X LIST · Y CENTER", count ? "A  READ" : NULL);
}

static void drawList(SDL_Surface* screen, const View* view, const Item* items, int count,
	const char* artDir, const char* imageDir) {
	if (view->page == PORTAL) {
		Trek_drawHome(screen, view->cursor, artDir);
		return;
	}
	if (view->page == QUIZ) {
		drawQuiz(screen, artDir);
		return;
	}
	if (view->page == RELATED && relatedMapMode && count > 0) {
		drawStarMap(screen, view, items, count, artDir, imageDir);
		return;
	}
	if (view->page == CATEGORY) {
		drawCategoryBrowser(screen, view, items, count, artDir, imageDir);
		return;
	}
	const TrekTheme* theme = Trek_theme(artDir);
	if (view->page == MISSIONS) {
		drawThemeHeader(screen, theme, "STAR TREK", "Missions", NULL, trekCyan);
		SDL_Rect card = {58, 108, 558, 126};
		Trek_roundRect(screen, card, 12, trekPanel);
		Trek_roundOutline(screen, card, 12, trekLine, 1);
		Trek_roundRect(screen, (SDL_Rect){card.x + 3, card.y + 14, 6, card.h - 28}, 3, trekCyan);
		Trek_text(screen, theme->body,
			"On your RG28XX, this opens the classic Star Trek game list from your SD card.",
			82, 140, 514, trekWhite);
		drawThemeFooter(screen, theme, "B  BACK", NULL, NULL);
		return;
	}
	if (isTimelineView(view)) {
		drawTimeline(screen, view, items, count, artDir, imageDir);
		return;
	}
	const char* section = "STAR TREK";
	const char* title = "Encyclopedia";
	char meta[64] = "";
	SDL_Color accentColor = trekGold;
	int pageCount = (count + ARTICLES_PER_PAGE - 1) / ARTICLES_PER_PAGE;
	int currentPage = view->cursor / ARTICLES_PER_PAGE + 1;

	switch (view->page) {
	case HOME:
		snprintf(meta, sizeof(meta), "%d ENTRIES", LENGTH(articles));
		break;
	case DATABASE:
		title = "Database";
		snprintf(meta, sizeof(meta), "%d CATEGORIES", LENGTH(categories));
		break;
	case CATEGORY:
		title = categories[view->subject];
		snprintf(meta, sizeof(meta), "%s  ·  %d/%d",
			sortPopular ? "POPULAR" : "A–Z", currentPage, MAX(1, pageCount));
		break;
	case SHOWS:
		title = "Episodes";
		accentColor = trekCyan;
		snprintf(meta, sizeof(meta), "%d SERIES  ·  %d/%d", count, currentPage, MAX(1, pageCount));
		break;
	case SEASONS:
		section = "SERIES";
		title = shows[view->subject];
		accentColor = trekCyan;
		snprintf(meta, sizeof(meta), "%d SEASONS", count);
		break;
	case EPISODES:
		section = "EPISODES";
		title = shows[view->subject];
		accentColor = trekCyan;
		if (view->season > 0)
			snprintf(meta, sizeof(meta), "SEASON %d  ·  %d/%d", view->season, currentPage, MAX(1, pageCount));
		else
			snprintf(meta, sizeof(meta), "PILOT");
		break;
	case TIMELINES:
		title = "Timelines";
		snprintf(meta, sizeof(meta), "3 CONTINUITIES");
		break;
	case RELATED:
		section = articles[view->subject].name;
		title = "Related entries";
		snprintf(meta, sizeof(meta), "%d LINKS", count);
		break;
	case BOOKMARKS:
		title = "Saved entries";
		snprintf(meta, sizeof(meta), "%d SAVED", count);
		break;
	default: break;
	}
	drawThemeHeader(screen, theme, section, title, meta, accentColor);

	if (view->page == HOME) {
		const char* subtitles[] = {
			"People, ships,\nplaces & lore",
			"14 series &\n975 episodes",
			"Prime, Kelvin\n& Mirror",
			"Test your\nknowledge",
		};
		const char* imgs[] = {
			"home-card-database.jpg",
			"home-card-episodes.jpg",
			"home-card-timelines.jpg",
			"home-card-quiz.jpg",
		};
		SDL_Color accents[] = {trekGold, trekCyan, trekCrimson, trekLavender};
		for (int i = 0; i < count; i++) {
			SDL_Rect area = rowArea(screen, HOME, i);
			int active = i == view->cursor;
			SDL_Color cardAccent = accents[i];
			Trek_roundRect(screen, area, 12, active ? trekSelection : trekPanel);
			Trek_roundOutline(screen, area, 12, active ? cardAccent : trekLine, active ? 2 : 1);
			Trek_roundRect(screen, (SDL_Rect){area.x + 3, area.y + 14, 6, area.h - 28}, 3, cardAccent);
			SDL_Rect thumb = {area.x + 16, area.y + 6, 114, area.h - 12};
			Trek_image(screen, artDir, imgs[i], thumb, 0);
			char up[64];
			drawUpper(up, sizeof(up), items[i].label);
			if (strcmp(up, "TRIVIA QUIZ") == 0) strcpy(up, "QUIZ");
			Trek_text(screen, theme->subheading, up, area.x + 142, area.y + 24, 126,
				active ? cardAccent : trekWhite);
			Trek_text(screen, theme->small, subtitles[i], area.x + 142, area.y + 68, 122, trekMuted);
		}
		drawThemeFooter(screen, theme, "B  Home",
			bookmarkCount ? "Y Random · X Saved" : "Y  Random Entry", "A  Open");
		return;
	}

	if (view->page == DATABASE) {
		const char* dbImgs[] = {
			"db-people.jpg", "db-ships.jpg", "db-places.jpg",
			"db-species.jpg", "db-technology.jpg", "db-factions.jpg",
			"db-culture.jpg", "db-events.jpg", "db-series.jpg",
		};
		SDL_Color dbAccents[] = {
			trekGold, trekCyan, trekGold,
			trekCrimson, trekCyan, trekLavender,
			trekGold, trekCrimson, trekCyan,
		};
		for (int i = 0; i < count; i++) {
			SDL_Rect area = rowArea(screen, DATABASE, i);
			int active = i == view->cursor;
			SDL_Color acc = dbAccents[i % 9];
			Trek_roundRect(screen, area, 12, active ? trekSelection : trekPanel);
			Trek_roundOutline(screen, area, 12, active ? acc : trekLine, active ? 2 : 1);
			Trek_roundRect(screen, (SDL_Rect){area.x + 3, area.y + 11, 6, area.h - 22}, 3, acc);
			Trek_image(screen, artDir, dbImgs[i % 9], (SDL_Rect){area.x + 18, area.y + 6, 44, 44}, 0);
			char up[64], badge[16], clipped[64];
			drawUpper(up, sizeof(up), items[i].label);
			snprintf(badge, sizeof(badge), "%d", countCategory(items[i].id));
			static TTF_Font* dbFont = NULL;
			if (!dbFont) dbFont = Trek_openFont(artDir, "BarlowCondensed-SemiBold.ttf", 24, theme->subheading);
			GFX_truncateText(dbFont, up, clipped, 146, 0);
			Trek_text(screen, dbFont, clipped, area.x + 70, area.y + 14, 148,
				active ? trekWhite : trekMuted);
			drawTextRight(screen, theme->small, badge, area.x + area.w - 14, area.y + 18, acc);
		}
		drawThemeFooter(screen, theme, "B  Back", "D-pad  Navigate", "A  Open");
		return;
	}

	if (view->page == TIMELINES) {
		for (int i = 0; i < count; i++) {
			SDL_Rect area = rowArea(screen, TIMELINES, i);
			int active = i == view->cursor;
			SDL_Color trackColor = timelineColor(items[i].id);
			int events = 0, lo = 0, hi = 0;
			timelineStats(items[i].id, &events, &lo, &hi);
			Trek_roundRect(screen, area, 12, active ? trekSelection : trekPanel);
			Trek_roundOutline(screen, area, 12, active ? trackColor : trekLine, active ? 2 : 1);
			Trek_roundRect(screen, (SDL_Rect){area.x + 3, area.y + 14, 6, area.h - 28}, 3, trackColor);
			char up[64];
			drawUpper(up, sizeof(up), items[i].label);
			Trek_text(screen, theme->subheading, up, area.x + 24, area.y + 15, 360,
				active ? trekWhite : trekMuted);
			char span[64];
			if (strcmp(timelineNames[items[i].id], "Kelvin") == 0)
				snprintf(span, sizeof(span), "Diverges at 2233  ·  %d–%d", lo, hi);
			else
				snprintf(span, sizeof(span), "%d–%d", lo, hi);
			Trek_text(screen, theme->small, span, area.x + 24, area.y + 52, 400, trekMuted);
			char evLabel[24];
			snprintf(evLabel, sizeof(evLabel), "%d %s", events, events == 1 ? "EVENT" : "EVENTS");
			drawTextRight(screen, theme->small, evLabel, area.x + area.w - 20, area.y + 32,
				active ? trackColor : trekMuted);
		}
		drawThemeFooter(screen, theme, "B  Back", "Up / Down  Browse", "A  Open");
		return;
	}

	int start = view->cursor / ARTICLES_PER_PAGE * ARTICLES_PER_PAGE;
	int end = MIN(start + ARTICLES_PER_PAGE, count);
	for (int i = start; i < end; i++) {
		SDL_Rect area = rowArea(screen, view->page, i - start);
		int active = i == view->cursor;
		const Item* item = &items[i];
		Trek_roundRect(screen, area, 8, active ? trekSelection : trekPanel);
		if (active) {
			Trek_roundOutline(screen, area, 8, accentColor, 1);
			Trek_roundRect(screen, (SDL_Rect){area.x + 3, area.y + 7, 5, area.h - 14}, 2, accentColor);
		}
		char clipped[256];
		if (view->page == EPISODES) {
			char num[12];
			if (item->number) snprintf(num, sizeof(num), "%02d", item->number);
			else snprintf(num, sizeof(num), "P");
			Trek_text(screen, theme->body, num, area.x + 14, area.y + 4, 42,
				active ? accentColor : trekMuted);
			GFX_truncateText(theme->body, item->label, clipped, area.w - 150, 0);
			Trek_text(screen, theme->body, clipped, area.x + 60, area.y + 4, area.w - 150,
				active ? trekWhite : trekMuted);
			const Article* ep = &articles[item->id];
			if (ep->aired)
				drawTextRight(screen, theme->small, ep->aired, area.x + area.w - 12, area.y + 8, trekMuted);
		}
		else if (view->page == SEASONS) {
			char label[64], epCount[32];
			if (item->number) snprintf(label, sizeof(label), "%s %d", item->label, item->number);
			else snprintf(label, sizeof(label), "%s", item->label);
			Trek_text(screen, theme->body, label, area.x + 14, area.y + 4, 380,
				active ? trekWhite : trekMuted);
			int n = countEpisodesForSeason(view->subject, item->number);
			snprintf(epCount, sizeof(epCount), "%d %s", n, n == 1 ? "EP" : "EPS");
			drawTextRight(screen, theme->small, epCount, area.x + area.w - 12, area.y + 8,
				active ? accentColor : trekMuted);
		}
		else if (view->page == SHOWS) {
			GFX_truncateText(theme->body, item->label, clipped, area.w - 130, 0);
			Trek_text(screen, theme->body, clipped, area.x + 14, area.y + 4, area.w - 130,
				active ? trekWhite : trekMuted);
			char epCount[32];
			snprintf(epCount, sizeof(epCount), "%d EPS", countEpisodesForShow(item->id));
			drawTextRight(screen, theme->small, epCount, area.x + area.w - 12, area.y + 8,
				active ? accentColor : trekMuted);
		}
		else if (view->page == RELATED || view->page == BOOKMARKS) {
			char role[64];
			const Article* target = &articles[item->id];
			const char* rawRole = item->relation ? item->relation :
				(target->category >= 0 ? categories[target->category] : "Episode");
			drawUpper(role, sizeof(role), rawRole);
			GFX_truncateText(theme->small, role, clipped, 178, 0);
			Trek_text(screen, theme->small, clipped, area.x + 14, area.y + 8, 178,
				item->relation ? trekGold : trekMuted);
			GFX_truncateText(theme->body, item->label, clipped, area.w - 214, 0);
			Trek_text(screen, theme->body, clipped, area.x + 200, area.y + 4, area.w - 214,
				active ? trekWhite : trekMuted);
		}
		else {
			int labelW = area.w - 28;
			GFX_truncateText(theme->body, item->label, clipped, labelW, 0);
			Trek_text(screen, theme->body, clipped, area.x + 14, area.y + 4, labelW,
				active ? trekWhite : trekMuted);
		}
	}
	if (view->page == BOOKMARKS && count == 0) {
		Trek_text(screen, theme->body,
			"Press Y while reading any article or episode to save it here.",
			48, 138, 540, trekMuted);
	}
	drawThemeFooter(screen, theme, "B  Back",
		view->page == CATEGORY ? (sortPopular ? "X  Sort: A–Z" : "X  Sort: Popular") :
		view->page == RELATED ? "X  Star Map" :
		view->page == BOOKMARKS ? (count ? "X  Remove" : NULL) :
		count > ARTICLES_PER_PAGE ? "Left / Right  Page" : NULL,
		count ? "A  Open" : NULL);
}

static int jumpLetter(const Item* items, int count, int cursor, int direction) {
	int letter = tolower((unsigned char)items[cursor].label[0]);
	int next = cursor + direction;
	while (next >= 0 && next < count && tolower((unsigned char)items[next].label[0]) == letter)
		next += direction;
	if (next < 0 || next >= count) return cursor;
	if (direction < 0) {
		letter = tolower((unsigned char)items[next].label[0]);
		while (next > 0 && tolower((unsigned char)items[next - 1].label[0]) == letter) next--;
	}
	return next;
}

static View openItem(const View* view, int id) {
	switch (view->page) {
	case PORTAL:
		return (View){.page = id ? MISSIONS : HOME};
	case HOME:
		if (id == 0) return (View){.page = DATABASE};
		if (id == 1) return (View){.page = SHOWS};
		if (id == 2) return (View){.page = TIMELINES};
		startQuiz();
		return (View){.page = QUIZ};
	case DATABASE:
		return (View){.page = CATEGORY, .subject = id};
	case SHOWS:
		return (View){.page = SEASONS, .subject = id};
	case SEASONS:
		return (View){.page = EPISODES, .subject = view->subject, .season = id};
	case TIMELINES:
		return (View){.page = TIMELINE, .subject = id};
	case READING:
		return (View){.page = RELATED, .subject = view->subject};
	case RELATED:
		return relatedMapMode ? (View){.page = RELATED, .subject = id} : (View){.page = READING, .subject = id};
	default:
		return (View){.page = READING, .subject = id};
	}
}

#ifdef TREK_MAC_PREVIEW
static int clickButton(const SDL_Surface* screen, View* view, int count, SDL_Point click) {
	if (click.y >= screen->h - 43 && click.x >= EDGE && click.x < screen->w - EDGE) {
		int width = screen->w - 2 * EDGE;
		if (view->page != PORTAL && click.x < EDGE + width / 3) return BTN_B;
		if ((view->page == CATEGORY || view->page == BOOKMARKS || view->page == RELATED) &&
		    click.x >= EDGE + width / 3 && click.x < EDGE + width * 3 / 4)
			return BTN_X;
		if (view->page == HOME && click.x >= EDGE + width / 3 && click.x < EDGE + width * 3 / 4)
			return BTN_Y;
		if (view->page == READING && click.x >= EDGE + width / 3 && click.x < EDGE + width * 3 / 4)
			return BTN_Y;
		if (view->page != MISSIONS && click.x >= EDGE + width * 3 / 4) return BTN_A;
	}
	if (view->page == READING) return BTN_NONE;
	if (view->page == RELATED && relatedMapMode) {
		int start = 0;
		if (count > 3) {
			start = view->cursor - 1;
			if (start < 0) start = 0;
			if (start > count - 3) start = count - 3;
		}
		int visible = MIN(3, count);
		for (int k = 0; k < visible; k++) {
			SDL_Rect hit = {58 + k * 191, 132, 176, 272};
			if (SDL_PointInRect(&click, &hit)) {
				view->cursor = start + k;
				return BTN_A;
			}
		}
		SDL_Rect strip = {58, 72, 558, 46};
		if (SDL_PointInRect(&click, &strip)) return BTN_Y;
		return BTN_NONE;
	}
	if ((isTimelineView(view) || view->page == CATEGORY) && click.y >= 107 && click.y < 419) {
		if (click.x >= 390 && click.x < 616 && click.y < 415) return BTN_A;
		int index = view->cursor / ARTICLES_PER_PAGE * ARTICLES_PER_PAGE + (click.y - 107) / 39;
		if (click.x >= 24 && click.x < 374 && index < count) {
			view->cursor = index;
			return BTN_A;
		}
		return BTN_NONE;
	}
	int start = (view->page == HOME || view->page == DATABASE) ? 0 : view->cursor / ARTICLES_PER_PAGE * ARTICLES_PER_PAGE;
	int end = (view->page == HOME || view->page == DATABASE) ? count : MIN(start + ARTICLES_PER_PAGE, count);
	for (int i = start; i < end; i++) {
		SDL_Rect area = rowArea(screen, view->page, i - start);
		if (SDL_PointInRect(&click, &area)) {
			view->cursor = i;
			return BTN_A;
		}
	}
	return BTN_NONE;
}
#endif

#ifdef TREK_EMBEDDED
int Encyclopedia_run(SDL_Surface* screen, const char* imageDir) {
	const char* artDir = RES_PATH "/trek";
	TTF_Font* body = TTF_OpenFont(FONT_PATH, 25);
	if (!body) body = font.medium;
#else
int main(int argc, char** argv) {
#ifdef TREK_MAC_PREVIEW
	SDL_Surface* screen = Preview_init();
	if (!screen) return EXIT_FAILURE;
	const char* imageDir = Preview_imageDir();
	const char* artDir = Preview_artDir();
	TTF_Font* body = Preview_bodyFont();
#else
	if (argc != 2) return EXIT_FAILURE;
	const char* imageDir = argv[1];
	const char* artDir = RES_PATH "/trek";
	SDL_Surface* screen = GFX_init(MODE_MAIN);
	PAD_init();
	PWR_init();
	InitSettings();
	PAD_reset();

	TTF_Font* body = TTF_OpenFont(FONT_PATH, 25);
	if (!body) body = font.medium;
#endif
#endif
#ifdef TREK_MAC_PREVIEW
	View history[48] = {{.page = PORTAL}};
#else
	View history[48] = {{.page = HOME}};
#endif
	srand((unsigned)time(NULL));
	loadBookmarks(imageDir);
	Item items[LENGTH(articles)];
	int level = 0, count = getItems(history, items);
	int dirty = 1, setting = 0;
	int firstFrame = 1;
	while (1) {
		TrekSound_idle();
#ifdef TREK_MAC_PREVIEW
		PreviewInput input = Preview_poll(dirty);
		if (input.quit) break;
		dirty |= input.redraw;
		int repeated = input.repeated, pressed = input.pressed;
#else
		GFX_startFrame();
		PAD_poll();
		PWR_update(&dirty, &setting, TrekSound_close, NULL);
		if (PAD_tappedMenu(SDL_GetTicks())) break;
		int repeated = PAD_justRepeated(BTN_UP | BTN_DOWN | BTN_LEFT | BTN_RIGHT | BTN_L1 | BTN_R1);
		int pressed = PAD_justPressed(BTN_A | BTN_B | BTN_X | BTN_Y);
#endif

		View* view = &history[level];
		View previous = *view;
		int previousLevel = level;
		int previousQuizSelection = quiz.selected;
#ifdef TREK_MAC_PREVIEW
		if (input.clicked) {
			int button = clickButton(screen, view, count, input.click);
			if (button) { pressed = button; repeated = 0; dirty = 1; }
		}
#endif
		if (pressed & BTN_B) {
			if (!level) break;
			view = &history[--level];
			count = getItems(view, items);
			dirty = 1;
		}
		else if (view->page == READING) {
			int move = !!(repeated & BTN_RIGHT) - !!(repeated & BTN_LEFT);
			int scroll = !!(repeated & BTN_DOWN) - !!(repeated & BTN_UP);
			if (move && (view - 1)->page != HOME) {
				View* parent = view - 1;
				count = getItems(parent, items);
				int position = parent->cursor + move;
				if (position >= 0 && position < count) {
					parent->cursor = position;
					view->subject = items[position].id;
					view->cursor = 0;
					dirty = 1;
				}
			}
			else if (scroll) {
				view->cursor += scroll * TTF_FontLineSkip(body) * 2;
				dirty = 1;
			}
			else if (pressed & BTN_Y) {
				toggleBookmark(imageDir, view->subject);
				dirty = 1;
			}
			else if ((pressed & BTN_A) && articles[view->subject].linkCount
				&& level + 1 < LENGTH(history)) {
				View next = openItem(view, view->subject);
				view = &history[++level];
				*view = next;
				count = getItems(view, items);
				dirty = 1;
			}
		}
		else {
			int move = 0;
			if (view->page == HOME || view->page == DATABASE) {
				if ((repeated & BTN_UP) && view->cursor >= 2) move = -2;
				else if (repeated & BTN_DOWN) move = 2;
				else if ((repeated & BTN_LEFT) && view->cursor % 2) move = -1;
				else if ((repeated & BTN_RIGHT) && view->cursor % 2 == 0) move = 1;
			}
			else if (view->page == RELATED && relatedMapMode) {
				if (count && (repeated & (BTN_RIGHT | BTN_DOWN))) {
					if (view->cursor + 1 < count) { view->cursor++; dirty = 1; }
				}
				else if (count && (repeated & (BTN_LEFT | BTN_UP))) {
					if (view->cursor > 0) { view->cursor--; dirty = 1; }
				}
				else if ((pressed & BTN_A) && count && level + 1 < LENGTH(history)) {
					int target = items[view->cursor].id;
					view = &history[++level];
					*view = (View){.page = READING, .subject = target};
					dirty = 1;
					pressed &= ~BTN_A;
				}
			}
			else {
				if (repeated & BTN_UP) move = -1;
				else if (repeated & BTN_DOWN) move = 1;
				else if (repeated & BTN_LEFT) move = -ARTICLES_PER_PAGE;
				else if (repeated & BTN_RIGHT) move = ARTICLES_PER_PAGE;
			}
			if (move && count) {
				int position = view->cursor + move;
				view->cursor = MAX(0, MIN(position, count - 1));
				dirty = 1;
			}
			else if (view->page == HOME && (pressed & BTN_L1) && level + 1 < LENGTH(history)) {
				startQuiz();
				view = &history[++level];
				*view = (View){.page = QUIZ};
				count = 0;
				dirty = 1;
			}
			else if (view->page == QUIZ) {
				if (!quiz.revealed && (repeated & (BTN_UP | BTN_DOWN))) {
					int move = (repeated & BTN_DOWN) ? 1 : -1;
					quiz.selected = (quiz.selected + move + 4) % 4;
					dirty = 1;
				}
				else if (pressed & BTN_A) {
					if (!quiz.revealed) {
						quiz.revealed = 1;
						quiz.asked++;
						if (quiz.selected == quiz.answer) { quiz.score++; quiz.streak++; }
						else quiz.streak = 0;
					} else {
						generateQuizQuestion();
					}
					dirty = 1;
				}
			}
			else if (view->page == HOME && (pressed & BTN_Y) && level + 1 < LENGTH(history)) {
				int pick = randomCuratedArticle();
				view = &history[++level];
				*view = (View){.page = READING, .subject = pick};
				dirty = 1;
			}
			else if (view->page == HOME && (pressed & BTN_X) && level + 1 < LENGTH(history)) {
				view = &history[++level];
				*view = (View){.page = BOOKMARKS};
				count = getItems(view, items);
				dirty = 1;
			}
			else if (view->page == BOOKMARKS && (pressed & BTN_X) && count) {
				toggleBookmark(imageDir, items[view->cursor].id);
				count = getItems(view, items);
				if (view->cursor >= count) view->cursor = MAX(0, count - 1);
				dirty = 1;
			}
			else if (view->page == RELATED && (pressed & BTN_X)) {
				relatedMapMode = !relatedMapMode;
				view->cursor = 0;
				dirty = 1;
			}
			else if (view->page == RELATED && relatedMapMode && (pressed & BTN_Y) && count && level + 1 < LENGTH(history)) {
				int target = items[view->cursor].id;
				view = &history[++level];
				*view = (View){.page = RELATED, .subject = target};
				count = getItems(view, items);
				dirty = 1;
			}
			else if (view->page == CATEGORY && (pressed & BTN_X)) {
				sortPopular = !sortPopular;
				view->cursor = 0;
				count = getItems(view, items);
				dirty = 1;
			}
			else if (view->page == CATEGORY && count && (repeated & (BTN_L1 | BTN_R1))) {
				int direction = (repeated & BTN_L1) ? -1 : 1;
				if (!PWR_ignoreSettingInput(direction < 0 ? BTN_L1 : BTN_R1, setting)) {
					if (sortPopular)
						view->cursor = MAX(0, MIN(view->cursor + direction * ARTICLES_PER_PAGE, count - 1));
					else
						view->cursor = jumpLetter(items, count, view->cursor, direction);
					dirty = 1;
				}
			}
			else if ((pressed & BTN_A) && count && level + 1 < LENGTH(history)) {
				View next = openItem(view, items[view->cursor].id);
				view = &history[++level];
				*view = next;
				count = getItems(view, items);
				dirty = 1;
			}
		}

		if (dirty) {
			if (view->page == READING && view->subject == featuredShip)
				drawFeaturedShip(screen, &articles[featuredShip], artDir, &view->cursor);
			else if (view->page == READING) {
				const Article* article = &articles[view->subject];
				int pos = 0, total = 0;
				if (level > 0 && (view - 1)->page != HOME) {
					View* parent = view - 1;
					Item parentItems[LENGTH(articles)];
					total = getItems(parent, parentItems);
					if (parent->cursor >= 0 && parent->cursor < total) pos = parent->cursor + 1;
				}
				drawArticle(screen, article, imageDir, artDir, &view->cursor, view->subject, pos, total);
			}
			else drawList(screen, view, items, count, artDir, imageDir);
#ifdef TREK_MAC_PREVIEW
			Preview_present(screen);
#else
			if (setting) GFX_blitHardwareGroup(screen, setting);
			GFX_flip(screen);
#endif
			if (firstFrame) {
#ifdef TREK_MAC_PREVIEW
				TrekSound_play(artDir, TREK_SOUND_BOOT);
#else
				if (GetVolume() > 0) TrekSound_play(artDir, TREK_SOUND_OPEN);
#endif
				firstFrame = 0;
			}
#ifndef TREK_MAC_PREVIEW
			else if (!setting && GetVolume() > 0) {
#else
			else {
#endif
				if (level < previousLevel) TrekSound_play(artDir, TREK_SOUND_BACK);
				else if (level > previousLevel) {
					TrekSoundCue cue = view->page == TIMELINE || view->page == RELATED
						? TREK_SOUND_SCAN : TREK_SOUND_OPEN;
					TrekSound_play(artDir, cue);
				}
				else if ((view->page == READING && view->subject != previous.subject) ||
					(view->page != READING && view->cursor != previous.cursor) ||
					(view->page == QUIZ && quiz.selected != previousQuizSelection))
					TrekSound_play(artDir, TREK_SOUND_MOVE);
			}
			dirty = 0;
		}
#ifndef TREK_MAC_PREVIEW
		else GFX_sync();
#endif
	}

#ifdef TREK_EMBEDDED
	if (body != font.medium) TTF_CloseFont(body);
	PAD_reset();
	return 0;
#else
	TrekSound_quit();
#ifdef TREK_MAC_PREVIEW
	Preview_quit(screen);
#else
	if (body != font.medium) TTF_CloseFont(body);
	QuitSettings();
	PAD_quit();
	PWR_quit();
	GFX_quit();
#endif
	return EXIT_SUCCESS;
#endif
}
