#include "stdafx.h"
#include "pad_motion_settings_dialog.h"

#include <QComboBox>
#include <QGroupBox>
#include <QGridLayout>
#include <QSignalBlocker>
#include <thread>

LOG_CHANNEL(cfg_log, "CFG");

pad_motion_settings_dialog::pad_motion_settings_dialog(QDialog* parent, std::shared_ptr<PadHandlerBase> handler, cfg_player* cfg)
	: QDialog(parent)
	, ui(new Ui::pad_motion_settings_dialog)
	, m_handler(handler)
	, m_cfg(cfg)
{
	ui->setupUi(this);
	setModal(true);

	ensure(m_handler);
	ensure(m_cfg);

	cfg_pad& pad = m_cfg->config;

	m_preview_sliders = {{ ui->slider_x, ui->slider_y, ui->slider_z, ui->slider_g }};
	m_preview_labels = {{ ui->label_x, ui->label_y, ui->label_z, ui->label_g }};
	m_axis_names = {{ ui->combo_x, ui->combo_y, ui->combo_z, ui->combo_g }};
	m_mirrors = {{ ui->mirror_x, ui->mirror_y, ui->mirror_z, ui->mirror_g }};
	m_shifts = {{ ui->shift_x, ui->shift_y, ui->shift_z, ui->shift_g }};
	m_config_entries = {{ &pad.motion_sensor_x, &pad.motion_sensor_y, &pad.motion_sensor_z, &pad.motion_sensor_g }};

	for (usz i = 0; i < m_preview_sliders.size(); i++)
	{
		m_preview_sliders[i]->setRange(0, 1023);
		m_preview_labels[i]->setText("0");
	}

#if HAVE_LIBEVDEV
	const bool has_device_list = m_handler->m_type == pad_handler::evdev;
#else
	const bool has_device_list = false;
#endif

	if (has_device_list)
	{
		// Combobox: Motion Devices
		m_device_name = m_cfg->buddy_device.to_string();

		ui->cb_choose_device->addItem(tr("Disabled"), QVariant::fromValue(pad_device_info{}));

		const std::vector<pad_list_entry> device_list = m_handler->list_devices();
		for (const pad_list_entry& device : device_list)
		{
			if (device.is_buddy_only)
			{
				const QString device_name = QString::fromStdString(device.name);
				const QVariant user_data = QVariant::fromValue(pad_device_info{ device.name, device_name, true });

				ui->cb_choose_device->addItem(device_name, user_data);
			}
		}

		for (int i = 0; i < ui->cb_choose_device->count(); i++)
		{
			const QVariant user_data = ui->cb_choose_device->itemData(i);
			ensure(user_data.canConvert<pad_device_info>());

			if (const pad_device_info info = user_data.value<pad_device_info>(); info.name == m_device_name)
			{
				ui->cb_choose_device->setCurrentIndex(i);
				break;
			}
		}

		connect(ui->cb_choose_device, &QComboBox::currentIndexChanged, this, &pad_motion_settings_dialog::change_device);

		// Combobox: Configure Axis
		m_motion_axis_list = m_handler->get_motion_axis_list();

		for (const auto& [code, axis] : m_motion_axis_list)
		{
			const QString q_axis = QString::fromStdString(axis);

			for (usz i = 0; i < m_axis_names.size(); i++)
			{
				m_axis_names[i]->addItem(q_axis, code);

				if (m_config_entries[i]->axis.to_string() == axis)
				{
					m_axis_names[i]->setCurrentIndex(m_axis_names[i]->findData(code));
				}
			}
		}

		for (usz i = 0; i < m_axis_names.size(); i++)
		{
			const cfg_sensor* config = m_config_entries[i];

			m_mirrors[i]->setChecked(config->mirrored.get());

			m_shifts[i]->setRange(config->shift.min, config->shift.max);
			m_shifts[i]->setValue(config->shift.get());

			connect(m_mirrors[i], &QCheckBox::checkStateChanged, this, [this, i](Qt::CheckState state)
			{
				std::lock_guard lock(m_config_mutex);
				m_config_entries[i]->mirrored.set(state != Qt::Unchecked);
			});

			connect(m_shifts[i], &QSpinBox::valueChanged, this, [this, i](int value)
			{
				std::lock_guard lock(m_config_mutex);
				m_config_entries[i]->shift.set(value);
			});

			connect(m_axis_names[i], &QComboBox::currentIndexChanged, this, [this, i](int index)
			{
				std::lock_guard lock(m_config_mutex);
				if (!m_config_entries[i]->axis.from_string(m_axis_names[i]->itemText(index).toStdString()))
				{
					cfg_log.error("Failed to convert motion axis string: %s", m_axis_names[i]->itemData(index).toString());
				}
			});
		}
	}
	else
	{
		m_device_name = m_cfg->device.to_string();
		ui->gb_device->setVisible(false);
		ui->cancelButton->setVisible(false);
		for (usz i = 0; i < m_axis_names.size(); i++)
		{
			m_axis_names[i]->setVisible(false);
			m_mirrors[i]->setVisible(false);
			m_shifts[i]->setVisible(false);
		}
	}

	setup_tuning_ui();

	// Use timer to display button input
	connect(&m_timer_input, &QTimer::timeout, this, [this]()
	{
		motion_callback_data data;
		{
			std::lock_guard lock(m_input_mutex);
			data = m_motion_callback_data;
			m_motion_callback_data.has_new_data = false;
		}

		if (data.has_new_data)
		{
			// Starting with 1 because the first entry is the Disabled entry.
			for (int i = 1; i < ui->cb_choose_device->count(); i++)
			{
				const QVariant user_data = ui->cb_choose_device->itemData(i);
				ensure(user_data.canConvert<pad_device_info>());

				if (const pad_device_info info = user_data.value<pad_device_info>(); info.name == data.pad_name)
				{
					switch_buddy_pad_info(i, info, data.success);
					break;
				}
			}

			if (m_calibrating && data.success)
			{
				add_calibration_sample(data.preview_values);
			}

			// The handler reports raw values. Show what the game will receive after tuning.
			const motion::sensor_values tuned = m_preview_processor.process(data.preview_values, current_tuning());

			for (usz i = 0; i < data.preview_values.size(); i++)
			{
				m_preview_sliders[i]->setValue(tuned[i]);
				m_preview_labels[i]->setText(QString::number(tuned[i]));
				m_preview_labels[i]->setToolTip(tr("Raw sensor value: %0").arg(data.preview_values[i]));
			}
		}
	});
	m_timer_input.start(10);

	// Use thread to get button input
	m_input_thread = std::make_unique<named_thread<std::function<void()>>>("UI Pad Motion Thread", [this]()
	{
		while (thread_ctrl::state() != thread_state::aborting)
		{
			thread_ctrl::wait_for(1000);

			if (m_input_thread_state != input_thread_state::active)
			{
				if (m_input_thread_state == input_thread_state::pausing)
				{
					m_input_thread_state = input_thread_state::paused;
				}

				continue;
			}

			std::array<AnalogSensor, 4> sensors{};
			{
				std::lock_guard lock(m_config_mutex);
				for (usz i = 0; i < sensors.size(); i++)
				{
					AnalogSensor& sensor = sensors[i];
					const cfg_sensor* config = m_config_entries[i];
					const std::string cfgname = config->axis.to_string();
					for (const auto& [code, name] : m_motion_axis_list)
					{
						if (cfgname == name)
						{
							sensor.m_keyCode = code;
							sensor.m_mirrored = config->mirrored.get();
							sensor.m_shift = config->shift.get();
							break;
						}
					}
				}
			}

			m_handler->get_motion_sensors(m_device_name,
				[this](std::string pad_name, motion_preview_values preview_values)
				{
					std::lock_guard lock(m_input_mutex);
					m_motion_callback_data.pad_name = std::move(pad_name);
					m_motion_callback_data.preview_values = std::move(preview_values);
					m_motion_callback_data.has_new_data = true;
					m_motion_callback_data.success = true;
				},
				[this](std::string pad_name, motion_preview_values preview_values)
				{
					std::lock_guard lock(m_input_mutex);
					m_motion_callback_data.pad_name = std::move(pad_name);
					m_motion_callback_data.preview_values = std::move(preview_values);
					m_motion_callback_data.has_new_data = true;
					m_motion_callback_data.success = false;
				},
				m_motion_callback_data.preview_values, sensors);
		}
	});
	start_input_thread();
}

