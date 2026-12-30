#include "SDL.h"
#include "SDL_ttf.h"
#include "lightcyclesGame.h"
#include "menu/mainMenu.h"
#include "network/steamSession.h"
#include "res_path.h"
#include "systems/mainMenuSystem.h"
#include "timeController.h"

#include <algorithm>
#include <cstdlib>
#include <ctime>
#include <optional>
#include <vector>

int main(int, char**) {
	std::srand(static_cast<unsigned int>(std::time(nullptr)));

	if (SDL_Init(SDL_INIT_VIDEO | SDL_INIT_TIMER) != 0) {
		return 1;
	}

	if (TTF_Init() != 0) {
		SDL_Quit();
		return 1;
	}

	SDL_DisplayMode desktop{};
	int initialWidth = LightcyclesGame::DEFAULT_WINDOW_WIDTH;
	int initialHeight = LightcyclesGame::DEFAULT_WINDOW_HEIGHT;
	if (SDL_GetDesktopDisplayMode(0, &desktop) == 0 && desktop.w > 0 && desktop.h > 0) {
		initialWidth = desktop.w;
		initialHeight = desktop.h;
	}

	// Common resolutions that fit the desktop, plus the desktop resolution itself.
	std::vector<DisplayMode> displayModes;
	for (const DisplayMode& candidate : std::vector<DisplayMode>{ { 960, 640 }, { 1024, 768 }, { 1280, 720 },
		{ 1280, 800 }, { 1366, 768 }, { 1600, 900 }, { 1680, 1050 }, { 1920, 1080 }, { 2560, 1440 }, { 3840, 2160 } }) {
		if (candidate.width <= initialWidth && candidate.height <= initialHeight) displayModes.push_back(candidate);
	}
	const DisplayMode desktopMode{ initialWidth, initialHeight };
	if (std::find(displayModes.begin(), displayModes.end(), desktopMode) == displayModes.end()) {
		displayModes.push_back(desktopMode);
	}
	std::sort(displayModes.begin(), displayModes.end(), [](const DisplayMode& a, const DisplayMode& b) {
		return a.width * a.height < b.width * b.height;
	});
	const std::size_t desktopIndex = static_cast<std::size_t>(
		std::find(displayModes.begin(), displayModes.end(), desktopMode) - displayModes.begin());

	SDL_Window* window = SDL_CreateWindow("Vertex2D Lightcycles",
		SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED,
		initialWidth, initialHeight, SDL_WINDOW_SHOWN | SDL_WINDOW_RESIZABLE);
	if (window == nullptr) {
		SDL_Quit();
		return 1;
	}

	SDL_Renderer* renderer = SDL_CreateRenderer(window, -1,
		SDL_RENDERER_ACCELERATED | SDL_RENDERER_PRESENTVSYNC);
	if (renderer == nullptr) {
		renderer = SDL_CreateRenderer(window, -1, SDL_RENDERER_SOFTWARE);
	}
	if (renderer == nullptr) {
		SDL_DestroyWindow(window);
		SDL_Quit();
		return 1;
	}

	SDL_SetHint(SDL_HINT_RENDER_SCALE_QUALITY, "0");
	SDL_RenderSetLogicalSize(renderer, initialWidth, initialHeight);

	{
		SteamSessionService steamSession;
		steamSession.initialize();

		LightcyclesGame game(renderer, &steamSession);
		game.setResolution(initialWidth, initialHeight);
		MainMenu mainMenu;
		mainMenu.setRenderer(renderer);
		mainMenu.setResourcePath(getResourcePath());
		mainMenu.setAvailableLevels(game.getAvailableLevelNames());
		mainMenu.setDisplayModes(displayModes, desktopIndex, false);

		RenderContext menuRenderContext;
		menuRenderContext.renderer = renderer;
		menuRenderContext.camera = { 0, 0, initialWidth, initialHeight };

		mainMenu.setDisplayChangedCallback([&](const DisplayMode& mode, bool fullscreen) {
			if (fullscreen) {
				SDL_SetWindowSize(window, mode.width, mode.height);
				SDL_SetWindowFullscreen(window, SDL_WINDOW_FULLSCREEN_DESKTOP);
			}
			else {
				SDL_SetWindowFullscreen(window, 0);
				SDL_SetWindowSize(window, mode.width, mode.height);
				SDL_SetWindowPosition(window, SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED);
			}
			SDL_RenderSetLogicalSize(renderer, mode.width, mode.height);
			menuRenderContext.camera = { 0, 0, mode.width, mode.height };
			game.setResolution(mode.width, mode.height);
		});
		MainMenuSystem menuSystem(&mainMenu, menuRenderContext);

		bool appRunning = true;
		enum class LobbyRequest { Host, Join };
		std::optional<LobbyRequest> pendingLobby;
		std::uint64_t lobbyOwner = 0;
		std::string lastSettings;
		int lastColor = -1;
		Team lastTeam = Team::None;
		GameMode lastMode = GameMode::FreeForAll;
		bool lastReady = false;
		bool wasInMatch = false;

		menuSystem.setStartGameCallback([&](const GameConfig& config) {
			if (config.onlineMode) {
				if (!steamSession.isHost() || lobbyOwner != steamSession.hostSteamId()
					|| !steamSession.lobbyInfo().available) {
					mainMenu.setLobbyMessage("LOBBY IS NOT AVAILABLE");
					return;
				}
				const auto& peers = steamSession.peers();
				if (config.mode == GameMode::TeamDeathmatch && peers.size() > 6) {
					mainMenu.setLobbyMessage("TEAM DEATHMATCH SUPPORTS UP TO 6 PLAYERS");
					return;
				}
				if (config.mode == GameMode::CaptureTheFlag && (peers.size() > 4
					|| peers.size() + static_cast<std::size_t>(config.aiCount) > 4)) {
					mainMenu.setLobbyMessage("CAPTURE THE FLAG SUPPORTS UP TO 4 PLAYERS");
					return;
				}
				if (peers.empty() || std::any_of(peers.begin(), peers.end(),
					[&](const SteamPeerInfo& peer) {
						return !peer.isHost && (!peer.ready || peer.colorIndex < 0 || peer.mode != config.mode);
					})) {
					mainMenu.setLobbyMessage("WAITING FOR ALL PLAYERS TO BE READY");
					return;
				}
				if (!steamSession.setLobbyJoinable(false)) {
					mainMenu.setLobbyMessage("COULD NOT CLOSE LOBBY");
					return;
				}
				const auto members = steamSession.lobbyMemberIds();
				if (members.size() != peers.size() || std::any_of(peers.begin(), peers.end(),
					[&](const SteamPeerInfo& peer) {
						return std::none_of(members.begin(), members.end(),
							[&](std::uint64_t id) { return std::to_string(id) == peer.steamId; });
					})) {
					steamSession.setLobbyJoinable(true);
					mainMenu.setLobbyMessage("PLAYERS CHANGED; CHECK READY STATUS");
					return;
				}
				GameConfig matchConfig = config;
				matchConfig.totalPlayers = static_cast<int>(peers.size());
				if (!game.startMatch(matchConfig)) {
					steamSession.setLobbyJoinable(true);
					mainMenu.setLobbyMessage("COULD NOT START MATCH");
					return;
				}
				const LobbySettings settings{ static_cast<int>(config.levelIndex), config.aiCount, config.totalPlayers, true, config.mode };
				if (!steamSession.publishLobbySettings(settings)) {
					game.returnToMenu();
					mainMenu.leaveLobbyScreen("COULD NOT START MATCH");
				}
				return;
			}
			game.startMatch(config);
		});

		mainMenu.setHostLobbyCallback([&]() {
			const GameConfig& config = mainMenu.currentConfig();
			if (steamSession.startHostSession(config.levelName, config.totalPlayers)) {
				pendingLobby = LobbyRequest::Host;
				mainMenu.setLobbyMessage("CREATING LOBBY...");
			}
			else mainMenu.setLobbyMessage("COULD NOT CREATE LOBBY");
		});
		mainMenu.setJoinLobbyCallback([&](const std::string& id) {
			if (steamSession.joinLobbyById(id)) {
				pendingLobby = LobbyRequest::Join;
				mainMenu.setLobbyMessage("JOINING LOBBY...");
			}
			else mainMenu.setLobbyMessage("COULD NOT JOIN LOBBY");
		});
		mainMenu.setLeaveLobbyCallback([&]() {
			steamSession.leaveLobby();
			lobbyOwner = 0;
		});

		menuSystem.setQuitCallback([&]() {
			appRunning = false;
		});

		TimeController gameTime;
		gameTime.reset();

		while (appRunning && !game.isExitRequested()) {
			SDL_Event event;
			while (SDL_PollEvent(&event)) {
				if (game.isInMenu()) {
					if (pendingLobby && event.type == SDL_KEYDOWN
						&& event.key.keysym.scancode == SDL_SCANCODE_ESCAPE) {
						steamSession.leaveLobby();
						pendingLobby.reset();
						mainMenu.leaveLobbyScreen("");
						continue;
					}
					if (pendingLobby && event.type != SDL_QUIT) continue;
					menuSystem.update(event);
				}
				else {
					game.handleEvent(event);
				}
			}

			gameTime.updateTime();

			steamSession.update();
			if (pendingLobby) {
				if (steamSession.lobbyInfo().available) {
					const bool host = *pendingLobby == LobbyRequest::Host;
					lobbyOwner = steamSession.hostSteamId();
					mainMenu.enterLobby(host);
					lastSettings.clear();
					lastColor = -1;
					lastTeam = Team::None;
					lastMode = GameMode::FreeForAll;
					lastReady = false;
					pendingLobby.reset();
				}
				else if (steamSession.state() == SteamSessionState::Offline) {
					std::cerr << "[App] Steam lobby request failed" << std::endl;
					pendingLobby.reset();
					mainMenu.leaveLobbyScreen("LOBBY REQUEST FAILED");
				}
			}
			if (game.isInMenu() && wasInMatch) {
				mainMenu.leaveLobbyScreen("");
				lobbyOwner = 0;
			}
			wasInMatch = !game.isInMenu();
			if (game.isInMenu() && mainMenu.currentScreen() == MainMenuScreen::Lobby) {
				if (!steamSession.lobbyInfo().available || lobbyOwner == 0 || steamSession.hostSteamId() != lobbyOwner) {
					steamSession.leaveLobby();
					mainMenu.leaveLobbyScreen("HOST LEFT THE LOBBY");
				}
				else {
					if (steamSession.isHost()) {
						const GameConfig& current = mainMenu.currentConfig();
						mainMenu.updateLobby({ static_cast<int>(current.levelIndex), current.aiCount,
							current.totalPlayers, false, current.mode }, steamSession.peers());
					}
					const GameConfig& config = mainMenu.currentConfig();
					if (config.colorIndex != lastColor || config.team != lastTeam || config.mode != lastMode
						|| mainMenu.lobbyReady() != lastReady) {
						steamSession.setLocalLobbyPlayer(mainMenu.lobbyReady(), config.colorIndex, config.team, config.mode);
						lastColor = config.colorIndex;
						lastTeam = config.team;
						lastMode = config.mode;
						lastReady = mainMenu.lobbyReady();
					}
					if (steamSession.isHost()) {
						const LobbySettings settings{ static_cast<int>(config.levelIndex), config.aiCount, config.totalPlayers, false, config.mode };
						const std::string serialized = serializeLobbySettings(settings);
						if (serialized != lastSettings) {
							if (steamSession.publishLobbySettings(settings)) lastSettings = serialized;
							else mainMenu.setLobbyMessage("COULD NOT UPDATE LOBBY");
						}
					}
					const auto settings = steamSession.lobbySettings();
					if (settings) {
						mainMenu.updateLobby(*settings, steamSession.peers());
						if (!steamSession.isHost() && settings->started) {
							if (static_cast<std::size_t>(settings->levelIndex) >= game.getAvailableLevelNames().size()
								|| !mainMenu.lobbyReady() || !game.startMatch(mainMenu.currentConfig())) {
								steamSession.leaveLobby();
								mainMenu.leaveLobbyScreen("COULD NOT JOIN MATCH");
							}
						}
					}
				}
			}
			if (game.isInMenu()) {
				steamSession.refreshLobbyList();
				mainMenu.setAvailableLobbies(steamSession.availableLobbies());
			}

			if (game.isInMenu()) {
				SDL_SetRenderDrawColor(renderer, 0, 0, 0, 255);
				SDL_RenderClear(renderer);
				menuSystem.render();
				SDL_RenderPresent(renderer);
			}
			else {
				game.update(gameTime.dT);
				game.render();
			}
		}
	}

	SDL_DestroyRenderer(renderer);
	SDL_DestroyWindow(window);
	TTF_Quit();
	SDL_Quit();
	return 0;
}
