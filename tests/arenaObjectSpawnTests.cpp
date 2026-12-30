#define SDL_MAIN_HANDLED
#include "world/arenaObjects.h"

#include <cassert>
#include <cmath>
#include <cstdlib>
#include <iostream>

#ifdef _WIN32
#include <crtdbg.h>
#endif

int main() {
#ifdef _WIN32
	_set_error_mode(_OUT_TO_STDERR);
	_CrtSetReportMode(_CRT_ASSERT, _CRTDBG_MODE_FILE);
	_CrtSetReportFile(_CRT_ASSERT, _CRTDBG_FILE_STDERR);
#endif
	constexpr int width = 80;
	constexpr int cellSize = 8;
	LevelDefinition level;
	level.width = level.height = width;
	level.respawnSeconds = 1.0f;
	level.scatter = { { ObjectType::MineTrap, 1 } };
	std::vector<std::uint8_t> occupied(width * width, 0);
	ArenaObjects objects(cellSize);
	objects.reset(level, {}, occupied);
	const auto original = objects.getMinePositions();
	assert(original.size() == 1);
	Cycle player({ 0, 0, 0, 255 }, { 255, 255, 255, 255 }, nullptr, cellSize);
	player.reset({ static_cast<int>(original[0].x / cellSize), static_cast<int>(original[0].y / cellSize) }, Direction::East);
	objects.touch(player, player.position());
	assert(!player.alive() && objects.getMinePositions().empty());

	std::srand(123);
	const int span = width - 2 - 2 * 3;
	const SDL_Point nextMine{ 3 + std::rand() % span, 3 + std::rand() % span };
	player.reset(nextMine, Direction::East);
	player.updateSpawnProtection(1.0f);
	std::srand(123);
	objects.update(1.0f, occupied, { &player });
	const auto respawned = objects.getMinePositions();
	assert(respawned.size() == 1);
	const float dx = std::abs(respawned[0].x - player.center().x);
	const float dy = std::abs(respawned[0].y - player.center().y);
	assert(std::max(dx, dy) >= 19 * cellSize);
	objects.touch(player, player.position());
	assert(player.alive());

	level.width = level.height = 24;
	occupied.assign(24 * 24, 0);
	objects.reset(level, {}, occupied);
	const auto smallArenaMine = objects.getMinePositions();
	assert(smallArenaMine.size() == 1);
	objects.touch(player, { static_cast<int>(smallArenaMine[0].x / cellSize),
		static_cast<int>(smallArenaMine[0].y / cellSize) });
	player.reset({ 12, 12 }, Direction::East);
	objects.update(1.0f, occupied, { &player });
	assert(objects.getMinePositions().empty());
	player.crash();
	objects.update(1.0f, occupied, { &player });
	assert(objects.getMinePositions().size() == 1);
	std::cout << "Arena object respawn tests passed\n";
}
