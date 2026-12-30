#define SDL_MAIN_HANDLED
#include "level/levelLoader.h"
#include "nlohmann/json.hpp"
#include "world/arenaObjects.h"

#include <algorithm>
#include <cassert>
#include <filesystem>
#include <fstream>
#include <iostream>

#ifdef _WIN32
#include <crtdbg.h>
#endif

using Json = nlohmann::json;
namespace fs = std::filesystem;

int main() {
#ifdef _WIN32
	_set_error_mode(_OUT_TO_STDERR);
	_CrtSetReportMode(_CRT_ASSERT, _CRTDBG_MODE_FILE);
	_CrtSetReportFile(_CRT_ASSERT, _CRTDBG_FILE_STDERR);
#endif
	assert(SDL_setenv("SDL_VIDEODRIVER", "dummy", 1) == 0);
	assert(SDL_Init(SDL_INIT_VIDEO) == 0);
	SDL_Surface* surface = SDL_CreateRGBSurface(0, 64, 64, 32, 0x00ff0000, 0x0000ff00, 0x000000ff, 0xff000000);
	assert(surface != nullptr);
	SDL_Renderer* renderer = SDL_CreateSoftwareRenderer(surface);
	assert(renderer != nullptr);
	std::ifstream mapFile("res\\levels\\capture_arena.json");
	std::ifstream tilesetFile("res\\Tiled\\cylinders_128x128.json");
	assert(mapFile.good() && tilesetFile.good());
	Json map, tileset;
	mapFile >> map;
	tilesetFile >> tileset;
	assert(tileset["tiles"].size() == 48);

	int cylinderFirst = 0;
	int wallFirst = 0;
	for (Json& ref : map["tilesets"]) {
		const fs::path name = fs::path(ref["source"].get<std::string>()).filename();
		if (name == "cylinders_128x128.tsx") cylinderFirst = ref["firstgid"];
		if (name == "walls.tsx") wallFirst = ref["firstgid"];
		ref["source"] = (fs::absolute("res\\Tiled") / name).string();
	}
	assert(cylinderFirst > 0 && wallFirst > 0);

	Json walls;
	for (const Json& layer : map["layers"]) {
		if (layer["name"] == "Walls") walls = layer;
	}
	assert(!walls.is_null());
	const int width = map["width"];
	const int height = map["height"];
	walls["data"] = Json::array();
	for (int i = 0; i < width * height; ++i) walls["data"].push_back(0);
	for (int id = 0; id < 64; ++id) {
		const int x = 2 + (id % 8) * 3;
		const int y = 2 + (id / 8) * 3;
		walls["data"][y * width + x] = cylinderFirst + id;
	}
	walls["data"][30 * width + 30] = wallFirst + 1;
	map["layers"] = Json::array({ walls });
	const fs::path tempPath = fs::temp_directory_path()
		/ ("projectmatrix-cylinder-collisions-" + std::to_string(SDL_GetPerformanceCounter()) + ".json");
	assert(!fs::exists(tempPath));
	{
		std::ofstream out(tempPath);
		assert(out.good());
		out << map;
		assert(out.good());
	}
	const auto level = LevelLoader::load(tempPath.string(), 8);
	fs::remove(tempPath);
	assert(level);

	std::size_t expectedCount = 1;
	for (int id = 0; id < 64; ++id) {
		const int x = (2 + (id % 8) * 3) * 32;
		const int y = (2 + (id / 8) * 3) * 32;
		const auto sprite = std::find_if(level->tiles.begin(), level->tiles.end(), [&](const TileSprite& tile) {
			return level->tileImages[tile.image] == "cylinders_128x128.png"
				&& tile.source.x == (id % 8) * 32 && tile.source.y == (id / 8) * 32
				&& tile.destination.x == x && tile.destination.y == y;
		});
		assert(sprite != level->tiles.end());
		const auto definition = std::find_if(tileset["tiles"].begin(), tileset["tiles"].end(),
			[id](const Json& tile) { return tile["id"] == id; });
		if (definition == tileset["tiles"].end()) continue;
		for (const Json& box : (*definition)["objectgroup"]["objects"]) {
			assert(std::any_of(level->placements.begin(), level->placements.end(), [&](const ObjectPlacement& placement) {
				return placement.type == ObjectType::Wall
					&& placement.cells.x * 8 == x + box["x"].get<int>()
					&& placement.cells.y * 8 == y + box["y"].get<int>()
					&& placement.cells.w * 8 == box["width"].get<int>()
					&& placement.cells.h * 8 == box["height"].get<int>();
			}));
			++expectedCount;
		}
	}
	assert(level->placements.size() == expectedCount);
	ArenaObjects objects(8);
	objects.reset(*level, {}, std::vector<std::uint8_t>(level->width * level->height, 0));
	assert(objects.getWallBoxes().size() == expectedCount);
	assert(!objects.blocksProjectiles({ 64, 64, 8, 8 }));
	assert(objects.blocksProjectiles({ 88, 80, 8, 8 }));
	assert(objects.blocksProjectiles({ 960, 960, 8, 8 }));

	map["layers"][0]["data"][2 * width + 2] = static_cast<std::uint32_t>(cylinderFirst) | 0x80000000u;
	{
		std::ofstream out(tempPath);
		assert(out.good());
		out << map;
		assert(out.good());
	}
	const auto flippedLevel = LevelLoader::load(tempPath.string(), 8);
	fs::remove(tempPath);
	assert(!flippedLevel);

	Json invalidTileset = tileset;
	invalidTileset["tiles"][0]["objectgroup"]["objects"][0]["x"] = 1;
	const fs::path invalidTilesetPath = tempPath.parent_path() / (tempPath.stem().string() + "-tileset.json");
	assert(!fs::exists(invalidTilesetPath));
	{
		std::ofstream out(invalidTilesetPath);
		assert(out.good());
		out << invalidTileset;
		assert(out.good());
	}
	map["layers"][0]["data"][2 * width + 2] = cylinderFirst;
	for (Json& ref : map["tilesets"]) {
		if (ref["firstgid"] == cylinderFirst) ref["source"] = invalidTilesetPath.string();
	}
	{
		std::ofstream out(tempPath);
		assert(out.good());
		out << map;
		assert(out.good());
	}
	const auto invalidLevel = LevelLoader::load(tempPath.string(), 8);
	fs::remove(tempPath);
	fs::remove(invalidTilesetPath);
	assert(!invalidLevel);

	for (const std::string& mapName : { "big_map", "neon_ring", "sector_cross", "cylinder_run",
		"fortress_loop", "capture_arena" }) {
		auto actual = LevelLoader::load("res\\levels\\" + mapName + ".json", 8);
		assert(actual);
		actual->scatter.clear();
		objects.setRenderer(renderer);
		objects.reset(*actual, {}, std::vector<std::uint8_t>(actual->width * actual->height, 0));
		const auto actualWalls = std::count_if(actual->placements.begin(), actual->placements.end(),
			[](const ObjectPlacement& placement) { return placement.type == ObjectType::Wall; });
		assert(objects.getWallBoxes().size() == static_cast<std::size_t>(actualWalls));
		int cylinders = 0;
		for (const TileSprite& tile : actual->tiles) {
			if (actual->tileImages[tile.image] != "cylinders_128x128.png") continue;
			++cylinders;
			const int id = tile.source.y / 32 * 8 + tile.source.x / 32;
			const auto definition = std::find_if(tileset["tiles"].begin(), tileset["tiles"].end(),
				[id](const Json& value) { return value["id"] == id; });
			assert(definition != tileset["tiles"].end());
			for (const Json& box : (*definition)["objectgroup"]["objects"]) {
				const SDL_Rect probe{ tile.destination.x + box["x"].get<int>(),
					tile.destination.y + box["y"].get<int>(), 8, 8 };
				assert(objects.blocksProjectiles(probe));
			}
		}
		assert(cylinders > 0);
	}
	LevelDefinition empty;
	empty.width = empty.height = 1;
	objects.reset(empty, {}, { 0 });
	SDL_DestroyRenderer(renderer);
	SDL_FreeSurface(surface);
	SDL_Quit();

	std::cout << "Cylinder collision tests passed\n";
}
