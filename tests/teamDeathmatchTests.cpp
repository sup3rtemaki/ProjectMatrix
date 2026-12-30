#define SDL_MAIN_HANDLED
#include "lightcyclesGame.h"
#include "menu/mainMenu.h"
#include "network/steamSession.h"
#include "world/obstacles/tower.h"
#include "world/projectiles/projectile.h"

#include <algorithm>
#include <cassert>
#include <iostream>
#include <queue>
#include <sstream>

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
		std::ostringstream headLog;
		auto* previousOutput = std::cout.rdbuf(headLog.rdbuf());
		headCollision.crashCollidingHeads();
		std::cout.rdbuf(previousOutput);
		assert(headLog.str().find("[Collision] Cycle(Player, player=1") != std::string::npos);
		assert(headLog.str().find("Cycle(CPU3, bot=3") != std::string::npos);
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
		std::ostringstream wallLog;
		previousOutput = std::cout.rdbuf(wallLog.rdbuf());
		wallCollision.moveCycle(wallCollision.player_, nullptr, 0, 0.1f);
		std::cout.rdbuf(previousOutput);
		assert(wallLog.str().find("Cycle(Player, player=1") != std::string::npos);
		assert(wallLog.str().find("Wall bounds=(176,160,8,8)") != std::string::npos);
		assert(wallCollision.player_.isRespawning() && wallCollision.blueScore_ == 1);

		wallCollision.level_.placements = { { ObjectType::MineTrap, { 20, 20, 2, 2 } } };
		wallCollision.objects_.reset(wallCollision.level_, {}, std::vector<std::uint8_t>(200 * 200, 0));
		wallCollision.player_.reset({ 20, 20 }, Direction::East);
		wallCollision.player_.updateSpawnProtection(1.0f);
		std::ostringstream mineLog;
		previousOutput = std::cout.rdbuf(mineLog.rdbuf());
		wallCollision.objects_.touch(wallCollision.player_, wallCollision.player_.position());
		std::cout.rdbuf(previousOutput);
		assert(mineLog.str().find("MineTrap bounds=(160,160,16,16)") != std::string::npos);
		assert(mineLog.str().find("Cycle(Player, player=1") != std::string::npos);
		assert(!wallCollision.player_.alive());

		wallCollision.level_.placements = { { ObjectType::BoostPickup, { 20, 20, 2, 2 } } };
		wallCollision.objects_.reset(wallCollision.level_, {}, std::vector<std::uint8_t>(200 * 200, 0));
		wallCollision.player_.reset({ 20, 20 }, Direction::East);
		std::ostringstream pickupLog;
		previousOutput = std::cout.rdbuf(pickupLog.rdbuf());
		wallCollision.objects_.touch(wallCollision.player_, wallCollision.player_.position());
		std::cout.rdbuf(previousOutput);
		assert(pickupLog.str().find("BoostPickup bounds=(160,160,16,16)") != std::string::npos);
		assert(pickupLog.str().find("Cycle(Player, player=1") != std::string::npos);
		assert(wallCollision.player_.alive());

		wallCollision.level_.placements = { { ObjectType::Tower, { 25, 25, 8, 8 } } };
		wallCollision.objects_.reset(wallCollision.level_, {}, std::vector<std::uint8_t>(200 * 200, 0));
		wallCollision.player_.reset({ 45, 32 }, Direction::East);
		wallCollision.player_.updateSpawnProtection(1.0f);
		std::ostringstream projectileLog;
		previousOutput = std::cout.rdbuf(projectileLog.rdbuf());
		for (int i = 0; i < 80 && wallCollision.player_.alive(); ++i)
			wallCollision.objects_.update(0.1f, std::vector<std::uint8_t>(200 * 200, 0), { &wallCollision.player_ });
		std::cout.rdbuf(previousOutput);
		assert(!wallCollision.player_.alive());
		assert(projectileLog.str().find("Projectile bounds=") != std::string::npos);
		assert(projectileLog.str().find("from Tower bounds=") != std::string::npos);
		assert(projectileLog.str().find("Cycle(Player, player=1") != std::string::npos);

		wallCollision.level_.placements.push_back({ ObjectType::Wall, { 40, 30, 1, 6 } });
		wallCollision.objects_.reset(wallCollision.level_, {}, std::vector<std::uint8_t>(200 * 200, 0));
		wallCollision.player_.reset({ 45, 32 }, Direction::East);
		wallCollision.player_.updateSpawnProtection(1.0f);
		std::ostringstream blockedShotLog;
		previousOutput = std::cout.rdbuf(blockedShotLog.rdbuf());
		for (int i = 0; i < 80; ++i)
			wallCollision.objects_.update(0.1f, std::vector<std::uint8_t>(200 * 200, 0), { &wallCollision.player_ });
		std::cout.rdbuf(previousOutput);
		assert(wallCollision.player_.alive());
		assert(blockedShotLog.str().find("Projectile bounds=") != std::string::npos);
		assert(blockedShotLog.str().find("Wall bounds=(320,240,8,48)") != std::string::npos);

		wallCollision.level_.placements.clear();
		wallCollision.objects_.reset(wallCollision.level_, {}, std::vector<std::uint8_t>(200 * 200, 0));
		wallCollision.player_.reset({ 20, 20 }, Direction::East);
		wallCollision.enemies_[0].trail().setVertices({ { 176.0f, 100.0f }, { 176.0f, 220.0f } });
		Cycle* trailOwner = nullptr;
		std::ostringstream trailLog;
		previousOutput = std::cout.rdbuf(trailLog.rdbuf());
		const bool hitTrail = wallCollision.checkCycleCollision(wallCollision.player_,
			{ 164.0f, 164.0f }, { 180.0f, 164.0f }, trailOwner);
		std::cout.rdbuf(previousOutput);
		assert(hitTrail && trailOwner == &wallCollision.enemies_[0]);
		assert(trailLog.str().find("Trail of Cycle(CPU1, bot=1") != std::string::npos);
		assert(trailLog.str().find("segment=(176,100)-(176,220)") != std::string::npos);

		wallCollision.enemies_[0].trail().clear();
		wallCollision.player_.trail().setVertices({ { 176.0f, 100.0f }, { 176.0f, 220.0f }, { 300.0f, 220.0f } });
		std::ostringstream selfTrailLog;
		previousOutput = std::cout.rdbuf(selfTrailLog.rdbuf());
		const bool hitSelf = wallCollision.checkCycleCollision(wallCollision.player_,
			{ 164.0f, 164.0f }, { 180.0f, 164.0f }, trailOwner);
		std::cout.rdbuf(previousOutput);
		assert(hitSelf && trailOwner == &wallCollision.player_);
		assert(selfTrailLog.str().find("Trail of Cycle(Player, player=1") != std::string::npos);

		std::ostringstream boundaryLog;
		previousOutput = std::cout.rdbuf(boundaryLog.rdbuf());
		const bool hitBoundary = wallCollision.checkCycleCollision(wallCollision.player_,
			{ 4.0f, 4.0f }, { -1.0f, 4.0f }, trailOwner);
		std::cout.rdbuf(previousOutput);
		assert(hitBoundary && trailOwner == nullptr);
		assert(boundaryLog.str().find("ArenaBoundary") != std::string::npos);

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

		MainMenu captureMenu;
		captureMenu.setAvailableLevels({ "big_map", "capture_arena" });
		captureMenu.onSelect();
		captureMenu.onIndexDown();
		captureMenu.onSelect();
		captureMenu.onIndexDown();
		captureMenu.onIndexDown();
		captureMenu.onIndexLeft();
		assert(captureMenu.currentConfig().mode == GameMode::CaptureTheFlag
			&& captureMenu.currentConfig().levelIndex == 1);
		captureMenu.onIndexDown();
		captureMenu.onIndexRight();
		assert(captureMenu.currentConfig().levelIndex == 1);

		const LobbySettings captureSettings{ 6, 1, 3, false, GameMode::CaptureTheFlag };
		const auto parsedCapture = deserializeLobbySettings(serializeLobbySettings(captureSettings));
		assert(parsedCapture && parsedCapture->mode == GameMode::CaptureTheFlag && parsedCapture->aiCount == 1);
		assert(!deserializeLobbySettings("2 6 1 4 0 2"));
		MainMenu captureLobby;
		captureLobby.setAvailableLevels({ "big_map", "capture_arena" });
		captureLobby.enterLobby(true);
		captureLobby.updateLobby({ 0, 0, 2, false }, { { "1", "Host", false, 0, true } });
		captureLobby.onIndexLeft();
		assert(captureLobby.currentConfig().mode == GameMode::CaptureTheFlag
			&& captureLobby.currentConfig().levelIndex == 1);
		for (int i = 0; i < 5; ++i) captureLobby.onIndexDown();
		for (int i = 0; i < 5; ++i) captureLobby.onIndexRight();
		assert(captureLobby.currentConfig().aiCount + captureLobby.currentConfig().totalPlayers == 4);
		captureLobby.onIndexUp();
		captureLobby.onIndexRight();
		assert(captureLobby.currentConfig().aiCount + captureLobby.currentConfig().totalPlayers == 4);

		GameConfig captureConfig;
		captureConfig.mode = GameMode::CaptureTheFlag;
		captureConfig.levelIndex = 6;
		LightcyclesGame capture(renderer);
		assert(capture.startMatch(captureConfig));
		assert(capture.enemies_.size() == 3 && capture.level_.captureZones.size() == 4);
		const int width = capture.level_.width;
		const int height = capture.level_.height;
		std::vector<bool> blocked(width * height, false);
		for (const ObjectPlacement& placement : capture.level_.placements) {
			const SDL_Rect r = placement.cells;
			for (int y = r.y; y < r.y + r.h; ++y) {
				for (int x = r.x; x < r.x + r.w; ++x) {
					assert(x >= 0 && x < width && y >= 0 && y < height && !blocked[y * width + x]);
					blocked[y * width + x] = true;
				}
			}
		}
		std::vector<bool> clearance = blocked;
		for (int y = 0; y < height; ++y) {
			for (int x = 0; x < width; ++x) {
				if (!blocked[y * width + x]) continue;
				for (int dy = -2; dy <= 2; ++dy) for (int dx = -2; dx <= 2; ++dx) {
					const int nx = x + dx, ny = y + dy;
					if (nx >= 0 && nx < width && ny >= 0 && ny < height) clearance[ny * width + nx] = true;
				}
			}
		}
		std::vector<bool> reachable(width * height, false);
		std::queue<SDL_Point> pending;
		const SDL_Point flagCell{ capture.level_.flagSpawn->x / 8, capture.level_.flagSpawn->y / 8 };
		assert(!clearance[flagCell.y * width + flagCell.x]);
		pending.push(flagCell);
		reachable[flagCell.y * width + flagCell.x] = true;
		const SDL_Point offsets[] = { { 1, 0 }, { -1, 0 }, { 0, 1 }, { 0, -1 } };
		while (!pending.empty()) {
			const SDL_Point current = pending.front();
			pending.pop();
			for (const SDL_Point offset : offsets) {
				const int x = current.x + offset.x, y = current.y + offset.y;
				if (x < 0 || x >= width || y < 0 || y >= height || clearance[y * width + x]
					|| reachable[y * width + x]) continue;
				reachable[y * width + x] = true;
				pending.push({ x, y });
			}
		}
		for (const SpawnPoint& spawn : capture.level_.captureSpawns)
			assert(reachable[spawn.cell->y * width + spawn.cell->x]);
		for (const SDL_Rect& area : capture.level_.captureZones) {
			const int x = (area.x + area.w / 2) / 8, y = (area.y + area.h / 2) / 8;
			assert(reachable[y * width + x]);
		}
		capture.player_.updateSpawnProtection(1.0f);
		capture.player_.x = capture.captureFlag_->x;
		capture.player_.y = capture.captureFlag_->y;
		std::ostringstream flagLog;
		previousOutput = std::cout.rdbuf(flagLog.rdbuf());
		capture.updateCaptureObjective();
		std::cout.rdbuf(previousOutput);
		assert(flagLog.str().find("Cycle(Player, player=1") != std::string::npos);
		assert(flagLog.str().find("CaptureFlag pos=(") != std::string::npos);
		assert(capture.captureCarrier_ && *capture.captureCarrier_ == capture.captureKey(capture.player_));
		capture.handleCycleCrash(capture.player_);
		assert(!capture.captureCarrier_ && capture.captureFlag_->active);
		assert(capture.player_.isRespawning() && capture.player_.score() == 0);

		capture.player_.respawn(*capture.level_.captureSpawns[0].cell, Direction::East);
		capture.player_.updateSpawnProtection(1.0f);
		capture.captureCarrier_ = capture.captureKey(capture.player_);
		const SDL_Rect zone = capture.level_.captureZones[0];
		capture.player_.x = static_cast<float>(zone.x + zone.w / 2);
		capture.player_.y = static_cast<float>(zone.y + zone.h / 2);
		capture.updateCaptureObjective();
		assert(capture.player_.score() == 1 && !capture.captureFlag_->active);
		capture.updateCaptureClock(2.9f);
		assert(!capture.captureFlag_->active);
		capture.updateCaptureClock(0.1f);
		assert(capture.captureFlag_->active && capture.captureFlag_->x == capture.level_.flagSpawn->x);
		capture.updateCaptureClock(27.0f);
		assert(capture.captureZone_ == 1 && capture.captureRotationRemaining_ == 30.0f);
		capture.updateCaptureClock(150.0f);
		assert(capture.result_ == GameResult::PlayerWon);

		LightcyclesGame suddenCapture(renderer);
		assert(suddenCapture.startMatch(captureConfig));
		suddenCapture.player_.setScore(3);
		suddenCapture.enemies_[0].setScore(3);
		suddenCapture.updateCaptureClock(180.0f);
		assert(suddenCapture.captureSuddenDeath_ && suddenCapture.result_ == GameResult::Running);
		Cycle& lastPlace = suddenCapture.enemies_[1];
		lastPlace.updateSpawnProtection(1.0f);
		suddenCapture.captureCarrier_ = suddenCapture.captureKey(lastPlace);
		const SDL_Rect suddenZone = suddenCapture.level_.captureZones[suddenCapture.captureZone_];
		lastPlace.x = static_cast<float>(suddenZone.x + 1);
		lastPlace.y = static_cast<float>(suddenZone.y + 1);
		suddenCapture.updateCaptureObjective();
		assert(suddenCapture.result_ == GameResult::PlayerLost
			&& suddenCapture.captureWinner_ == suddenCapture.captureKey(lastPlace));

		OnlineFrame captureFrame;
		captureFrame.levelIndex = 6;
		captureFrame.phase = OnlinePhase::Running;
		captureFrame.cycles = capture.captureCycleSnapshot(1, 20);
		captureFrame.world = capture.objects_.snapshot(20);
		captureFrame.captureMatch = CaptureMatchSnapshot{ 90000, 12000, 2, false, true,
			{ 1600.0f, 1600.0f }, std::make_pair(SnapshotCycleKind::Human, std::uint64_t{ 1 }), std::nullopt };
		const auto encodedCapture = serializeOnlineFrame(captureFrame);
		assert(encodedCapture && static_cast<unsigned char>((*encodedCapture)[0][0]) == 3);
		OnlineFrameAssembler captureAssembler;
		assert(!captureAssembler.accept((*encodedCapture)[0]));
		auto decodedCapture = captureAssembler.accept((*encodedCapture)[1]);
		assert(decodedCapture && decodedCapture->captureMatch
			&& decodedCapture->captureMatch->activeZone == 2 && decodedCapture->captureMatch->carrier);
		LightcyclesGame captureClient(renderer);
		assert(captureClient.startMatch(captureConfig));
		decodedCapture->cycles.cycles[1].kind = SnapshotCycleKind::Human;
		decodedCapture->cycles.cycles[1].id = 2;
		assert(captureClient.applyOnlineFrame(*decodedCapture, 2, 1, { 1, 2 }));
		assert(captureClient.captureCarrier_ && captureClient.captureZone_ == 2);
		decodedCapture->cycles.sequence++;
		decodedCapture->world.sequence++;
		decodedCapture->captureMatch->carrier = std::make_pair(SnapshotCycleKind::Human, std::uint64_t{ 99 });
		assert(!captureClient.applyOnlineFrame(*decodedCapture, 2, 1, { 1, 2 }));
		decodedCapture->captureMatch->carrier.reset();
		decodedCapture->captureMatch->remainingMilliseconds = 0;
		decodedCapture->captureMatch->winner = std::make_pair(SnapshotCycleKind::Human, std::uint64_t{ 2 });
		decodedCapture->phase = OnlinePhase::Finished;
		assert(captureClient.applyOnlineFrame(*decodedCapture, 2, 1, { 1, 2 }));
		assert(captureClient.result_ == GameResult::PlayerWon);
		std::string mismatchedCapture = (*encodedCapture)[1];
		++mismatchedCapture[9];
		assert(!captureAssembler.accept((*encodedCapture)[0]));
		assert(!captureAssembler.accept(mismatchedCapture));
		captureFrame.captureMatch->activeZone = 4;
		assert(!serializeOnlineFrame(captureFrame));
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
