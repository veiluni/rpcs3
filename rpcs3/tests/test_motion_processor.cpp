#include <gtest/gtest.h>

#include "Emu/Io/motion_processor.h"
#include "Emu/Io/game_motion_profiles.h"

namespace motion
{
	TEST(MotionProcessor, DefaultSettingsAreIdentity)
	{
		const settings cfg{};
		EXPECT_TRUE(cfg.is_identity());

		processor proc;
		const sensor_values raw{ 530, 400, 490, 515 };
		EXPECT_EQ(proc.process(raw, cfg), raw);
	}

	TEST(MotionProcessor, OffsetIsAppliedBeforeGain)
	{
		settings cfg{};
		cfg.offset = { 10, 0, 0, 0 };
		cfg.sensitivity = { 200, 100, 100, 100 };

		processor proc;
		// (502 + 10 - 512) * 2 + 512 = 512
		EXPECT_EQ(proc.process({ 502, 512, 512, 512 }, cfg)[0], 512);
		// (522 + 10 - 512) * 2 + 512 = 552
		EXPECT_EQ(proc.process({ 522, 512, 512, 512 }, cfg)[0], 552);
	}

	TEST(MotionProcessor, OutputIsClamped)
	{
		settings cfg{};
		cfg.sensitivity = { 400, 400, 100, 100 };

		processor proc;
		const sensor_values out = proc.process({ 1000, 20, 512, 512 }, cfg);
		EXPECT_EQ(out[0], 1023);
		EXPECT_EQ(out[1], 0);
	}

	TEST(MotionProcessor, GyroDeadzoneHidesDriftAndStaysContinuous)
	{
		settings cfg{};
		cfg.gyro_deadzone = 5;

		processor proc;
		EXPECT_EQ(proc.process({ 512, 399, 512, 515 }, cfg)[3], 512);
		EXPECT_EQ(proc.process({ 512, 399, 512, 508 }, cfg)[3], 512);
		EXPECT_EQ(proc.process({ 512, 399, 512, 518 }, cfg)[3], 513);
		EXPECT_EQ(proc.process({ 512, 399, 512, 500 }, cfg)[3], 505);
		// The deadzone only affects the gyro
		EXPECT_EQ(proc.process({ 515, 399, 512, 512 }, cfg)[0], 515);
	}

	TEST(MotionProcessor, SmoothingDampsStepAndResetClearsState)
	{
		settings cfg{};
		cfg.smoothing = 50;

		processor proc;
		EXPECT_EQ(proc.process({ 512, 512, 512, 512 }, cfg)[0], 512); // First sample passes through
		EXPECT_EQ(proc.process({ 712, 512, 512, 512 }, cfg)[0], 612); // Halfway there
		EXPECT_EQ(proc.process({ 712, 512, 512, 512 }, cfg)[0], 662);

		proc.reset();
		EXPECT_EQ(proc.process({ 712, 512, 512, 512 }, cfg)[0], 712);
	}

	TEST(MotionProcessor, FlatCalibrationMovesRestPoseToDefaults)
	{
		// A controller whose sensors read slightly off while lying flat
		const std::array<f32, sensor_count> measured{ 520.4f, 391.0f, 505.6f, 509.0f };
		settings cfg{};
		cfg.offset = compute_flat_calibration(measured);

		EXPECT_EQ(cfg.offset[0], -8);
		EXPECT_EQ(cfg.offset[1], 8);
		EXPECT_EQ(cfg.offset[2], 6);
		EXPECT_EQ(cfg.offset[3], 3);

		processor proc;
		EXPECT_EQ(proc.process({ 520, 391, 506, 509 }, cfg), flat_rest_values);
	}

	TEST(MotionProcessor, DS3AndDS4YankMatchAfterTuning)
	{
		// The same physical upward yank recorded from a DS3 and a DS4 (in Sixaxis units).
		// The DS4 path reports a weaker peak. A higher Y sensitivity brings it in line.
		const sensor_values ds3_peak{ 512, 619, 520, 540 };
		const sensor_values ds4_peak{ 512, 577, 520, 540 };

		settings ds4_cfg{};
		ds4_cfg.sensitivity = { 100, 140, 100, 100 }; // (577 - 512) * 1.4 + 512 = 603

		processor ds3_proc, ds4_proc;
		const sensor_values ds3_out = ds3_proc.process(ds3_peak, settings{});
		const sensor_values ds4_out = ds4_proc.process(ds4_peak, ds4_cfg);

		EXPECT_NEAR(static_cast<int>(ds3_out[1]), static_cast<int>(ds4_out[1]), 20);
	}
}

namespace motion
{
	TEST(MotionPresets, ApplyKeepsOffsetsAndIsRecognized)
	{
		settings cfg{};
		cfg.offset = { -8, 8, 6, 3 };

		ASSERT_NE(find_matching_preset(cfg), nullptr);
		EXPECT_EQ(find_matching_preset(cfg)->id, preset_id::default_tuning);

		apply_preset(cfg, get_preset(preset_id::folklore_ds3));
		EXPECT_EQ(cfg.offset, (std::array<s32, sensor_count>{ -8, 8, 6, 3 }));
		ASSERT_NE(find_matching_preset(cfg), nullptr);
		EXPECT_EQ(find_matching_preset(cfg)->id, preset_id::folklore_ds3);

		cfg.smoothing = 37;
		EXPECT_EQ(find_matching_preset(cfg), nullptr);
	}

	TEST(MotionPresets, PresetsAreDistinct)
	{
		for (usz a = 0; a < presets.size(); a++)
		{
			settings cfg{};
			apply_preset(cfg, presets[a]);
			EXPECT_EQ(find_matching_preset(cfg), &presets[a]);
		}
	}

	TEST(GameMotionProfiles, FindsFolkloreInAllRegions)
	{
		for (const std::string_view serial : { "BCUS98147", "BCES00050", "BCJS30009", "NPUA70001" })
		{
			const game_profile* profile = find_game_profile(serial);
			ASSERT_NE(profile, nullptr) << serial;
			EXPECT_EQ(profile->name, "Folklore");
		}

		EXPECT_EQ(find_game_profile("BCUS98114"), nullptr); // Not Folklore
		EXPECT_EQ(find_game_profile(""), nullptr);
	}

	TEST(GameMotionProfiles, PicksPresetByController)
	{
		const game_profile* profile = find_game_profile("BCES00050");
		ASSERT_NE(profile, nullptr);

		EXPECT_EQ(preset_for_handler(*profile, pad_handler::ds3), preset_id::folklore_ds3);
		EXPECT_EQ(preset_for_handler(*profile, pad_handler::ds4), preset_id::folklore_ds4);
		EXPECT_EQ(preset_for_handler(*profile, pad_handler::dualsense), preset_id::folklore_ds4);
		EXPECT_EQ(preset_for_handler(*profile, pad_handler::keyboard), std::nullopt);
	}
}
