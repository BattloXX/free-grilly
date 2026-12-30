#include <Arduino.h>
#include <Power.h>
#include <Wire.h>
#include <Preferences.h>
#include <sys/time.h>
#include <driver/rtc_io.h>
#include "OffDrain.h"

#include "Config.h"
#include "Display.h"
#include "Grill.h"

// Initializes class variables
bat::bat() : _deviceAddress(BAT_I2C) {}

bool bat::init(void) {
    uint16_t deviceID = 0;
    Wire.begin();
    deviceID = deviceType();
    if (deviceID == BAT_DEVICE_ID)
		return true; 
	
	return false; 
}

uint16_t bat::deviceType(void) {
	return readControlWord(BAT_CONTROL_DEVICE_TYPE);
}

float bat::voltage(void) {
    float volts = 0;
    volts = (readWord(BAT_VOLTAGE) * 0.001);
	return volts;
}

float bat::current(current_measure type) {
	int16_t currentmA = 0;
    float current = 0;
	switch (type)
	{
	case AVG:
        currentmA = (int16_t) readWord(BAT_CURRENT_AVG);
		break;
	case STBY:
        currentmA = (int16_t) readWord(BAT_CURRENT_STBY);
		break;
	case MAX:
        currentmA = (int16_t) readWord(BAT_CURRENT_MAX);
		break;
	}
	current = (currentmA * 0.001);
	return current;
}

float bat::power(void) {
    float watt = 0;
	watt = ((int16_t) readWord(BAT_POWER) * 0.001);
    return watt;
}

uint16_t bat::soc(soc_measure type) {
	uint16_t soc = 0;
	switch (type)
	{
	case FILTERED:
		soc = readWord(BAT_SOC_FILTERED);
		break;
	case UNFILTERED:
		soc = readWord(BAT_SOC_UNFILTERED);
		break;
	}
	return soc;
}

float bat::temp(temp_unit type) {
	uint16_t temp = 0;
    temp = readWord(BAT_TEMP);
	switch (type)
	{
	case C:
		return ((temp * 0.1) - 273.15); 
		break;
	case F:
        return (1.8 * (temp * 0.1) - 459.67); 
		break;
	}
	return false;
}

bool bat::chargeFlag(void) {
	uint16_t flagState = flags();
	bool is_discharging = flagState & BAT_FLAG_DSG;
	return !is_discharging;
}

bool bat::remaining_capacity(uint16_t& mah) {
	return readWord(BAT_REMAINING_CAPACITY, mah);
}

// Keeps the last good percentage/voltage when the fuel gauge doesn't answer or answers nonsense.
// Remaining capacity is invalidated on failure so a deliberate off cannot snapshot a stale reading.
bool bat::read_battery(void) {
	if (grill::shutting_down.load()) {return false;}

	uint16_t percentage = 0;
	uint16_t flagState  = 0;

	if (!readWord(BAT_SOC_FILTERED, percentage) || !readWord(BAT_FLAGS, flagState) || percentage > 100) {
		grill::battery_remaining_mah.store(-1);
		_readFailures++;
		if (_readFailures == 1 || _readFailures % 60 == 0) {
			Serial.printf("Battery: read failed (%u in a row), keeping %d%%\n", _readFailures, grill::battery_percentage);
		}
		return false;
	}

	_readFailures = 0;
	grill::battery_percentage  = percentage;
	grill::battery_charging 	= !(flagState & BAT_FLAG_DSG);

	// Best-effort: a failed voltage read must not block the percentage/flags update above, so it
	// gets its own check instead of joining the condition that returns false.
	uint16_t millivolts = 0;
	if (readWord(BAT_VOLTAGE, millivolts)) {
		grill::battery_millivolts = millivolts;
	}

	uint16_t mah = 0;
	grill::battery_remaining_mah.store(remaining_capacity(mah) ? mah : -1);

	return true;
}


// ----------------------------------------------------------------------------------------------- //

uint16_t bat::flags(void) {
	return readWord(BAT_FLAGS);
}

uint16_t bat::readWord(uint16_t subAddress) {
	uint16_t value = 0;
	readWord(subAddress, value);
	return value;
}

bool bat::readWord(uint16_t subAddress, uint16_t& value) {
	uint8_t data[2] = {0, 0};
	if (!i2cReadBytes(subAddress, data, 2)) {
		return false;
	}
	value = ((uint16_t) data[1] << 8) | data[0];
	return true;
}

uint16_t bat::readControlWord(uint16_t function) {
	uint8_t subCommandMSB = (function >> 8);
	uint8_t subCommandLSB = (function & 0x00FF);
	uint8_t command[2] = {subCommandLSB, subCommandMSB};
	uint8_t data[2] = {0, 0};
	
	i2cWriteBytes((uint8_t) 0, command, 2);
	
	if (i2cReadBytes((uint8_t) 0, data, 2))
		return ((uint16_t)data[1] << 8) | data[0];
	
	return false;
}

