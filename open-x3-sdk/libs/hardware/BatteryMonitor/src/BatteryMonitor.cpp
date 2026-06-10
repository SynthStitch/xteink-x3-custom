#include "BatteryMonitor.h"
#include <esp_idf_version.h>
#include <Arduino.h>
#if ESP_IDF_VERSION_MAJOR < 5
#include <esp_adc_cal.h>
#endif

BatteryMonitor::BatteryMonitor(uint8_t adcPin, float dividerMultiplier)
  : _adcPin(adcPin), _dividerMultiplier(dividerMultiplier)
{
    // Initialize the ADC pin for battery voltage reading
    pinMode(_adcPin, INPUT);
    analogSetAttenuation(ADC_11db);
}

uint16_t BatteryMonitor::readPercentage() const
{
    return percentageFromMillivolts(readMillivolts());
}

uint16_t BatteryMonitor::readMillivolts() const
{
    // 多次采样取平均值，减少噪声影响
    const int numSamples = 10;
    uint32_t sumMv = 0;
    uint16_t minMv = 0xFFFF;
    uint16_t maxMv = 0;
    
    for (int i = 0; i < numSamples; i++) {
#if ESP_IDF_VERSION_MAJOR < 5
        // ESP-IDF 4.x doesn't have analogReadMilliVolts, so we need to do the calibration manually
        const uint16_t raw = analogRead(_adcPin);
        esp_adc_cal_characteristics_t adc_chars;
        esp_adc_cal_characterize(ADC_UNIT_1, ADC_ATTEN_DB_12, ADC_WIDTH_BIT_12, 1100, &adc_chars);
        const uint16_t mv = esp_adc_cal_raw_to_voltage(raw, &adc_chars);
#else
        // ESP-IDF 5.x: 使用 analogReadMilliVolts
        const uint16_t mv = analogReadMilliVolts(_adcPin);
#endif
        sumMv += mv;
        if (mv < minMv) minMv = mv;
        if (mv > maxMv) maxMv = mv;
        delay(5); // 增加延迟让ADC充分稳定
    }
    
    const uint16_t avgMv = sumMv / numSamples;
    const uint16_t batteryMv = static_cast<uint16_t>(avgMv * _dividerMultiplier);
    
    return batteryMv;
}

double BatteryMonitor::readVolts() const
{
    return static_cast<double>(readMillivolts()) / 1000.0;
}

uint16_t BatteryMonitor::percentageFromMillivolts(uint16_t millivolts)
{
    double volts = millivolts / 1000.0;
    
    // 锂电池电压-百分比映射表（优化版：高电量区域更平缓）
    // 4.20V = 100%, 4.18V = 99%, 4.15V = 95%, 4.10V = 80%, 4.00V = 50%, 3.90V = 30%, 3.80V = 15%, 3.70V = 5%, 3.50V = 0%
    if (volts >= 4.20) {
        return 100;
    } else if (volts >= 4.18) {
        // 4.18V-4.20V: 99%-100%
        return static_cast<uint16_t>(99.0 + (volts - 4.18) / 0.02 * 1.0);
    } else if (volts >= 4.15) {
        // 4.15V-4.18V: 95%-99%
        return static_cast<uint16_t>(95.0 + (volts - 4.15) / 0.03 * 4.0);
    } else if (volts >= 4.10) {
        // 4.10V-4.15V: 80%-95%
        return static_cast<uint16_t>(80.0 + (volts - 4.10) / 0.05 * 15.0);
    } else if (volts >= 4.00) {
        // 4.00V-4.10V: 50%-80%
        return static_cast<uint16_t>(50.0 + (volts - 4.00) / 0.10 * 30.0);
    } else if (volts >= 3.90) {
        // 3.90V-4.00V: 30%-50%
        return static_cast<uint16_t>(30.0 + (volts - 3.90) / 0.10 * 20.0);
    } else if (volts >= 3.80) {
        // 3.80V-3.90V: 15%-30%
        return static_cast<uint16_t>(15.0 + (volts - 3.80) / 0.10 * 15.0);
    } else if (volts >= 3.70) {
        // 3.70V-3.80V: 5%-15%
        return static_cast<uint16_t>(5.0 + (volts - 3.70) / 0.10 * 10.0);
    } else if (volts >= 3.50) {
        // 3.50V-3.70V: 0%-5%
        return static_cast<uint16_t>((volts - 3.50) / 0.20 * 5.0);
    } else {
        return 0;
    }
}
