#pragma once

#include "team.h"
#include "SDL.h"
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

enum class GameMode : std::uint8_t {
	FreeForAll,
	TeamDeathmatch,
	CaptureTheFlag
};

inline std::optional<std::vector<Team>> assignTeamSlots(const std::vector<Team>& preferences) {
	if (preferences.empty() || preferences.size() > 6) return std::nullopt;
	std::vector<Team> teams;
	int red = 0;
	int blue = 0;
	for (Team team : preferences) {
		if (team != Team::Red && team != Team::Blue) return std::nullopt;
		if (team == Team::Red && red == 3) team = Team::Blue;
		if (team == Team::Blue && blue == 3) team = Team::Red;
		teams.push_back(team);
		if (team == Team::Red) ++red;
		else ++blue;
	}
	while (teams.size() < 6) {
		const Team team = red < 3 ? Team::Red : Team::Blue;
		teams.push_back(team);
		if (team == Team::Red) ++red;
		else ++blue;
	}
	return teams;
}

struct GameConfig {
	std::string gameMode = "Free For All";
	GameMode mode = GameMode::FreeForAll;
	Team team = Team::Red;
	bool onlineMode = false;
	std::size_t levelIndex = 0;
	std::string levelName = "Open Arena";
	std::string lobbyId = "";
	int colorIndex = 0;
	SDL_Color playerGlow = { 0, 90, 135, 255 };
	SDL_Color playerCore = { 20, 235, 255, 255 };
	int totalPlayers = 1; // Total human players including the local player
	int aiCount = 0;      // Number of AI opponents; zero means human-only match
};

struct PlayerColorOption {
	std::string name;
	SDL_Color glow;
	SDL_Color core;
};

inline const PlayerColorOption PLAYER_COLOR_OPTIONS[] = {
	{ "Cyan (Default)", { 0, 90, 135, 255 }, { 20, 235, 255, 255 } },
	{ "Blue",           { 15, 45, 140, 255 }, { 60, 130, 255, 255 } },
	{ "Green",          { 10, 95, 45, 255 },  { 60, 255, 130, 255 } },
	{ "Yellow",         { 110, 95, 5, 255 },  { 255, 235, 50, 255 } },
	{ "Orange",         { 105, 50, 5, 255 },  { 255, 155, 35, 255 } },
	{ "Red",            { 105, 15, 30, 255 }, { 255, 45, 75, 255 } },
	{ "Purple",         { 65, 20, 115, 255 }, { 185, 95, 255, 255 } },
	{ "White",          { 80, 80, 90, 255 },  { 240, 245, 255, 255 } }
};

inline constexpr std::size_t NUM_PLAYER_COLOR_OPTIONS = sizeof(PLAYER_COLOR_OPTIONS) / sizeof(PLAYER_COLOR_OPTIONS[0]);