// Returns false when the battery ic doesn't acknowledge or sends fewer bytes than asked. It used to
// return a constant, so a failed read filled dest with 0xFF (Wire.read() returns -1) unnoticed.
bool bat::i2cReadBytes(uint8_t subAddress, uint8_t * dest, uint8_t count) {
	Wire.beginTransmission(_deviceAddress);
	Wire.write(subAddress);
	if (Wire.endTransmission(true) != 0) {
		return false;
	}

	if (Wire.requestFrom(_deviceAddress, count) != count) {
		return false;
	}

	for (int i=0; i<count; i++) {
		dest[i] = Wire.read();
	}

	return true;
}

uint16_t bat::i2cWriteBytes(uint8_t subAddress, uint8_t * src, uint8_t count) {
	Wire.beginTransmission(_deviceAddress);
	Wire.write(subAddress);
	for (int i=0; i<count; i++) {
		Wire.write(src[i]);
	}	
	Wire.endTransmission(true);
	
	return true;	
}

// ----------------------------------------------------------------------------------------------- //

pwr::pwr() {};

bool pwr::init(void) {
	//!pinMode(gpio::power_screen_backlight, OUTPUT);
	ledcSetup(gpio::pwm_screen_channel, gpio::pwm_screen_frequency, gpio::pwm_screen_resolution);
	ledcAttachPin(gpio::power_screen_backlight, gpio::pwm_screen_channel);
	// Dark after a crash, see start_dark in Display.cpp
	setScreenBrightness(grill::restarted_after_crash && config::backlight_timeout_minutes > 0 ? 0 : config::backlight_brightness);
	pinMode(gpio::power_adc_circuit, OUTPUT);
	pinMode(gpio::power_probes, OUTPUT);
	return true; 
}

bool pwr::setPowerRail(status_type type, int GPIO) {
	switch (type)
	{
	case ENABLE:
		/*if(GPIO = gpio::power_screen_backlight) { digitalWrite(GPIO, HIGH);  }
		else { }*/
		digitalWrite(GPIO, LOW);
		break;
	case DISABLE:
		/*if(GPIO = gpio::power_screen_backlight) { digitalWrite(GPIO, LOW);  }
		else { }*/
		digitalWrite(GPIO, HIGH); 
		break;
	}
	return false;
}

bool pwr::setScreenBrightness(int brightness) {

	// Convert brightness from 0-5 to 0-255 with a min/max setting
	if (brightness == 0) {
		ledcWrite(gpio::pwm_screen_channel, 0);
		return true;
	}

	brightness = (brightness * 50) + 5;

	if(brightness < 25){
		brightness = 25;
	} else if (brightness > 255){
		brightness = 255;
	}

	ledcWrite(gpio::pwm_screen_channel , brightness);
	return true;
}

namespace {
    constexpr uint32_t OFF_DRAIN_MAGIC = 0x4F444E31;

    void save_off_drain() {
        config::settings_storage.putInt("od_ua", grill::off_drain_ua);
        config::settings_storage.putUInt("od_s", grill::off_seconds);
        config::settings_storage.putInt("od_mah", grill::off_capacity_drop_mah);
        config::settings_storage.putUInt("od_wk", grill::off_wakes_ignored);
    }
}

void pwr::record_off_drain() {
    grill::off_drain_magic = 0;
    const int mah = grill::battery_remaining_mah.load();
    timeval now;
    if (mah < 0 || gettimeofday(&now, nullptr) != 0) {
        return;
    }
    grill::capacity_off_mah = static_cast<uint16_t>(mah);
    grill::time_off = now.tv_sec;
    grill::sleep_wakes_ignored_at_off = grill::sleep_wakes_ignored;
    grill::off_drain_magic = OFF_DRAIN_MAGIC;
}

// Called only by the battery task after a successful read, once the charging state is settled, on an accepted deep-sleep wake.
void pwr::evaluate_off_drain() {
    if (grill::off_drain_magic != OFF_DRAIN_MAGIC) {
        // Nothing was recorded at switch-off: don't keep showing the result of an earlier off period
        grill::off_drain_ua = -1;
        grill::off_seconds = 0;
        grill::off_capacity_drop_mah = 0;
        grill::off_wakes_ignored = 0;
        save_off_drain();
        return;
    }
    timeval now{};
    const bool time_ok = gettimeofday(&now, nullptr) == 0;
    const auto result = OffDrain::compute(grill::capacity_off_mah,
        static_cast<uint16_t>(grill::battery_remaining_mah.load()),
        time_ok ? int64_t(now.tv_sec) - grill::time_off : -1, grill::battery_charging);
    grill::off_drain_magic = 0;
    // Switching off and on again briefly must not wipe the last good measurement
    if (!result.valid && result.off_seconds < 3600 && grill::off_drain_ua >= 0) {
        return;
    }
    grill::off_drain_ua = result.valid ? result.drain_ua : -1;
    grill::off_seconds = result.off_seconds;
    grill::off_capacity_drop_mah = result.capacity_drop_mah;
    grill::off_wakes_ignored = grill::sleep_wakes_ignored - grill::sleep_wakes_ignored_at_off;
    save_off_drain();
}

