#include "stdafx.h"
#include "motion_processor.h"

#include <algorithm>
#include <cmath>

namespace motion
{
	bool settings::is_identity() const
	{
		return std::all_of(offset.begin(), offset.end(), [](s32 v) { return v == 0; }) &&
			std::all_of(sensitivity.begin(), sensitivity.end(), [](u32 v) { return v == 100; }) &&
			gyro_deadzone == 0 &&
			smoothing == 0;
	}

	sensor_values processor::process(const sensor_values& raw, const settings& cfg)
	{
		std::array<f32, sensor_count> values{};

		for (usz i = 0; i < sensor_count; i++)
		{
			// Calibration offset, then gain around the zero point
			const f32 centered = static_cast<f32>(static_cast<s32>(raw[i]) + cfg.offset[i] - sensor_center);
			f32 scaled = centered * (static_cast<f32>(cfg.sensitivity[i]) / 100.0f);

			// The gyro drifts at rest. Remove small values and keep the output continuous past the deadzone.
			if (i == 3 && cfg.gyro_deadzone > 0)
			{
				const f32 dz = static_cast<f32>(cfg.gyro_deadzone);
				const f32 magnitude = std::abs(scaled);
				scaled = magnitude <= dz ? 0.0f : std::copysign(magnitude - dz, scaled);
			}

			values[i] = scaled + sensor_center;
		}

		if (cfg.smoothing > 0 && m_has_state)
		{
			const f32 alpha = 1.0f - static_cast<f32>(std::min<u32>(cfg.smoothing, 95)) / 100.0f;

			for (usz i = 0; i < sensor_count; i++)
			{
				values[i] = m_state[i] + alpha * (values[i] - m_state[i]);
			}
		}

		m_state = values;
		m_has_state = true;

		sensor_values out{};

		for (usz i = 0; i < sensor_count; i++)
		{
			out[i] = static_cast<u16>(std::clamp<s32>(static_cast<s32>(std::lround(values[i])), sensor_min, sensor_max));
		}

		return out;
	}

	void processor::reset()
	{
		m_state = {};
		m_has_state = false;
	}

	const preset& get_preset(preset_id id)
	{
		for (const preset& p : presets)
		{
			if (p.id == id) return p;
		}

		return presets[0];
	}

	void apply_preset(settings& cfg, const preset& p)
	{
		cfg.sensitivity = p.sensitivity;
		cfg.gyro_deadzone = p.gyro_deadzone;
		cfg.smoothing = p.smoothing;
	}

	const preset* find_matching_preset(const settings& cfg)
	{
		for (const preset& p : presets)
		{
			if (cfg.sensitivity == p.sensitivity && cfg.gyro_deadzone == p.gyro_deadzone && cfg.smoothing == p.smoothing)
			{
				return &p;
			}
		}

		return nullptr;
	}

	std::array<s32, sensor_count> compute_flat_calibration(const std::array<f32, sensor_count>& averaged_raw)
	{
		std::array<s32, sensor_count> offsets{};

		for (usz i = 0; i < sensor_count; i++)
		{
			offsets[i] = static_cast<s32>(std::lround(static_cast<f32>(flat_rest_values[i]) - averaged_raw[i]));
		}

		return offsets;
	}
}