pad_motion_settings_dialog::~pad_motion_settings_dialog()
{
	// Join thread
	m_input_thread_state = input_thread_state::pausing;
	m_input_thread.reset();
}

void pad_motion_settings_dialog::change_device(int index)
{
	if (index < 0)
		return;

	const QVariant user_data = ui->cb_choose_device->itemData(index);
	ensure(user_data.canConvert<pad_device_info>());

	const pad_device_info info = user_data.value<pad_device_info>();

	if (!m_cfg->buddy_device.from_string(info.name))
	{
		cfg_log.error("Failed to convert motion device string: %s", info.name);
	}

	m_device_name = m_cfg->buddy_device.to_string();
}

void pad_motion_settings_dialog::switch_buddy_pad_info(int index, pad_device_info info, bool is_connected)
{
	if (index >= 0 && info.is_connected != is_connected)
	{
		info.is_connected = is_connected;

		ui->cb_choose_device->setItemData(index, QVariant::fromValue(info));
		ui->cb_choose_device->setItemText(index, is_connected ? QString::fromStdString(info.name) : (QString::fromStdString(info.name) + Disconnected_suffix));
	}
}

void pad_motion_settings_dialog::start_input_thread()
{
	m_input_thread_state = input_thread_state::active;
}

void pad_motion_settings_dialog::pause_input_thread()
{
	if (m_input_thread)
	{
		m_input_thread_state = input_thread_state::pausing;

		while (m_input_thread_state != input_thread_state::paused)
		{
			std::this_thread::sleep_for(1ms);
		}
	}
}

