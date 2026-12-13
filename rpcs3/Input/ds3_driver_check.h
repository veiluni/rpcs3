#pragma once

#include "util/types.hpp"

#include <string>
#include <string_view>
#include <vector>

// Works out why a DualShock 3 can't be used on Windows.
//
// RPCS3 reads the DS3 the way Sony's sixaxis.sys driver exposes it. On Windows 10/11 that
// means DsHidMini (https://github.com/nefarius/DsHidMini) in its "SXS" HID device mode.
// In any other mode, or with another driver, the controller is plugged in but RPCS3
// can't read it, and until now the only hint was a generic line in the log.

namespace ds3_driver_check
{
	enum class driver_kind
	{
		none,         // No driver installed, or Windows couldn't start it
		dshidmini,    // DsHidMini (any mode)
		sony_sixaxis, // Sony's own sixaxis.sys
		generic_hid,  // Windows' built-in HID driver, which can't read the DS3
		winusb,       // WinUSB/libusb (left behind by ScpToolkit or Zadig)
		other,
	};

	struct device_info
	{
		std::string instance_id;
		std::string service;     // e.g. "mshidumdf", "HidUsb", "WinUSB"
		std::string inf_section; // e.g. "dshidmini.USB.Win11"
		bool has_problem = false; // Device Manager shows an error for it
		bool bluetooth = false;   // Connected through BthPS3
	};

	enum class status
	{
		ok,                 // At least one DS3 is readable
		not_connected,      // No DS3 plugged in or paired
		driver_missing,     // A DS3 is connected but has no usable driver
		wrong_dshidmini_mode, // DsHidMini is installed but not in SXS mode
		conflicting_driver, // ScpToolkit/Zadig driver in the way
		unknown,            // Connected with a driver, but still unreadable
	};

	driver_kind classify_driver(const device_info& device);

	// readable_count: DS3s the handler could open (see hid_pad_handler::get_open_device_count)
	status diagnose(const std::vector<device_info>& devices, usz readable_count);

	// Lists connected DS3s (USB and BthPS3 Bluetooth) from Windows' device tree. Empty on other systems.
	std::vector<device_info> find_ds3_devices();

	// English explanation for the log
	std::string_view describe(status s);
}
