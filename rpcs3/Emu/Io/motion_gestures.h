#pragma once

#include "motion_processor.h"

#include <array>

// Keyboard stand-ins for Sixaxis motion.
//
// A keyboard has no motion sensors, so motion games (Folklore captures Folks with
// an upward yank) can't be played with one. This turns held keys into the sensor
// values a real controller would report for the same movement: an orientation
// (pitch and roll, which moves gravity between the accelerometer axes), a linear
// acceleration on top of it, and a yaw rate for the gyro.
//
// The values follow the PS3 convention used by the pad handlers: X right, Y up,
// Z toward the player, sensor = 512 - MOTION_ONE_G * force_in_G, so a controller
// lying flat reads { 512, 399, 512, 512 }.
//
// Gestures last as long as their key is held, so a game running slowly (an emulator
// in a VM without a GPU) still samples them. Yank and push add a short stopping
// motion after release, like a real arm does.

namespace motion
{
	enum class gesture : u32
	{
		yank,         // Lift the controller sharply upward, nose rising: Folklore's capture pull
		shake,        // Shake side to side
		push,         // Thrust forward, away from the player
		tilt_left,    // Roll: left side down
		tilt_right,   // Roll: right side down
		tilt_forward, // Pitch: nose down
		tilt_back,    // Pitch: nose up
		twist_left,   // Turn flat to the left (gyro yaw)
		twist_right,  // Turn flat to the right (gyro yaw)

		count
	};

	static constexpr usz gesture_count = static_cast<usz>(gesture::count);

	using gesture_keys = std::array<bool, gesture_count>;

	class gesture_synth
	{
	public:
		// Advances the gestures by dt seconds and returns the sensor values for this moment.
		// strength_percent scales forces, angles and turn speed (100 = a firm real movement).
		sensor_values update(const gesture_keys& held, f32 dt, u32 strength_percent = 100);

		void reset();

		// Tuning, public for the tests
		static constexpr f32 yank_force_g = 2.0f;     // Upward acceleration while yanking
		static constexpr f32 yank_pitch_deg = 45.0f;  // The nose rises during a yank
		static constexpr f32 push_force_g = 2.0f;     // Forward acceleration while pushing
		static constexpr f32 stop_force_g = 1.5f;     // Braking after a yank or push is released
		static constexpr f32 stop_duration = 0.4f;    // Seconds
		static constexpr f32 shake_force_g = 2.5f;
		static constexpr f32 shake_hz = 4.0f;
		static constexpr f32 shake_yaw_deg_s = 200.0f;
		static constexpr f32 tilt_deg = 45.0f;
		static constexpr f32 twist_deg_s = 180.0f;
		static constexpr f32 orientation_time_constant = 0.08f; // Seconds to get most of the way to a new angle

	private:
		f32 m_pitch_deg = 0.0f; // Nose up is positive
		f32 m_roll_deg = 0.0f;  // Right side down is positive
		f32 m_shake_time = 0.0f;
		f32 m_yank_stop_left = 0.0f; // Seconds of braking still to play
		f32 m_push_stop_left = 0.0f;
		bool m_yank_was_held = false;
		bool m_push_was_held = false;
	};

	// Converts a body-frame specific force (in G, X right, Y up, Z toward the player)
	// and a yaw rate (degrees per second) into Sixaxis sensor values.
	sensor_values to_sensor_values(f32 force_x, f32 force_y, f32 force_z, f32 yaw_deg_s);
}