namespace
{
	struct motion_preset
	{
		const char* name;
		std::array<u32, 4> sensitivity;
		u32 gyro_deadzone;
		u32 smoothing;
	};

	// Index 0 is "Custom" and never applied. Presets keep the calibration offsets.
	// The Folklore values are starting points; tune them while playing.
	const std::array<motion_preset, 4> motion_presets
	{{
		{ QT_TRANSLATE_NOOP("pad_motion_settings_dialog", "Custom"), {}, 0, 0 },
		{ QT_TRANSLATE_NOOP("pad_motion_settings_dialog", "Default (no tuning)"), { 100, 100, 100, 100 }, 0, 0 },
		// The DS3 gyro drifts noticeably at rest; its accelerometer is clean enough for quick yanks.
		{ QT_TRANSLATE_NOOP("pad_motion_settings_dialog", "Folklore - DualShock 3"), { 100, 100, 100, 100 }, 4, 0 },
		// DS4/DualSense values are converted from a different IMU. A little smoothing hides its jitter
		// without delaying the upward yank used to capture Folks.
		{ QT_TRANSLATE_NOOP("pad_motion_settings_dialog", "Folklore - DualShock 4 / DualSense"), { 100, 100, 100, 100 }, 2, 10 },
	}};

	constexpr qint64 calibration_duration_ms = 1500;
	constexpr u32 calibration_min_samples = 20;
	constexpr s32 calibration_max_offset = 60; // About half a G. Anything larger means the controller wasn't flat.
}

