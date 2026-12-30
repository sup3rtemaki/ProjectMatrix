#define SDL_MAIN_HANDLED
#include "level/levelLoader.h"
#include "rendering/renderLayers.h"

#include <SDL_image.h>
#include <cassert>
#include <cstring>
#include <iostream>
#include <map>
#include <memory>
#include <string>
#include <tuple>
#include <vector>

namespace {
using Surface = std::unique_ptr<SDL_Surface, decltype(&SDL_FreeSurface)>;

bool hasVisiblePixel(SDL_Surface* surface, const SDL_Rect& source) {
	assert(source.x >= 0 && source.y >= 0 && source.x + source.w <= surface->w
		&& source.y + source.h <= surface->h);
	assert(SDL_LockSurface(surface) == 0);
	bool visible = false;
	for (int y = source.y; y < source.y + source.h && !visible; ++y) {
		const auto* row = static_cast<const Uint8*>(surface->pixels) + y * surface->pitch;
		for (int x = source.x; x < source.x + source.w; ++x) {
			Uint32 pixel;
			std::memcpy(&pixel, row + x * 4, sizeof(pixel));
			Uint8 r, g, b, a;
			SDL_GetRGBA(pixel, surface->format, &r, &g, &b, &a);
			if (a != 0) { visible = true; break; }
		}
	}
	SDL_UnlockSurface(surface);
	return visible;
}
}

int main() {
	const char* maps[] = { "big_map", "neon_ring", "sector_cross", "cylinder_run",
		"fortress_loop", "neon_district", "capture_arena" };
	for (const char* name : maps) {
		const auto level = LevelLoader::load(std::string("res\\levels\\") + name + ".json", 8);
		assert(level);
		std::vector<Surface> images;
		for (const std::string& image : level->tileImages) {
			Surface source(IMG_Load((std::string("res\\textures\\") + image).c_str()), SDL_FreeSurface);
			assert(source);
			Surface converted(SDL_ConvertSurfaceFormat(source.get(), SDL_PIXELFORMAT_RGBA32, 0), SDL_FreeSurface);
			assert(converted);
			images.push_back(std::move(converted));
		}
		std::map<std::tuple<int, int, int, int, int>, bool> checked;
		int wallsChecked = 0;
		for (const TileSprite& tile : level->tiles) {
			if (tile.layer != RenderLayer::Objects || tile.destination.w != 32 || tile.destination.h != 32) continue;
			++wallsChecked;
			const auto key = std::make_tuple(tile.image, tile.source.x, tile.source.y, tile.source.w, tile.source.h);
			auto found = checked.find(key);
			if (found == checked.end()) {
				found = checked.emplace(key, hasVisiblePixel(images.at(tile.image).get(), tile.source)).first;
			}
			if (!found->second) {
				std::cerr << name << ": invisible wall tile at " << tile.destination.x << "," << tile.destination.y
					<< " in " << level->tileImages.at(tile.image) << '\n';
				return 1;
			}
		}
		assert(wallsChecked > 0);
	}
	std::cout << "Wall tile visibility tests passed\n";
}
