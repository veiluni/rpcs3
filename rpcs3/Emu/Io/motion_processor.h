#pragma once

#include "util/types.hpp"

#include <array>

// Shared post-processing for Sixaxis motion data.
//
// Every pad handler (DS3, DS4, DualSense, ...) converts its raw IMU report into
// PS3 Sixaxis sensor units (0..1023, 512 = zero, MOTION_ONE_G = 113 per G) and
// writes them into Pad::m_sensors. This class is applied afterwards, so every
// controller goes through the same calibration and tuning. A DS3 and a DS4
// then feel the same in motion games like Folklore.
//
// Sensor order matches Pad::m_sensors: 0 = X, 1 = Y, 2 = Z (accelerometer), 3 = G (gyro yaw).

namespace motion
{
	static constexpr usz sensor_count = 4;

	using sensor_values = std::array<u16, sensor_count>;

	// Expected readings of a controller lying flat and still (see DEFAULT_MOTION_* in pad_types.h)
	static constexpr sensor_values flat_rest_values{ 512, 399, 512, 512 };

	// The value every axis is scaled around. 512 is "zero force" / "no rotation".
	static constexpr s32 sensor_center = 512;
	static constexpr s32 sensor_min = 0;
	static constexpr s32 sensor_max = 1023;

	struct settings
	{
		// Added to the raw value before anything else (from calibration). Sensor units.
		std::array<s32, sensor_count> offset{};

		// Gain around the center value, in percent. 100 = unchanged.
		std::array<u32, sensor_count> sensitivity{ 100, 100, 100, 100 };

		// Deadzone for the gyro around its center, in sensor units. Hides drift at rest.
		u32 gyro_deadzone = 0;

		// Exponential smoothing in percent (0 = off, 95 = heavy). Higher values hide
		// jitter but delay quick gestures, so keep this low for flick or yank games.
		u32 smoothing = 0;

		bool is_identity() const;
	};

	class processor
	{
	public:
		// Applies the settings to one frame of sensor values and returns the result.
		sensor_values process(const sensor_values& raw, const settings& cfg);

		// Forgets the smoothing state, e.g. after a reconnect.
		void reset();

	private:
		std::array<f32, sensor_count> m_state{};
		bool m_has_state = false;
	};

	// Computes calibration offsets from the averaged raw readings of a controller lying flat and still.
	std::array<s32, sensor_count> compute_flat_calibration(const std::array<f32, sensor_count>& averaged_raw);
}
