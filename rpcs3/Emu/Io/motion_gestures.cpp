#include "stdafx.h"
#include "motion_gestures.h"
#include "pad_types.h"

#include <algorithm>
#include <cmath>

namespace motion
{
	static constexpr f32 pi = 3.14159265358979f;
	static constexpr f32 deg_to_rad = pi / 180.0f;

	// Same scale as the DualShock 4 and DualSense handlers: 123 sensor units per 90 degrees per second
	static constexpr f32 gyro_units_per_deg_s = 123.0f / 90.0f;

	static u16 to_sensor(f32 value)
	{
		return static_cast<u16>(std::clamp(static_cast<s32>(std::lround(value)), sensor_min, sensor_max));
	}

	sensor_values to_sensor_values(f32 force_x, f32 force_y, f32 force_z, f32 yaw_deg_s)
	{
		return
		{
			to_sensor(sensor_center - MOTION_ONE_G * force_x),
			to_sensor(sensor_center - MOTION_ONE_G * force_y),
			to_sensor(sensor_center - MOTION_ONE_G * force_z),
			to_sensor(sensor_center + yaw_deg_s * gyro_units_per_deg_s),
		};
	}

	void gesture_synth::reset()
	{
		*this = gesture_synth{};
	}

	sensor_values gesture_synth::update(const gesture_keys& held, f32 dt, u32 strength_percent)
	{
		dt = std::clamp(dt, 0.0f, 0.5f);
		const f32 strength = static_cast<f32>(strength_percent) / 100.0f;

		const auto is_held = [&held](gesture g) { return held[static_cast<usz>(g)]; };

		const bool yank = is_held(gesture::yank);
		const bool push = is_held(gesture::push);

		// Braking after release
		if (m_yank_was_held && !yank) m_yank_stop_left = stop_duration;
		if (m_push_was_held && !push) m_push_stop_left = stop_duration;
		if (yank) m_yank_stop_left = 0.0f;
		if (push) m_push_stop_left = 0.0f;
		m_yank_was_held = yank;
		m_push_was_held = push;

		const bool yank_stopping = m_yank_stop_left > 0.0f;
		const bool push_stopping = m_push_stop_left > 0.0f;
		m_yank_stop_left = std::max(0.0f, m_yank_stop_left - dt);
		m_push_stop_left = std::max(0.0f, m_push_stop_left - dt);

		// Orientation: ease toward the angle the held keys ask for
		const f32 max_angle = 89.0f;
		const f32 tilt = std::min(tilt_deg * strength, max_angle);

		f32 target_pitch = 0.0f;
		if (is_held(gesture::tilt_back)) target_pitch += tilt;
		if (is_held(gesture::tilt_forward)) target_pitch -= tilt;
		if (yank) target_pitch = std::max(target_pitch, std::min(yank_pitch_deg * strength, max_angle));

		f32 target_roll = 0.0f;
		if (is_held(gesture::tilt_right)) target_roll += tilt;
		if (is_held(gesture::tilt_left)) target_roll -= tilt;

		const f32 ease = dt <= 0.0f ? 0.0f : 1.0f - std::exp(-dt / orientation_time_constant);
		m_pitch_deg += (target_pitch - m_pitch_deg) * ease;
		m_roll_deg += (target_roll - m_roll_deg) * ease;

		// Gravity as the controller feels it: 1 G "up" in world space, turned into the controller's frame
		const f32 pitch = m_pitch_deg * deg_to_rad;
		const f32 roll = m_roll_deg * deg_to_rad;

		f32 force_x = -std::sin(roll) * std::cos(pitch);
		f32 force_y = std::cos(roll) * std::cos(pitch);
		f32 force_z = -std::sin(pitch);
		f32 yaw = 0.0f;

		// Linear movement on top of gravity
		if (yank) force_y += yank_force_g * strength;
		else if (yank_stopping) force_y -= stop_force_g * strength;

		if (push) force_z -= push_force_g * strength;
		else if (push_stopping) force_z += stop_force_g * strength;

		if (is_held(gesture::shake))
		{
			m_shake_time += dt;
			const f32 phase = 2.0f * pi * shake_hz * m_shake_time;
			force_x += shake_force_g * strength * std::sin(phase);
			yaw += shake_yaw_deg_s * strength * std::cos(phase);
		}
		else
		{
			m_shake_time = 0.0f;
		}

		if (is_held(gesture::twist_left)) yaw += twist_deg_s * strength;
		if (is_held(gesture::twist_right)) yaw -= twist_deg_s * strength;

		return to_sensor_values(force_x, force_y, force_z, yaw);
	}
}