bool pwr::shutdown(void) {
	grill::shutting_down.store(true);

	// EXT0 is level-triggered. Do not arm it until the button is released or it wakes immediately.
	unsigned long wait_started = millis();
	while (digitalRead(gpio::power_button) == LOW && millis() - wait_started < 5000) {
		delay(10);
	}

	// This also works when the boot gate shuts down before task_screen has called display.init().
	display.sleep();

	// Let a battery read already in progress finish before releasing I2C to its external pull-ups.
	delay(30);
	Wire.end();
	pinMode(gpio::battery_i2c_sda, INPUT);
	pinMode(gpio::battery_i2c_scl, INPUT);

	Serial.flush();
	Serial.end();
	pinMode(1, INPUT);
	pinMode(3, INPUT);

	digitalWrite(gpio::lcd_cs, HIGH);
	digitalWrite(gpio::lcd_rst, HIGH);
	digitalWrite(gpio::lcd_dc, LOW);
	digitalWrite(gpio::lcd_sck, LOW);
	digitalWrite(gpio::lcd_mosi, LOW);
	for (int pin : {gpio::lcd_cs, gpio::lcd_rst, gpio::lcd_dc, gpio::lcd_sck, gpio::lcd_mosi}) {
		pinMode(pin, OUTPUT);
		gpio_hold_en((gpio_num_t)pin);
	}

	// The backlight pwm stops in deep sleep and the pin floats, which can leave the backlight on.
	// Drive it low instead and hold it, and the power rails, at their off level while asleep.
	ledcWrite(gpio::pwm_screen_channel, 0);
	ledcDetachPin(gpio::power_screen_backlight);
	pinMode(gpio::power_screen_backlight, OUTPUT);
	digitalWrite(gpio::power_screen_backlight, LOW);

	pinMode(gpio::power_probes, OUTPUT);
	pinMode(gpio::power_adc_circuit, OUTPUT);
	setPowerRail(DISABLE,gpio::power_probes);
	setPowerRail(DISABLE,gpio::power_adc_circuit);

	ledcDetachPin(gpio::buzzer);
	pinMode(gpio::buzzer, OUTPUT);
	digitalWrite(gpio::buzzer, LOW);

	gpio_hold_en((gpio_num_t)gpio::power_screen_backlight);
	gpio_hold_en((gpio_num_t)gpio::power_probes);
	gpio_hold_en((gpio_num_t)gpio::power_adc_circuit);
	gpio_hold_en((gpio_num_t)gpio::buzzer);
	// Unlike before #18, pads now have deliberate idle levels before the global deep-sleep hold:
	// LCD inputs are stable and I2C/UART pads are inputs, rather than freezing active levels.
	gpio_deep_sleep_hold_en();

	for (int pin : {gpio::hspi_probes_miso, gpio::hspi_probes_sclk, gpio::hspi_probes_cs,
		gpio::mux_selector_b, gpio::mux_selector_c, gpio::mux_selector_a}) {
		rtc_gpio_isolate((gpio_num_t)pin);
	}

	esp_sleep_enable_ext0_wakeup(GPIO_NUM_35,0);

	esp_deep_sleep_start();
	return true;
}

bool pwr::startup(void) {
	release_holds();

	init();
	setPowerRail(ENABLE,gpio::power_adc_circuit);
	setPowerRail(ENABLE,gpio::power_probes);
	return true;
}

bool pwr::release_holds(void) {
	gpio_deep_sleep_hold_dis();
	for (int pin : {gpio::lcd_cs, gpio::lcd_rst, gpio::lcd_dc, gpio::lcd_sck, gpio::lcd_mosi}) {
		gpio_hold_dis((gpio_num_t)pin);
	}
	for (int pin : {gpio::hspi_probes_miso, gpio::hspi_probes_sclk, gpio::hspi_probes_cs,
		gpio::mux_selector_b, gpio::mux_selector_c, gpio::mux_selector_a}) {
		rtc_gpio_hold_dis((gpio_num_t)pin);
		rtc_gpio_deinit((gpio_num_t)pin);
	}
	gpio_hold_dis((gpio_num_t)gpio::power_screen_backlight);
	gpio_hold_dis((gpio_num_t)gpio::power_probes);
	gpio_hold_dis((gpio_num_t)gpio::power_adc_circuit);
	gpio_hold_dis((gpio_num_t)gpio::buzzer);
	return true;
}

bat battery;
pwr power;
