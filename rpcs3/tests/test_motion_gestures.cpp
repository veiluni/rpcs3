#include <gtest/gtest.h>

#include "Emu/Io/motion_gestures.h"

namespace motion
{
	static gesture_keys keys_with(std::initializer_list<gesture> held)
	{
		gesture_keys keys{};
		for (gesture g : held) keys[static_cast<usz>(g)] = true;
		return keys;
	}

	// Runs the synth for a while so eased angles settle, and returns the last values
	static sensor_values settle(gesture_synth& synth, const gesture_keys& keys, f32 seconds = 1.0f, u32 strength = 100)
	{
		sensor_values values{};
		for (f32 t = 0.0f; t < seconds; t += 0.01f)
		{
			values = synth.update(keys, 0.01f, strength);
		}
		return values;
	}

	TEST(MotionGestures, NoKeysReadsFlatAndStill)
	{
		gesture_synth synth;
		EXPECT_EQ(synth.update({}, 0.01f), flat_rest_values);
		EXPECT_EQ(settle(synth, {}), flat_rest_values);
	}

	TEST(MotionGestures, YankPushesUpAndRaisesTheNose)
	{
		gesture_synth synth;
		const sensor_values v = settle(synth, keys_with({ gesture::yank }));

		// Gravity's share on Y (cos 45) plus 2 G of lift: far more force "up" than at rest
		EXPECT_LT(v[1], flat_rest_values[1] - 150);
		// Nose up tips gravity toward the far end (-Z), which reads above center
		EXPECT_GT(v[2], 512 + 70);
		EXPECT_EQ(v[0], 512);
		EXPECT_EQ(v[3], 512);
	}

	TEST(MotionGestures, YankLastsWhileHeld)
	{
		gesture_synth synth;
		const gesture_keys keys = keys_with({ gesture::yank });
		const sensor_values early = settle(synth, keys, 0.5f);
		const sensor_values late = settle(synth, keys, 5.0f);
		EXPECT_NEAR(early[1], late[1], 1);
		EXPECT_LT(late[1], flat_rest_values[1] - 150);
	}

	TEST(MotionGestures, YankReleaseBrakesThenRests)
	{
		gesture_synth synth;
		settle(synth, keys_with({ gesture::yank }), 0.5f);

		// Just after release: less force up than gravity alone (the arm stops the controller)
		const sensor_values braking = synth.update({}, 0.01f);
		EXPECT_GT(braking[1], flat_rest_values[1]);

		// After the braking time and easing, it lies flat again
		EXPECT_EQ(settle(synth, {}, 2.0f), flat_rest_values);
	}

	TEST(MotionGestures, TiltsMoveGravityBetweenAxes)
	{
		gesture_synth right;
		const sensor_values r = settle(right, keys_with({ gesture::tilt_right }));
		EXPECT_GT(r[0], 512 + 70);
		EXPECT_GT(r[1], flat_rest_values[1] + 25);

		gesture_synth left;
		EXPECT_LT(settle(left, keys_with({ gesture::tilt_left }))[0], 512 - 70);

		gesture_synth forward;
		EXPECT_LT(settle(forward, keys_with({ gesture::tilt_forward }))[2], 512 - 70);

		gesture_synth back;
		EXPECT_GT(settle(back, keys_with({ gesture::tilt_back }))[2], 512 + 70);
	}

	TEST(MotionGestures, OppositeTiltsCancel)
	{
		gesture_synth synth;
		EXPECT_EQ(settle(synth, keys_with({ gesture::tilt_left, gesture::tilt_right })), flat_rest_values);
	}

	TEST(MotionGestures, PushIsForward)
	{
		gesture_synth synth;
		const sensor_values v = settle(synth, keys_with({ gesture::push }));
		// 2 G away from the player (-Z) reads above center
		EXPECT_EQ(v[2], 512 + 2 * 113);
	}

	TEST(MotionGestures, TwistTurnsTheGyro)
	{
		gesture_synth left;
		EXPECT_GT(settle(left, keys_with({ gesture::twist_left }))[3], 512 + 200);

		gesture_synth right;
		EXPECT_LT(settle(right, keys_with({ gesture::twist_right }))[3], 512 - 200);
	}

	TEST(MotionGestures, ShakeSwingsBothWays)
	{
		gesture_synth synth;
		const gesture_keys keys = keys_with({ gesture::shake });

		u16 min_x = 1023, max_x = 0;
		for (int i = 0; i < 100; i++)
		{
			const sensor_values v = synth.update(keys, 0.01f);
			min_x = std::min(min_x, v[0]);
			max_x = std::max(max_x, v[0]);
		}

		EXPECT_LT(min_x, 512 - 200);
		EXPECT_GT(max_x, 512 + 200);
	}

	TEST(MotionGestures, StrengthScalesForce)
	{
		gesture_synth normal, strong;
		const sensor_values n = settle(normal, keys_with({ gesture::push }), 1.0f, 100);
		const sensor_values s = settle(strong, keys_with({ gesture::push }), 1.0f, 150);
		EXPECT_EQ(n[2], 512 + 226);
		EXPECT_EQ(s[2], 512 + 339);
	}

	TEST(MotionGestures, ValuesStayInRange)
	{
		gesture_synth synth;
		gesture_keys all{};
		all.fill(true);
		for (int i = 0; i < 200; i++)
		{
			for (u16 v : synth.update(all, 0.01f, 300))
			{
				EXPECT_LE(v, 1023);
			}
		}
	}

	TEST(MotionGestures, ResetForgetsState)
	{
		gesture_synth synth;
		settle(synth, keys_with({ gesture::tilt_right, gesture::yank }), 0.5f);
		synth.reset();
		EXPECT_EQ(synth.update({}, 0.01f), flat_rest_values);
	}
}
