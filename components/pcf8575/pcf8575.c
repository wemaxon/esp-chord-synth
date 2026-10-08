#include "pcf8575.h"

esp_err_t pcf8575_init(pcf8575_t *dev,
                       i2c_master_bus_handle_t bus,
                       uint8_t address,
                       uint32_t scl_speed_hz,
                       uint32_t timeout_ms)
{
    if (dev == NULL || bus == NULL) {
        return ESP_ERR_INVALID_ARG;
    }

    dev->timeout_ms = timeout_ms;
    i2c_device_config_t config = {
        .dev_addr_length = I2C_ADDR_BIT_LEN_7,
        .device_address = address,
        .scl_speed_hz = scl_speed_hz,
    };
    return i2c_master_bus_add_device(bus, &config, &dev->dev);
}

esp_err_t pcf8575_read_port(const pcf8575_t *dev, uint16_t *value)
{
    if (dev == NULL || value == NULL) {
        return ESP_ERR_INVALID_ARG;
    }

    uint8_t rx[2] = {0};
    esp_err_t err = i2c_master_receive(dev->dev, rx, sizeof(rx), dev->timeout_ms);
    if (err != ESP_OK) {
        return err;
    }

    *value = (uint16_t)rx[0] | ((uint16_t)rx[1] << 8);
    return ESP_OK;
}

esp_err_t pcf8575_write_port(const pcf8575_t *dev, uint16_t value)
{
    if (dev == NULL) {
        return ESP_ERR_INVALID_ARG;
    }

    uint8_t tx[2] = {
        (uint8_t)(value & 0xFF),
        (uint8_t)(value >> 8),
    };
    return i2c_master_transmit(dev->dev, tx, sizeof(tx), dev->timeout_ms);
}
