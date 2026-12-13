#include "stdafx.h"
#include "ds3_driver_check.h"

#include <algorithm>
#include <cctype>

#ifdef _WIN32
#include <Windows.h>
#include <initguid.h>
#include <devpkey.h>
#include <SetupAPI.h>
#ifdef _MSC_VER
#pragma comment(lib, "setupapi.lib")
#endif
#endif

namespace ds3_driver_check
{
	namespace
	{
		std::string to_lower(std::string_view s)
		{
			std::string out(s);
			std::transform(out.begin(), out.end(), out.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
			return out;
		}

		bool contains(std::string_view haystack, std::string_view needle)
		{
			return to_lower(haystack).find(to_lower(needle)) != std::string::npos;
		}
	}

	driver_kind classify_driver(const device_info& device)
	{
		// DsHidMini is a user-mode driver behind the generic "mshidumdf" service, so its INF section identifies it
		if (contains(device.inf_section, "dshidmini"))
		{
			return driver_kind::dshidmini;
		}

		const std::string service = to_lower(device.service);

		if (service.empty())
		{
			return driver_kind::none;
		}

		if (service == "sixaxis")
		{
			return driver_kind::sony_sixaxis;
		}

		if (service == "hidusb")
		{
			return driver_kind::generic_hid;
		}

		if (service == "winusb" || service.starts_with("libusb"))
		{
			return driver_kind::winusb;
		}

		return driver_kind::other;
	}

	status diagnose(const std::vector<device_info>& devices, usz readable_count)
	{
		if (readable_count > 0)
		{
			return status::ok;
		}

		if (devices.empty())
		{
			return status::not_connected;
		}

		// Report the most actionable problem first
		bool has_wrong_mode = false;
		bool has_missing = false;
		bool has_unknown = false;

		for (const device_info& device : devices)
		{
			switch (classify_driver(device))
			{
			case driver_kind::winusb:
				return status::conflicting_driver; // Must be removed before DsHidMini can take over
			case driver_kind::dshidmini:
				if (device.has_problem) has_missing = true; // Installed but failing: reinstall
				else has_wrong_mode = true;
				break;
			case driver_kind::none:
			case driver_kind::generic_hid:
				has_missing = true;
				break;
			case driver_kind::sony_sixaxis:
			case driver_kind::other:
				if (device.has_problem) has_missing = true;
				else has_unknown = true;
				break;
			}
		}

		if (has_wrong_mode) return status::wrong_dshidmini_mode;
		if (has_missing) return status::driver_missing;
		if (has_unknown) return status::unknown;
		return status::driver_missing;
	}

	std::string_view describe(status s)
	{
		switch (s)
		{
		case status::ok: return "DualShock 3 found and readable.";
		case status::not_connected: return "No DualShock 3 is connected. Plug it in with a USB cable, or pair it through BthPS3.";
		case status::driver_missing: return "A DualShock 3 is connected, but DsHidMini is not installed (or not working). Install DsHidMini and set its HID Device Mode to SXS.";
		case status::wrong_dshidmini_mode: return "DsHidMini is installed, but the DualShock 3 is not in SXS mode. Open DsHidMini's control app (DSHMC), set HID Device Mode to SXS, and reconnect the controller.";
		case status::conflicting_driver: return "The DualShock 3 uses a WinUSB/libusb driver (left behind by ScpToolkit or Zadig). Uninstall that driver in Device Manager, then install DsHidMini in SXS mode.";
		case status::unknown: return "A DualShock 3 is connected with a driver RPCS3 can't read. Install DsHidMini and set its HID Device Mode to SXS.";
		}

		return "";
	}

#ifdef _WIN32
	namespace
	{
		std::string narrow(const std::wstring& ws)
		{
			if (ws.empty()) return {};
			const int size = WideCharToMultiByte(CP_UTF8, 0, ws.c_str(), static_cast<int>(ws.size()), nullptr, 0, nullptr, nullptr);
			std::string out(size, '\0');
			WideCharToMultiByte(CP_UTF8, 0, ws.c_str(), static_cast<int>(ws.size()), out.data(), size, nullptr, nullptr);
			return out;
		}

