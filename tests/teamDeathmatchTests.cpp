#define SDL_MAIN_HANDLED
#include "lightcyclesGame.h"
#include "menu/mainMenu.h"
#include "network/steamSession.h"
#include "world/obstacles/tower.h"
#include "world/projectiles/projectile.h"

#include <algorithm>
#include <cassert>
#include <iostream>

#ifdef _WIN32
#include <crtdbg.h>
#include <cstdlib>
#endif

struct LightcyclesGameInputTest {
	static void run(SDL_Renderer* renderer) {
		const auto teams = assignTeamSlots({ Team::Red, Team::Red, Team::Red, Team::Red, Team::Blue });
		assert(teams && teams->size() == 6);
		assert((*teams)[0] == Team::Red && (*teams)[3] == Team::Blue && (*teams)[4] == Team::Blue);
		assert(std::count(teams->begin(), teams->end(), Team::Red) == 3);
		assert(std::count(teams->begin(), teams->end(), Team::Blue) == 3);
		assert(!assignTeamSlots({}) && !assignTeamSlots({ Team::None }));
		assert(!assignTeamSlots(std::vector<Team>(7, Team::Red)));

		GameConfig config;
		config.mode = GameMode::TeamDeathmatch;
		config.team = Team::Red;
		LightcyclesGame game(renderer);
		assert(game.startMatch(config));
		assert(game.enemies_.size() == 5 && game.player_.team() == Team::Red);
		assert(std::count_if(game.enemies_.begin(), game.enemies_.end(),
			[](const Cycle& cycle) { return cycle.team() == Team::Red; }) == 2);
		assert(std::count_if(game.enemies_.begin(), game.enemies_.end(),
			[](const Cycle& cycle) { return cycle.team() == Team::Blue; }) == 3);
		const auto sameColor = [](SDL_Color a, SDL_Color b) {
			return a.r == b.r && a.g == b.g && a.b == b.b && a.a == b.a;
		};
		assert(sameColor(game.player_.coreColor(), PLAYER_COLOR_OPTIONS[5].core));
		for (const Cycle& cycle : game.enemies_) {
			const auto& expected = PLAYER_COLOR_OPTIONS[cycle.team() == Team::Red ? 5 : 1];
			assert(sameColor(cycle.coreColor(), expected.core) && sameColor(cycle.glowColor(), expected.glow));
		}

		const Vec2 initialPosition = game.player_.center();
		game.handleCycleCrash(game.player_);
		assert(game.player_.alive() && game.blueScore_ == 0);
		for (int i = 0; i < 4; ++i) {
			game.updateCycles(0.25f);
			assert(geom::distanceSq(initialPosition, game.player_.center()) == 0.0f);
		}
		assert(!game.player_.isSpawnProtected());
		game.moveCycle(game.player_, nullptr, 0, 0.01f);
		assert(geom::distanceSq(initialPosition, game.player_.center()) > 0.0f);

		Cycle& ally = game.enemies_[0];
		Cycle& opponent = game.enemies_[2];
		const ArenaView allyView = game.buildArenaView(&ally);
		assert(allyView.chaseTargets.size() == 3);
		for (const Vec2 target : allyView.chaseTargets) {
			assert(geom::distanceSq(target, game.player_.center()) > 1.0f);
		}
		game.awardTrailKill(game.player_, ally);
		assert(game.redScore_ == 0 && ally.score() == 0);
		game.awardTrailKill(opponent, ally);
		assert(game.redScore_ == 0 && ally.score() == 1);
		game.handleCycleCrash(opponent);
		assert(game.redScore_ == 1);
		game.handleCycleCrash(opponent);
		assert(game.redScore_ == 1);
		for (int i = 0; i < 5; ++i) {
			game.awardTrailKill(game.player_, ally);
			game.handleCycleCrash(game.player_);
			assert(game.player_.lives() == Cycle::INITIAL_LIVES && game.player_.isRespawning());
			game.player_.respawn({ 30, 30 }, Direction::East);
			assert(game.player_.isSpawnProtected());
			game.player_.updateSpawnProtection(1.0f);
		}
		assert(game.blueScore_ == 5);
		game.updateTeamClock(179.0f);
		assert(game.result_ == GameResult::Running && !game.suddenDeath_);
		game.updateTeamClock(1.0f);
		assert(game.result_ == GameResult::PlayerLost);

		game.reset();
		game.updateTeamClock(180.0f);
		assert(game.result_ == GameResult::Running && game.suddenDeath_);
		game.player_.updateSpawnProtection(1.0f);
		game.handleCycleCrash(game.player_);
		game.updateResult();
		assert(game.blueScore_ == 1 && game.result_ == GameResult::PlayerLost);

		LightcyclesGame headCollision(renderer);
		assert(headCollision.startMatch(config));
		const Vec2 slowFrameStart = headCollision.player_.center();
		headCollision.updateCycles(1.0f);
		assert(!headCollision.player_.isSpawnProtected()
			&& geom::distanceSq(slowFrameStart, headCollision.player_.center()) == 0.0f);
		headCollision.updateTeamClock(180.0f);
		headCollision.player_.reset({ 30, 30 }, Direction::East);
		headCollision.enemies_[2].reset({ 30, 30 }, Direction::East);
		headCollision.player_.updateSpawnProtection(1.0f);
		headCollision.crashCollidingHeads();
		assert(headCollision.player_.alive() && headCollision.enemies_[2].alive());
		headCollision.enemies_[2].updateSpawnProtection(1.0f);
		headCollision.crashCollidingHeads();
		assert(headCollision.redScore_ == 1 && headCollision.blueScore_ == 1);
		headCollision.updateResult();
		assert(headCollision.suddenDeath_ && headCollision.result_ == GameResult::Running);
		headCollision.crashCollidingHeads();
		assert(headCollision.redScore_ == 1 && headCollision.blueScore_ == 1);

		LightcyclesGame wallCollision(renderer);
		assert(wallCollision.startMatch(config));
		wallCollision.level_.width = wallCollision.level_.height = 200;
		wallCollision.level_.placements = { { ObjectType::Wall, { 22, 20, 1, 1 } } };
		wallCollision.level_.scatter.clear();
		wallCollision.objects_.reset(wallCollision.level_, {}, std::vector<std::uint8_t>(200 * 200, 0));
		wallCollision.player_ = Cycle({ 0, 0, 0, 255 }, { 255, 0, 0, 255 }, nullptr, 8);
		wallCollision.player_.setTeam(Team::Red);
		wallCollision.player_.reset({ 20, 20 }, Direction::East);
		wallCollision.player_.updateSpawnProtection(1.0f);
		wallCollision.moveCycle(wallCollision.player_, nullptr, 0, 0.1f);
		assert(wallCollision.player_.isRespawning() && wallCollision.blueScore_ == 1);

		GameConfig ffa;
		ffa.aiCount = 1;
		LightcyclesGame freeForAll(renderer);
		assert(freeForAll.startMatch(ffa));
		freeForAll.player_.updateSpawnProtection(1.0f);
		freeForAll.awardTrailKill(freeForAll.player_, freeForAll.enemies_[0]);
		assert(freeForAll.enemies_[0].score() == 1);
		freeForAll.handleCycleCrash(freeForAll.player_);
		assert(freeForAll.player_.lives() == 2);

		Cycle target({ 0, 0, 0, 255 }, { 255, 0, 0, 255 }, nullptr, 8);
		target.reset({ 30, 30 }, Direction::East);
		ProjectileConfig shotConfig;
		Projectile shot(shotConfig, nullptr, target.center(), { 0.0f, 0.0f });
		shot.collisionBoxW = shot.collisionBoxH = 4;
		shot.tick(0.01f, { &target }, {});
		assert(target.alive() && !shot.expired());
		target.updateSpawnProtection(1.0f);
		shot.tick(0.01f, { &target }, {});
		assert(!target.alive() && shot.expired());

		Tower tower({ 25, 25, 8, 8 }, 8, renderer);
		target.reset({ 45, 32 }, Direction::East);
		for (int i = 0; i < 30; ++i) tower.tick(0.1f, { &target });
		const SnapshotTower protectedState = tower.snapshot({ 25, 25, 8, 8 });
		assert(!protectedState.attacking && protectedState.projectiles.empty());
		target.updateSpawnProtection(1.0f);
		bool fired = false;
		for (int i = 0; i < 30 && !fired; ++i) {
			tower.tick(0.1f, { &target });
			fired = !tower.snapshot({ 25, 25, 8, 8 }).projectiles.empty();
		}
		assert(fired);

		const LobbySettings settings{ 1, 0, 6, false, GameMode::TeamDeathmatch };
		const auto parsed = deserializeLobbySettings(serializeLobbySettings(settings));
		assert(parsed && parsed->mode == GameMode::TeamDeathmatch && parsed->maxPlayers == 6);
		assert(!deserializeLobbySettings("2 0 0 7 0 1"));
		assert(!deserializeLobbySettings("2 0 0 6 0 2"));
		assert(deserializeLobbySettings("1 0 0 4 0")->mode == GameMode::FreeForAll);

		MainMenu menu;
		menu.setAvailableLevels({ "big_map" });
		GameConfig selected;
		bool started = false;
		menu.setStartGameCallback([&](const GameConfig& value) { selected = value; started = true; });
		menu.onSelect();
		menu.onIndexDown();
		menu.onSelect();
		menu.onIndexDown();
		menu.onIndexDown();
		menu.onIndexRight();
		for (int i = 0; i < 3; ++i) menu.onIndexDown();
		menu.onIndexRight();
		for (int i = 0; i < 3; ++i) menu.onIndexDown();
		menu.onSelect();
		assert(started && selected.mode == GameMode::TeamDeathmatch && selected.team == Team::Blue);

		MainMenu hostMenu;
		hostMenu.setAvailableLevels({ "big_map" });
		hostMenu.enterLobby(true);
		hostMenu.updateLobby({ 0, 0, 2, false }, { { "1", "Host", false, 0, true } });
		hostMenu.onIndexRight();
		assert(hostMenu.currentConfig().mode == GameMode::TeamDeathmatch && hostMenu.currentConfig().totalPlayers == 6);
		hostMenu.onIndexDown();
		hostMenu.onIndexDown();
		const int teamColorIndex = hostMenu.currentConfig().colorIndex;
		hostMenu.onIndexRight();
		assert(hostMenu.currentConfig().colorIndex == teamColorIndex);
		bool lobbyStarted = false;
		hostMenu.setStartGameCallback([&](const GameConfig&) { lobbyStarted = true; });
		hostMenu.updateLobby({ 0, 0, 6, false, GameMode::TeamDeathmatch },
			{ { "1", "Host", false, 0, true }, { "2", "Client", true, 0, false } });
		for (int i = 0; i < 4; ++i) hostMenu.onIndexDown();
		hostMenu.onSelect();
		assert(!lobbyStarted);
		hostMenu.updateLobby({ 0, 0, 6, false, GameMode::TeamDeathmatch },
			{ { "1", "Host", false, 0, true },
				{ "2", "Client", true, 0, false, Team::Blue, GameMode::TeamDeathmatch } });
		hostMenu.onSelect();
		assert(lobbyStarted);
		MainMenu clientMenu;
		clientMenu.setAvailableLevels({ "big_map" });
		clientMenu.enterLobby(false);
		clientMenu.updateLobby({ 0, 0, 6, false, GameMode::TeamDeathmatch },
			{ { "1", "Host", false, 0, true } });
		clientMenu.onIndexDown();
		clientMenu.onIndexRight();
		assert(clientMenu.currentConfig().mode == GameMode::TeamDeathmatch && clientMenu.currentConfig().team == Team::Blue);
		for (int i = 0; i < 3; ++i) clientMenu.onIndexDown();
		clientMenu.onSelect();
		assert(clientMenu.lobbyReady());
		clientMenu.updateLobby({ 0, 0, 4, false, GameMode::FreeForAll },
			{ { "1", "Host", false, 0, true } });
		assert(!clientMenu.lobbyReady());

		LightcyclesGame host(renderer);
		LightcyclesGame client(renderer);
		assert(host.startMatch(config) && client.startMatch(config));
		OnlineFrame frame;
		frame.levelIndex = 0;
		frame.phase = OnlinePhase::Running;
		frame.cycles = host.captureCycleSnapshot(1, 10);
		frame.cycles.cycles[3].kind = SnapshotCycleKind::Human;
		frame.cycles.cycles[3].id = 2;
		frame.world = host.objects_.snapshot(10);
		frame.teamMatch = TeamMatchSnapshot{ 90000, 4, 2, false, Team::None };
		const auto encoded = serializeOnlineFrame(frame);
		assert(encoded && static_cast<unsigned char>((*encoded)[0][0]) == 2);
		OnlineFrameAssembler assembler;
		assert(!assembler.accept((*encoded)[0]));
		const auto decoded = assembler.accept((*encoded)[1]);
		assert(decoded && decoded->teamMatch && decoded->teamMatch->remainingMilliseconds == 90000
			&& decoded->teamMatch->redScore == 4 && decoded->cycles.cycles[0].team == Team::Red
			&& decoded->cycles.cycles[3].team == Team::Blue && decoded->cycles.cycles[3].spawnProtected);
		assert(client.applyOnlineFrame(*decoded, 2, 1, { 1, 2 }));
		assert(client.player_.team() == Team::Blue && client.player_.isSpawnProtected()
			&& client.redScore_ == 4 && client.blueScore_ == 2);

		frame.phase = OnlinePhase::Finished;
		frame.cycles.sequence = 11;
		frame.world.sequence = 11;
		frame.teamMatch = TeamMatchSnapshot{ 0, 5, 2, false, Team::Red };
		assert(client.applyOnlineFrame(frame, 2, 1, { 1, 2 }));
		assert(client.result_ == GameResult::PlayerLost);
		frame.teamMatch->winner = Team::Blue;
		assert(!serializeOnlineFrame(frame));

		std::string inconsistent = (*encoded)[1];
		++inconsistent[9];
		assert(!assembler.accept((*encoded)[0]));
		assert(!assembler.accept(inconsistent));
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
	std::cout << "Team deathmatch tests passed\n";
}