void pad_motion_settings_dialog::setup_tuning_ui()
{
	cfg_pad& pad = m_cfg->config;

	m_sensitivity_cfg = {{ &pad.motion_sensitivity_x, &pad.motion_sensitivity_y, &pad.motion_sensitivity_z, &pad.motion_sensitivity_g }};
	m_offset_cfg = {{ &pad.motion_offset_x, &pad.motion_offset_y, &pad.motion_offset_z, &pad.motion_offset_g }};

	// Per-axis controls, added to the existing axis rows
	for (usz i = 0; i < m_preview_sliders.size(); i++)
	{
		QLayout* row = m_preview_sliders[i]->parentWidget()->layout();
		ensure(row);

		QSpinBox* sensitivity = new QSpinBox(this);
		sensitivity->setRange(static_cast<int>(m_sensitivity_cfg[i]->min), static_cast<int>(m_sensitivity_cfg[i]->max));
		sensitivity->setSuffix(tr(" %"));
		sensitivity->setValue(static_cast<int>(m_sensitivity_cfg[i]->get()));
		sensitivity->setToolTip(tr("Sensitivity: how strongly movement on this axis reaches the game. 100% leaves it unchanged."));

		QSpinBox* offset = new QSpinBox(this);
		offset->setRange(static_cast<int>(m_offset_cfg[i]->min), static_cast<int>(m_offset_cfg[i]->max));
		offset->setPrefix(tr("Offset "));
		offset->setValue(m_offset_cfg[i]->get());
		offset->setToolTip(tr("Calibration offset, added to the raw sensor value. Use \"Calibrate\" to set it automatically."));

		row->addWidget(sensitivity);
		row->addWidget(offset);

		m_sensitivities[i] = sensitivity;
		m_offsets[i] = offset;

		connect(sensitivity, &QSpinBox::valueChanged, this, [this, i](int value)
		{
			std::lock_guard lock(m_config_mutex);
			m_sensitivity_cfg[i]->set(static_cast<u32>(value));
			update_preset_selection();
		});

		connect(offset, &QSpinBox::valueChanged, this, [this, i](int value)
		{
			std::lock_guard lock(m_config_mutex);
			m_offset_cfg[i]->set(value);
		});
	}

	// Shared controls
	QGroupBox* group = new QGroupBox(tr("Motion Tuning"), this);
	QGridLayout* grid = new QGridLayout(group);

	m_presets = new QComboBox(group);
	for (const motion_preset& preset : motion_presets)
	{
		m_presets->addItem(tr(preset.name));
	}
	m_presets->setToolTip(tr("Ready-made settings. They change sensitivity, gyro deadzone and smoothing, and keep your calibration."));

	m_gyro_deadzone = new QSpinBox(group);
	m_gyro_deadzone->setRange(0, static_cast<int>(pad.motion_gyro_deadzone.max));
	m_gyro_deadzone->setValue(static_cast<int>(pad.motion_gyro_deadzone.get()));
	m_gyro_deadzone->setToolTip(tr("Ignores small gyro values so the game doesn't see turning while the controller rests."));

	m_smoothing = new QSpinBox(group);
	m_smoothing->setRange(0, static_cast<int>(pad.motion_smoothing.max));
	m_smoothing->setSuffix(tr(" %"));
	m_smoothing->setValue(static_cast<int>(pad.motion_smoothing.get()));
	m_smoothing->setToolTip(tr("Smooths out jitter. High values delay quick flicks and yanks, so keep it low for Folklore."));

	m_calibrate_button = new QPushButton(tr("Calibrate (lay controller flat)"), group);
	m_calibrate_button->setToolTip(tr("Put the controller on a flat surface, keep it still and click. Takes about two seconds."));

	QPushButton* reset_button = new QPushButton(tr("Reset Tuning"), group);
	reset_button->setToolTip(tr("Removes calibration and sets all tuning back to defaults."));

	m_calibration_status = new QLabel(group);
	m_calibration_status->setWordWrap(true);

	grid->addWidget(new QLabel(tr("Preset:"), group), 0, 0);
	grid->addWidget(m_presets, 0, 1, 1, 3);
	grid->addWidget(new QLabel(tr("Gyro deadzone:"), group), 1, 0);
	grid->addWidget(m_gyro_deadzone, 1, 1);
	grid->addWidget(new QLabel(tr("Smoothing:"), group), 1, 2);
	grid->addWidget(m_smoothing, 1, 3);
	grid->addWidget(m_calibrate_button, 2, 0, 1, 2);
	grid->addWidget(reset_button, 2, 2, 1, 2);
	grid->addWidget(m_calibration_status, 3, 0, 1, 4);

	// Above the spacer and the OK/Cancel row
	ui->verticalLayout_main->insertWidget(ui->verticalLayout_main->count() - 2, group);

	connect(m_gyro_deadzone, &QSpinBox::valueChanged, this, [this](int value)
	{
		std::lock_guard lock(m_config_mutex);
		m_cfg->config.motion_gyro_deadzone.set(static_cast<u32>(value));
		update_preset_selection();
	});

	connect(m_smoothing, &QSpinBox::valueChanged, this, [this](int value)
	{
		std::lock_guard lock(m_config_mutex);
		m_cfg->config.motion_smoothing.set(static_cast<u32>(value));
		m_preview_processor.reset();
		update_preset_selection();
	});

	connect(m_presets, &QComboBox::activated, this, &pad_motion_settings_dialog::apply_preset);
	connect(m_calibrate_button, &QPushButton::clicked, this, &pad_motion_settings_dialog::start_calibration);

	connect(reset_button, &QPushButton::clicked, this, [this]()
	{
		for (QSpinBox* offset : m_offsets)
		{
			offset->setValue(0);
		}
		apply_preset(1); // Default
		m_calibration_status->setText(tr("Tuning reset."));
	});

	update_preset_selection();
}

