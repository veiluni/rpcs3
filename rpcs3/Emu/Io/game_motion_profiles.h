#pragma once

#include "motion_processor.h"
#include "pad_config_types.h"

#include <optional>
#include <span>
#include <string_view>

// Games that rely on Sixaxis motion and get a tuned motion preset automatically.
// When one of these games boots for the first time without a per-game input config,
// pad_thread writes one with the preset that fits each player's controller.

namespace motion
{
	struct game_profile
	{
		std::string_view name;
		std::span<const std::string_view> serials;
		preset_id ds3_preset;
		preset_id ds4_preset; // DualShock 4 and DualSense
	};

	// Returns the profile for a title id (e.g. "BCUS98147"), or nullptr.
	const game_profile* find_game_profile(std::string_view title_id);

	// Returns the preset for a pad handler, or nothing if the handler has no profile (keyboard, XInput, ...).
	std::optional<preset_id> preset_for_handler(const game_profile& profile, pad_handler handler);
}
