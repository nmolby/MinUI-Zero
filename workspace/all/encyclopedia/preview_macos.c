#include <stdio.h>

#include "defines.h"
#include "api.h"
#include "preview_macos.h"

static SDL_Window* window;
static SDL_Renderer* renderer;
static SDL_Texture* texture;
static TTF_Font* body;
static char portraits[MAX_PATH];
static char art[MAX_PATH];

static int inputButton(SDL_Keycode key) {
	switch (key) {
	case SDLK_UP: return BTN_UP;
	case SDLK_DOWN: return BTN_DOWN;
	case SDLK_LEFT: return BTN_LEFT;
	case SDLK_RIGHT: return BTN_RIGHT;
	case SDLK_RETURN:
	case SDLK_KP_ENTER:
	case SDLK_a: return BTN_A;
	case SDLK_ESCAPE:
	case SDLK_BACKSPACE:
	case SDLK_b: return BTN_B;
	case SDLK_x: return BTN_X;
	case SDLK_y: return BTN_Y;
	case SDLK_q:
	case SDLK_LEFTBRACKET: return BTN_L1;
	case SDLK_RIGHTBRACKET: return BTN_R1;
	default: return BTN_NONE;
	}
}

void Preview_quit(SDL_Surface* screen) {
	if (body) TTF_CloseFont(body);
	if (font.tiny) TTF_CloseFont(font.tiny);
	if (font.small) TTF_CloseFont(font.small);
	if (font.medium) TTF_CloseFont(font.medium);
	if (font.large) TTF_CloseFont(font.large);
	if (TTF_WasInit()) TTF_Quit();
	SDL_FreeSurface(screen);
	SDL_DestroyTexture(texture);
	SDL_DestroyRenderer(renderer);
	SDL_DestroyWindow(window);
	SDL_Quit();
}

SDL_Surface* Preview_init(void) {
	SDL_Surface* screen = NULL;
	if (SDL_Init(SDL_INIT_VIDEO) < 0 || TTF_Init() < 0) goto failure;

	char* base = SDL_GetBasePath();
	if (!base) goto failure;
	char typeface[MAX_PATH];
	int fontLength = snprintf(typeface, sizeof(typeface), "%sBPreplayBold-unhinted.otf", base);
	int photoLength = snprintf(portraits, sizeof(portraits), "%sportraits", base);
	int artLength = snprintf(art, sizeof(art), "%strek", base);
	SDL_free(base);
	if (fontLength >= (int)sizeof(typeface) || photoLength >= (int)sizeof(portraits) ||
	    artLength >= (int)sizeof(art)) {
		SDL_SetError("The app resource path is too long");
		goto failure;
	}

	font.large = TTF_OpenFont(typeface, SCALE1(FONT_LARGE));
	font.medium = TTF_OpenFont(typeface, SCALE1(FONT_MEDIUM));
	font.small = TTF_OpenFont(typeface, SCALE1(FONT_SMALL));
	font.tiny = TTF_OpenFont(typeface, SCALE1(FONT_TINY));
	body = TTF_OpenFont(typeface, 25);
	if (!font.large || !font.medium || !font.small || !font.tiny || !body) goto failure;

	SDL_SetHint(SDL_HINT_RENDER_SCALE_QUALITY, "nearest");
	window = SDL_CreateWindow("Star Trek Encyclopedia — RG28XX Preview",
		SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED, FIXED_WIDTH, FIXED_HEIGHT,
		SDL_WINDOW_ALLOW_HIGHDPI | SDL_WINDOW_RESIZABLE);
	if (!window) goto failure;
	renderer = SDL_CreateRenderer(window, -1, 0);
	if (!renderer || SDL_RenderSetLogicalSize(renderer, FIXED_WIDTH, FIXED_HEIGHT) < 0) goto failure;
	texture = SDL_CreateTexture(renderer, SDL_PIXELFORMAT_RGB565,
		SDL_TEXTUREACCESS_STREAMING, FIXED_WIDTH, FIXED_HEIGHT);
	if (!texture) goto failure;
	screen = SDL_CreateRGBSurfaceWithFormat(0, FIXED_WIDTH, FIXED_HEIGHT, 16, SDL_PIXELFORMAT_RGB565);
	if (screen) return screen;

failure:
	fprintf(stderr, "Could not open the handheld preview: %s\n", SDL_GetError());
	Preview_quit(screen);
	return NULL;
}

const char* Preview_imageDir(void) {
	return portraits;
}

const char* Preview_artDir(void) {
	return art;
}

TTF_Font* Preview_bodyFont(void) {
	return body;
}

PreviewInput Preview_poll(int dirty) {
	PreviewInput result = {0};
	SDL_Event event;
	if (!(dirty ? SDL_PollEvent(&event) : SDL_WaitEventTimeout(&event, 80))) return result;
	do {
		switch (event.type) {
		case SDL_QUIT:
			result.quit = 1;
			break;
		case SDL_WINDOWEVENT:
			if (event.window.event == SDL_WINDOWEVENT_EXPOSED ||
			    event.window.event == SDL_WINDOWEVENT_SIZE_CHANGED)
				result.redraw = 1;
			break;
		case SDL_KEYDOWN: {
			int button = inputButton(event.key.keysym.sym);
			if (!event.key.repeat) result.pressed |= button;
			result.repeated |= button;
			break;
		}
		case SDL_MOUSEBUTTONUP:
			if (event.button.button == SDL_BUTTON_LEFT) {
				result.clicked = 1;
				result.click = (SDL_Point){event.button.x, event.button.y};
			}
			break;
		case SDL_MOUSEWHEEL: {
			int motion = event.wheel.direction == SDL_MOUSEWHEEL_FLIPPED ? -event.wheel.y : event.wheel.y;
			if (motion) result.repeated |= motion < 0 ? BTN_DOWN : BTN_UP;
			break;
		}
		}
	} while (SDL_PollEvent(&event));
	return result;
}

void Preview_present(SDL_Surface* screen) {
	SDL_UpdateTexture(texture, NULL, screen->pixels, screen->pitch);
	SDL_RenderClear(renderer);
	SDL_RenderCopy(renderer, texture, NULL, NULL);
	SDL_RenderPresent(renderer);
}
