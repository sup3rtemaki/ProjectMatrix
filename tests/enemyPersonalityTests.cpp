#define SDL_MAIN_HANDLED
#include "lightcyclesGame.h"

#include <cassert>
#include <cmath>
#include <iostream>

#ifdef _WIN32
#include <crtdbg.h>
#endif

class TestBrain : public EnemyBrain {
public:
	explicit TestBrain(Direction direction) : direction_(direction) {}
	int calls = 0;
	const Cycle* target = nullptr;
	float selectedHeading() const { return targetHeading_; }

protected:
	Direction act(const Cycle&, const Cycle& player, const ArenaView&) override {
		++calls;
		target = &player;
		return direction_;
	}
	float pickupAppetite(ObjectType, const Cycle&, const Cycle&) const override { return 0.0f; }

private:
	Direction direction_;
};

struct LightcyclesGameInputTest {
	static void run(SDL_Renderer* renderer) {
		LightcyclesGame teams(renderer);
		GameConfig config;
		config.mode = GameMode::TeamDeathmatch;
		assert(teams.startMatch(config));
		TestBrain teamBrain(Direction::North);
		Cycle& teamBot = teams.enemies_[0];
		for (Cycle& enemy : teams.enemies_) enemy.updateSpawnProtection(1.0f);
		teams.player_.updateSpawnProtection(1.0f);
		teams.moveCycle(teamBot, &teamBrain, 0, 0.01f);
		assert(teamBrain.calls == 1 && teamBrain.target != nullptr
			&& teamBrain.target->team() != teamBot.team() && teamBrain.target->team() != Team::None);

		LightcyclesGame capture(renderer);
		config.mode = GameMode::CaptureTheFlag;
		config.levelIndex = 6;
		assert(capture.startMatch(config));
		Cycle& captureBot = capture.enemies_[0];
		captureBot.updateSpawnProtection(1.0f);
		TestBrain captureBrain(Direction::North);
		capture.moveCycle(captureBot, &captureBrain, 0, 0.01f);
		assert(captureBrain.calls == 1);
		captureBrain.resetDriving();
		capture.captureCarrier_ = capture.captureKey(captureBot);
		capture.moveCycle(captureBot, &captureBrain, 0, 0.01f);
		assert(captureBrain.calls == 2);

		LightcyclesGame freeForAll(renderer);
		config.mode = GameMode::FreeForAll;
		config.levelIndex = 0;
		config.aiCount = 1;
		assert(freeForAll.startMatch(config));
		Cycle& freeBot = freeForAll.enemies_[0];
		freeBot.updateSpawnProtection(1.0f);
		TestBrain freeBrain(Direction::North);
		freeForAll.moveCycle(freeBot, &freeBrain, 0, 0.01f);
		assert(freeBrain.calls == 0);

		const std::vector<RectF> walls;
		const std::vector<PickupSighting> pickups;
		const ArenaView open{ 2000, 2000, walls, {}, {}, {}, pickups, nullptr };
		Cycle player({ 0, 0, 0, 255 }, { 255, 0, 0, 255 }, nullptr, 8);
		Cycle northBike({ 0, 0, 0, 255 }, { 0, 255, 0, 255 }, nullptr, 8);
		Cycle eastBike({ 0, 0, 0, 255 }, { 0, 0, 255, 255 }, nullptr, 8);
		player.reset({ 150, 150 }, Direction::East);
		northBike.reset({ 50, 50 }, Direction::East);
		eastBike.reset({ 50, 50 }, Direction::East);
		const Vec2 objective{ 804.0f, 4.0f };
		TestBrain north(Direction::North);
		TestBrain east(Direction::East);
		north.drive(northBike, player, open, 0.01f, &objective, true);
		east.drive(eastBike, player, open, 0.01f, &objective, true);
		assert(north.calls == 1 && east.calls == 1);
		assert(std::abs(north.selectedHeading() + 90.0f) < 0.01f);
		assert(std::abs(east.selectedHeading()) < 0.01f);
		assert(geom::distance(northBike.center() + EnemyBrain::directionVector(Direction::North) * 8.0f, objective)
			< geom::distance(northBike.center(), objective));
		assert(geom::distance(eastBike.center() + EnemyBrain::directionVector(Direction::East) * 8.0f, objective)
			< geom::distance(eastBike.center(), objective));
	}
};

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
	LightcyclesGameInputTest::run(renderer);
	SDL_DestroyRenderer(renderer);
	SDL_FreeSurface(surface);
	SDL_Quit();
	std::cout << "Enemy personality tests passed\n";
}
