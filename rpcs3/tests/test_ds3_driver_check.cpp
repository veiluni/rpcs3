#include <gtest/gtest.h>

#include "Input/ds3_driver_check.h"

namespace ds3_driver_check
{
	namespace
	{
		device_info make(std::string service, std::string inf_section, bool has_problem = false)
		{
			device_info info{};
			info.instance_id = "USB\\VID_054C&PID_0268\\5&1234";
			info.service = std::move(service);
			info.inf_section = std::move(inf_section);
			info.has_problem = has_problem;
			return info;
		}
	}

	TEST(DS3DriverCheck, ClassifiesDrivers)
	{
		EXPECT_EQ(classify_driver(make("mshidumdf", "dshidmini.USB.Win11")), driver_kind::dshidmini);
		EXPECT_EQ(classify_driver(make("mshidumdf", "DsHidMini.BTH")), driver_kind::dshidmini);
		EXPECT_EQ(classify_driver(make("sixaxis", "")), driver_kind::sony_sixaxis);
		EXPECT_EQ(classify_driver(make("HidUsb", "HID_Inst.NT")), driver_kind::generic_hid);
		EXPECT_EQ(classify_driver(make("WinUSB", "")), driver_kind::winusb);
		EXPECT_EQ(classify_driver(make("libusbK", "")), driver_kind::winusb);
		EXPECT_EQ(classify_driver(make("", "")), driver_kind::none);
		EXPECT_EQ(classify_driver(make("mshidumdf", "SomethingElse")), driver_kind::other);
	}

	TEST(DS3DriverCheck, ReadableControllerIsAlwaysOk)
	{
		EXPECT_EQ(diagnose({ make("WinUSB", "") }, 1), status::ok);
		EXPECT_EQ(diagnose({}, 1), status::ok);
	}

	TEST(DS3DriverCheck, NothingConnected)
	{
		EXPECT_EQ(diagnose({}, 0), status::not_connected);
	}

	TEST(DS3DriverCheck, DsHidMiniInOtherModeNeedsSXS)
	{
		EXPECT_EQ(diagnose({ make("mshidumdf", "dshidmini.USB.Win11") }, 0), status::wrong_dshidmini_mode);
	}

	TEST(DS3DriverCheck, FailingDsHidMiniCountsAsMissing)
	{
		EXPECT_EQ(diagnose({ make("mshidumdf", "dshidmini.USB.Win11", true) }, 0), status::driver_missing);
	}

	TEST(DS3DriverCheck, NoDriverOrGenericHidIsMissing)
	{
		EXPECT_EQ(diagnose({ make("", "", true) }, 0), status::driver_missing);
		EXPECT_EQ(diagnose({ make("HidUsb", "HID_Inst.NT") }, 0), status::driver_missing);
	}

	TEST(DS3DriverCheck, ScpToolkitDriverWinsOverOtherProblems)
	{
		// Two controllers: one needs SXS mode, the other has a leftover WinUSB driver.
		// The WinUSB driver must go first, so report it.
		EXPECT_EQ(diagnose({ make("mshidumdf", "dshidmini.USB"), make("WinUSB", "") }, 0), status::conflicting_driver);
	}

	TEST(DS3DriverCheck, UnknownDriverWithoutError)
	{
		EXPECT_EQ(diagnose({ make("sixaxis", "") }, 0), status::unknown);
	}

	TEST(DS3DriverCheck, EveryStatusHasAnExplanation)
	{
		for (const status s : { status::ok, status::not_connected, status::driver_missing, status::wrong_dshidmini_mode, status::conflicting_driver, status::unknown })
		{
			EXPECT_FALSE(describe(s).empty());
		}
	}
}