		// Reads a string (or the strings of a multi-string) registry property, joined by '|'
		std::wstring get_registry_property(HDEVINFO set, SP_DEVINFO_DATA& data, DWORD property)
		{
			DWORD type = 0;
			DWORD size = 0;
			SetupDiGetDeviceRegistryPropertyW(set, &data, property, &type, nullptr, 0, &size);
			if (size == 0 || (type != REG_SZ && type != REG_MULTI_SZ)) return {};

			std::wstring buf(size / sizeof(wchar_t) + 1, L'\0');
			if (!SetupDiGetDeviceRegistryPropertyW(set, &data, property, &type, reinterpret_cast<PBYTE>(buf.data()), size, nullptr)) return {};

			std::wstring out;
			for (const wchar_t* p = buf.c_str(); *p; p += wcslen(p) + 1)
			{
				if (!out.empty()) out += L'|';
				out += p;
			}
			return out;
		}

		std::wstring get_string_property(HDEVINFO set, SP_DEVINFO_DATA& data, const DEVPROPKEY& key)
		{
			DEVPROPTYPE type = 0;
			DWORD size = 0;
			SetupDiGetDevicePropertyW(set, &data, &key, &type, nullptr, 0, &size, 0);
			if (size == 0 || type != DEVPROP_TYPE_STRING) return {};

			std::wstring buf(size / sizeof(wchar_t) + 1, L'\0');
			if (!SetupDiGetDevicePropertyW(set, &data, &key, &type, reinterpret_cast<PBYTE>(buf.data()), size, nullptr, 0)) return {};
			buf.resize(wcslen(buf.c_str()));
			return buf;
		}

		bool has_problem_code(HDEVINFO set, SP_DEVINFO_DATA& data)
		{
			DEVPROPTYPE type = 0;
			UINT32 code = 0;
			if (SetupDiGetDevicePropertyW(set, &data, &DEVPKEY_Device_ProblemCode, &type, reinterpret_cast<PBYTE>(&code), sizeof(code), nullptr, 0) && type == DEVPROP_TYPE_UINT32)
			{
				return code != 0;
			}
			return false;
		}
	}

	std::vector<device_info> find_ds3_devices()
	{
		std::vector<device_info> devices;

		const HDEVINFO set = SetupDiGetClassDevsW(nullptr, nullptr, nullptr, DIGCF_ALLCLASSES | DIGCF_PRESENT);
		if (set == INVALID_HANDLE_VALUE)
		{
			return devices;
		}

		SP_DEVINFO_DATA data{};
		data.cbSize = sizeof(data);

		for (DWORD i = 0; SetupDiEnumDeviceInfo(set, i, &data); i++)
		{
			const std::string hardware_ids = narrow(get_registry_property(set, data, SPDRP_HARDWAREID));

			// The DS3 itself, over USB or through BthPS3. Its HID children are skipped: they don't exist without a driver.
			const bool usb = contains(hardware_ids, "USB\\VID_054C&PID_0268");
			const bool bluetooth = contains(hardware_ids, "BTHPS3BUS\\") && contains(hardware_ids, "VID_054C&PID_0268");

			if (!usb && !bluetooth)
			{
				continue;
			}

			device_info info{};
			info.instance_id = narrow(get_string_property(set, data, DEVPKEY_Device_InstanceId));
			info.service = narrow(get_registry_property(set, data, SPDRP_SERVICE));
			info.inf_section = narrow(get_string_property(set, data, DEVPKEY_Device_DriverInfSection));
			info.has_problem = has_problem_code(set, data);
			info.bluetooth = bluetooth;
			devices.push_back(std::move(info));
		}

		SetupDiDestroyDeviceInfoList(set);
		return devices;
	}
#else
	std::vector<device_info> find_ds3_devices()
	{
		return {};
	}
#endif
}
