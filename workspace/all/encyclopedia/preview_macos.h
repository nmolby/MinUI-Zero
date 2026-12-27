#ifndef TREK_PREVIEW_MACOS_H
#define TREK_PREVIEW_MACOS_H

typedef struct {
	int repeated, pressed, quit, redraw;
	int clicked;
	SDL_Point click;
} PreviewInput;

SDL_Surface* Preview_init(void);
const char* Preview_imageDir(void);
const char* Preview_artDir(void);
TTF_Font* Preview_bodyFont(void);
PreviewInput Preview_poll(int dirty);
void Preview_present(SDL_Surface* screen);
void Preview_quit(SDL_Surface* screen);

#endif
