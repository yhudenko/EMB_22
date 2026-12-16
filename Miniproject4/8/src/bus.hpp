// Дрібні операції шини I2C, спільні для датчика й екрана
#pragma once
#include <stdint.h>

/// Чи відповідає хтось за адресою. Тихо: без читання, тож Wire не друкує «Error -1».
bool busPresent(uint8_t address);

/// Прочитати один регістр. false, якщо чіп не відповів.
bool busReadRegister(uint8_t address, uint8_t reg, uint8_t &value);
