#include "stdafx.h"
#include "game_motion_profiles.h"

#include <algorithm>
#include <array>

namespace motion
{
	namespace
	{
		// Serials from the RPCS3 compatibility list (all rated Playable)
		constexpr std::array<std::string_view, 8> folklore_serials
		{
			"BCUS98147", // Folklore (US)
			"BCES00050", // Folklore (EU)
			"BCJS30009", // Folks Soul: Ushinawareta Denshou (JP)
			"NPUA70001", // Folklore Demo (US)
			"NPUA70002", // Folklore Demo (US)
			"NPEA90019", // Folklore Demo (EU)
			"NPEA90020", // Folklore Demo (EU)
			"NPJA90031", // Folks Soul Demo (JP)
		};

		constexpr std::array<game_profile, 1> game_profiles
		{{
			{ "Folklore", folklore_serials, preset_id::folklore_ds3, preset_id::folklore_ds4 },
		}};
	}

	const game_profile* find_game_profile(std::string_view title_id)
	{
		for (const game_profile& profile : game_profiles)
		{
			if (std::find(profile.serials.begin(), profile.serials.end(), title_id) != profile.serials.end())
			{
				return &profile;
			}
		}

		return nullptr;
	}

	std::optional<preset_id> preset_for_handler(const game_profile& profile, pad_handler handler)
	{
		switch (handler)
		{
		case pad_handler::ds3: return profile.ds3_preset;
		case pad_handler::ds4:
		case pad_handler::dualsense: return profile.ds4_preset;
		default: return std::nullopt;
		}
	}
}
