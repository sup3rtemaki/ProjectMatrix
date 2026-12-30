#define SDL_MAIN_HANDLED
#include "ui/hudUi.h"

#include <SDL_ttf.h>
#include <cassert>
#include <iostream>
#include <vector>

#ifdef _WIN32
#include <crtdbg.h>
#endif

void testFlagIndicator(int width, int height) {
	SDL_Surface* surface = SDL_CreateRGBSurface(0, width, height, 32, 0x00ff0000, 0x0000ff00, 0x000000ff, 0xff000000);
	assert(surface != nullptr);
	SDL_Renderer* renderer = SDL_CreateSoftwareRenderer(surface);
	assert(renderer != nullptr);
	{
		HudUi hud;
		hud.setRenderer(renderer);
		hud.setResourcePath("res\\");
		hud.setScreenSize(width, height);
		HudState state;
		state.captureMode = true;
		const auto render = [&](bool carrying) {
			state.carryingFlag = carrying;
			hud.updateState(state);
			SDL_SetRenderDrawColor(renderer, 3, 5, 7, 255);
			SDL_RenderClear(renderer);
			hud.draw();
			std::vector<Uint32> pixels(width * height);
			assert(SDL_RenderReadPixels(renderer, nullptr, SDL_PIXELFORMAT_ARGB8888,
				pixels.data(), width * static_cast<int>(sizeof(Uint32))) == 0);
			return pixels;
		};
		const auto baseline = render(false);
		const auto carrying = render(true);
		bool flagVisible = false;
		for (int y = 0; y < height; ++y) {
			for (int x = 0; x < width; ++x) {
				if (baseline[y * width + x] == carrying[y * width + x]) continue;
				assert(y < hud.height());
				flagVisible = true;
			}
		}
		assert(flagVisible);
	}
	SDL_DestroyRenderer(renderer);
	SDL_FreeSurface(surface);
}

int main() {
#ifdef _WIN32
	_set_error_mode(_OUT_TO_STDERR);
	_CrtSetReportMode(_CRT_ASSERT, _CRTDBG_MODE_FILE);
	_CrtSetReportFile(_CRT_ASSERT, _CRTDBG_FILE_STDERR);
#endif
	assert(SDL_setenv("SDL_VIDEODRIVER", "dummy", 1) == 0);
	assert(SDL_Init(SDL_INIT_VIDEO) == 0);
	assert(TTF_Init() == 0);
	testFlagIndicator(960, 640);
	testFlagIndicator(1920, 1080);
	TTF_Quit();
	SDL_Quit();
	std::cout << "HUD visibility tests passed\n";
}