motion::settings pad_motion_settings_dialog::current_tuning() const
{
	const cfg_pad& pad = m_cfg->config;

	motion::settings settings{};
	for (usz i = 0; i < settings.offset.size(); i++)
	{
		settings.offset[i] = m_offset_cfg[i]->get();
		settings.sensitivity[i] = static_cast<u32>(m_sensitivity_cfg[i]->get());
	}
	settings.gyro_deadzone = static_cast<u32>(pad.motion_gyro_deadzone.get());
	settings.smoothing = static_cast<u32>(pad.motion_smoothing.get());
	return settings;
}

void pad_motion_settings_dialog::apply_preset(int index)
{
	if (index <= 0 || index >= static_cast<int>(motion_presets.size()))
	{
		return; // "Custom" keeps the current values
	}

	const motion_preset& preset = motion_presets[index];

	for (usz i = 0; i < m_sensitivities.size(); i++)
	{
		m_sensitivities[i]->setValue(static_cast<int>(preset.sensitivity[i]));
	}
	m_gyro_deadzone->setValue(static_cast<int>(preset.gyro_deadzone));
	m_smoothing->setValue(static_cast<int>(preset.smoothing));

	update_preset_selection();
}

void pad_motion_settings_dialog::update_preset_selection()
{
	if (!m_presets || !m_gyro_deadzone || !m_smoothing)
	{
		return; // Still building the UI
	}

	int match = 0;

	for (usz p = 1; p < motion_presets.size(); p++)
	{
		const motion_preset& preset = motion_presets[p];
		bool equal = preset.gyro_deadzone == static_cast<u32>(m_gyro_deadzone->value()) &&
			preset.smoothing == static_cast<u32>(m_smoothing->value());

		for (usz i = 0; equal && i < m_sensitivities.size(); i++)
		{
			equal = preset.sensitivity[i] == static_cast<u32>(m_sensitivities[i]->value());
		}

		if (equal)
		{
			match = static_cast<int>(p);
			break;
		}
	}

	const QSignalBlocker blocker(m_presets);
	m_presets->setCurrentIndex(match);
}

void pad_motion_settings_dialog::start_calibration()
{
	m_calibrating = true;
	m_calibration_samples = 0;
	m_calibration_sums = {};
	m_calibration_timer.start();

	m_calibrate_button->setEnabled(false);
	m_calibration_status->setText(tr("Calibrating... keep the controller flat and still."));
}

void pad_motion_settings_dialog::add_calibration_sample(const std::array<u16, 4>& raw)
{
	for (usz i = 0; i < raw.size(); i++)
	{
		m_calibration_sums[i] += raw[i];
	}
	m_calibration_samples++;

	if (m_calibration_timer.elapsed() < calibration_duration_ms)
	{
		return;
	}

	m_calibrating = false;
	m_calibrate_button->setEnabled(true);

	if (m_calibration_samples < calibration_min_samples)
	{
		m_calibration_status->setText(tr("Calibration failed: the controller sent too little motion data. Check that it is connected and try again."));
		return;
	}

	std::array<f32, 4> averaged{};
	for (usz i = 0; i < averaged.size(); i++)
	{
		averaged[i] = static_cast<f32>(m_calibration_sums[i] / m_calibration_samples);
	}

	const std::array<s32, 4> offsets = motion::compute_flat_calibration(averaged);

	for (const s32 offset : offsets)
	{
		if (std::abs(offset) > calibration_max_offset)
		{
			m_calibration_status->setText(tr("Calibration failed: the readings are far from a flat controller. Lay it flat with the buttons facing up and try again."));
			return;
		}
	}

	for (usz i = 0; i < offsets.size(); i++)
	{
		m_offsets[i]->setValue(offsets[i]);
	}

	m_preview_processor.reset();
	m_calibration_status->setText(tr("Calibrated from %0 samples. Offsets: X %1, Y %2, Z %3, G %4.")
		.arg(m_calibration_samples).arg(offsets[0]).arg(offsets[1]).arg(offsets[2]).arg(offsets[3]));
}
