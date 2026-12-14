#pragma once
#include <valvefilevdf/vdf_parser.hpp>

const std::unordered_map<std::string, const char*> STEAM_APP_IDS = {
	//{"1454890", "Titanfall"}, // Titanfall - we're not quite there yet with R1 support so let's hold off for now!
	{"1237970", "Titanfall2"}, // Titanfall 2
	{"1172470", "Apex Legends"}, // Apex Legends
};

enum class GameFinderGame_e : uint32_t
{
	INVALID = 0,

	TITANFALL_1,
	TITANFALL_2,

	APEX_LEGENDS = 5,
};

enum class GameDistributionPlatform_e : uint32_t
{
	STEAM,
	EA
};

struct GameFinderResults_s
{
	struct GameDescriptor_s
	{
		std::filesystem::path gamePath;
		GameFinderGame_e gameType;
		GameDistributionPlatform_e gameDistributionPlatform;
	};

	std::vector<GameDescriptor_s> gameDescriptors;
};

inline void GameFinder_AddGameTypeFromFiles(GameFinderResults_s::GameDescriptor_s* const gameDescriptor, std::string_view const appId = {})
{
	std::error_code ec;
	if (std::filesystem::exists(gameDescriptor->gamePath / "Titanfall2.exe", ec) or appId == "1237970")
	{
		gameDescriptor->gameType = GameFinderGame_e::TITANFALL_2;
	}
	else if (std::filesystem::exists(gameDescriptor->gamePath / "r5apexdata.bin", ec)
		or std::filesystem::exists(gameDescriptor->gamePath / "r5apex.exe", ec)
		or std::filesystem::exists(gameDescriptor->gamePath / "r5apex_dx12.exe", ec)
		or appId == "1172470")
	{
		gameDescriptor->gameType = GameFinderGame_e::APEX_LEGENDS;
	}
	else
	{
		gameDescriptor->gameType = GameFinderGame_e::INVALID;
	}
}

inline std::optional<std::filesystem::path> GameFinder_LocateLinuxSteamRoot()
{
	std::vector<std::filesystem::path> candidates;
	if (char const *envSteam = std::getenv("RSX_STEAM_PATH"); envSteam and envSteam[0] != '\0')
	{
		candidates.emplace_back(envSteam);
	}
	if (char const *xdgData = std::getenv("XDG_DATA_HOME"); xdgData and xdgData[0] != '\0')
	{
		candidates.push_back(std::filesystem::path(xdgData) / "Steam");
	}
	if (char const *home = std::getenv("HOME"); home and home[0] != '\0')
	{
		std::filesystem::path const homePath{home};
		candidates.push_back(homePath / ".local/share/Steam");
		candidates.push_back(homePath / ".steam/steam");
		candidates.push_back(homePath / ".steam/root");
		candidates.push_back(homePath / ".var/app/com.valvesoftware.Steam/.local/share/Steam");
	}

	std::error_code ec;
	for (auto const &candidate : candidates)
	{
		if (std::filesystem::exists(candidate / "steamapps" / "libraryfolders.vdf", ec))
			return candidate;
		if (std::filesystem::exists(candidate / "config" / "libraryfolders.vdf", ec))
			return candidate;
	}
	return std::nullopt;
}

inline bool GameFinder_FindAllCompatibleSteamGames(GameFinderResults_s* const results)
{
	assert(results);

	auto const steamRootOpt = GameFinder_LocateLinuxSteamRoot();
	if (not steamRootOpt.has_value())
	{
		Log("GameFinder: Failed to locate steam installation\n");
		return false;
	}

	std::error_code ec;
	std::filesystem::path vdfPath = *steamRootOpt / "steamapps" / "libraryfolders.vdf";
	if (not std::filesystem::exists(vdfPath, ec))
		vdfPath = *steamRootOpt / "config" / "libraryfolders.vdf";

	std::ifstream lfStream(vdfPath, std::ios::in);
	if (not lfStream.is_open())
	{
		Log("GameFinder: Failed to open libraryfolders.vdf\n");
		return false;
	}

	auto root = tyti::vdf::read(lfStream);
	if (root.name != "libraryfolders")
		return false;

	std::unordered_set<std::string> seenCanonicalPaths;
	for (auto& child : root.childs)
	{
		if (not child.second or not child.second->childs.contains("apps"))
			continue;

		auto pathIt = child.second->attribs.find("path");
		if (pathIt == child.second->attribs.end())
			continue;

		std::filesystem::path const libraryPath = std::filesystem::path(pathIt->second) / "steamapps" / "common";

		for (auto& app : child.second->childs["apps"]->attribs)
		{
			if (auto it = STEAM_APP_IDS.find(app.first); it != STEAM_APP_IDS.end())
			{
				std::filesystem::path const gamePath = libraryPath / it->second;
				if (std::filesystem::exists(gamePath, ec))
				{
					auto const canonical = std::filesystem::weakly_canonical(gamePath, ec).string();
					if (not seenCanonicalPaths.insert(canonical).second)
						continue;

					GameFinderResults_s::GameDescriptor_s gameDescriptor{};
					gameDescriptor.gamePath = gamePath;
					gameDescriptor.gameDistributionPlatform = GameDistributionPlatform_e::STEAM;
					GameFinder_AddGameTypeFromFiles(&gameDescriptor, app.first);

					if (gameDescriptor.gameType != GameFinderGame_e::INVALID)
						results->gameDescriptors.emplace_back(std::move(gameDescriptor));
				}
			}
		}
	}

	return true;
}

inline bool GameFinder_FindAllCompatibleEAGames(GameFinderResults_s* const results)
{
	assert(results);
	// EA Desktop has no native Linux registry installation; Wine/Lutris users can open files directly or set RSX_EA_GAME_PATH.
	if (char const *eaPathEnv = std::getenv("RSX_EA_GAME_PATH"); eaPathEnv and eaPathEnv[0] != '\0')
	{
		std::error_code ec;
		std::filesystem::path const gamePath{eaPathEnv};
		if (std::filesystem::exists(gamePath, ec))
		{
			GameFinderResults_s::GameDescriptor_s desc{};
			desc.gamePath = gamePath;
			desc.gameDistributionPlatform = GameDistributionPlatform_e::EA;
			GameFinder_AddGameTypeFromFiles(&desc);
			if (desc.gameType != GameFinderGame_e::INVALID)
			{
				results->gameDescriptors.emplace_back(std::move(desc));
				return true;
			}
		}
	}
	return false;
}
