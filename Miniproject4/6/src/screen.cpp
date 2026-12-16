#include "screen.hpp"
#include "config.hpp"
#include <cstring>
#include "freertos/FreeRTOS.h"
#include "esp_timer.h"
#include "symbols.hpp"
#include "helpers.hpp"
#include <cmath>
#include "freertos_mutex.hpp"
#include "logger.hpp"

// https://cdn-shop.adafruit.com/datasheets/SSD1306.pdf
namespace screen
{
    void ScreenHandler::init(i2c::I2CHandler *i2cHandler)
    {
        i2cHandler_ = i2cHandler;
        if (!i2cHandler_)
        {
            log_.e("i2cHandler has not been passed!");
            return;
        }
        i2c_device_config_t devConfig = {};
        devConfig.dev_addr_length = I2C_ADDR_BIT_LEN_7;
        devConfig.device_address = lcdConfig::i2cAddress;
        devConfig.scl_speed_hz = i2cConfig::clockSpeedHz;

        esp_err_t ret;
        ret = i2c_master_bus_add_device(i2cHandler_->getMasterBus(), &devConfig, &devHandle_);
        if (ret != ESP_OK)
        {
            log_.e("Initialization has failed!");
            return;
        }

        mutex_ = xSemaphoreCreateMutex();
        if (mutex_ == nullptr)
        {
            log_.e("Mutex has not been created!");
            return;
        }

        sendCommand({CMD_SET_MUX_RATIO, 0x3F});
        sendCommand({CMD_DISPLAY_OFFSET, 0x00});
        sendCommand({CMD_SET_DISPLAY_START_LINE});
        sendCommand({CMD_SET_SEGMENT_REMAP});
        sendCommand({CMD_SET_COM_OUTPUT_SCAN_DIRECTION});
        sendCommand({CMD_COM_PINS_HARDWARE_CONFIG, 0x12}); // або 0x02
        sendCommand({CMD_CONTRAST_CONTROL, 0x7F});
        sendCommand({CMD_DISABLE_ENTIRE_DISPLAY_ON});
        sendCommand({CMD_SET_NORMAL_DISPLAY});
        sendCommand({CMD_SET_OSC_FREQUENCY, 0x80});
        sendCommand({CMD_ENABLE_CHARGE_PUMP_REGULATOR, 0x14});
        clearScreen();
        sendCommand({CMD_DISPLAY_ON});
    }

    esp_err_t ScreenHandler::sendCommand(std::initializer_list<uint8_t> bytes)
    {
        if (!devHandle_)
        {
            log_.e("The sdd1306 device has not been initialized!");
            return ESP_FAIL;
        }
        if (bytes.size() < 1)
        {
            log_.e("Size must be > 0");
            return ESP_FAIL;
        }

        uint8_t cmd[bytes.size() + 1] = {
            0x00 // Command
        };
        memcpy(&cmd[1], bytes.begin(), bytes.size());
        esp_err_t ret;
        ret = i2cHandler_->transmit(devHandle_, cmd, sizeof(cmd), TIMEOUT);
        if (ret != ESP_OK)
        {
            log_.e("Command transmit has been failed!");
            for (size_t i = 0; i < sizeof(cmd); ++i)
            {
                log_.e("cmd[%d]: 0b" BYTE_TO_BINARY_PATTERN, i, BYTE_TO_BINARY(cmd[i]));
            }
        }
        return ret;
    }

    ValueHandle ScreenHandler::createValueField(ValueFieldConfig &config)
    {
        log_.i("== createValueField() ==");
        for (uint8_t i = 0; i < MAX_VALUE_FIELDS; ++i)
        {
            if (!slots_[i].active)
            {
                slots_[i].config = config;
                slots_[i].active = true;
                return i;
            }
        }
        log_.e("No available slots for value fields!");
        return NOT_SET;
    }

    ValueHandle ScreenHandler::createValueBar(ValueBarConfig &config)
    {
        log_.i("== createValueBar() ==");
        for (uint8_t i = 0; i < MAX_VALUE_BARS; ++i)
        {
            if (!barSlots_[i].active)
            {
                barSlots_[i].config = config;
                barSlots_[i].config.maxHeight = 0;
                barSlots_[i].lastValue = 0;
                barSlots_[i].hasValue = false;
                barSlots_[i].active = true;
                return i;
            }
        }
        log_.e("No available slots for value fields!");
        return NOT_SET;
    }

    ValueHandle ScreenHandler::createTextField(TextFieldConfig &config)
    {
        log_.i("== createTextField() ==");
        for (uint8_t i = 0; i < MAX_TEXT_FIELDS; ++i)
        {
            if (!textSlots_[i].active)
            {
                textSlots_[i].config = config;
                textSlots_[i].text[0] = '\0';
                textSlots_[i].textLength = 0;
                textSlots_[i].hasValue = false;
                textSlots_[i].active = true;
                return i;
            }
        }
        log_.e("No available slots for text fields!");
        return NOT_SET;
    }

    void ScreenHandler::updateValueField(ValueHandle handle, int32_t intPart, uint16_t fracPart, bool force)
    {
        log_.i("== updateValueField() ==");
        if (handle >= MAX_VALUE_FIELDS)
        {
            log_.e("Invalid handle: %d", handle);
            return;
        }

        ValueFieldSlot &slot = slots_[handle];
        if (!slot.active)
        {
            log_.e("Slot %d is not active!", handle);
            return;
        }

        if (!force && slot.lastIntPart == intPart && slot.lastFracPart == fracPart && slot.hasValue)
        {
            log_.i("No change in value for slot %d", handle);
            return;
        }

        slot.lastIntPart = intPart;
        slot.lastFracPart = fracPart;
        slot.hasValue = true;

        applyValueFieldToVirtualScreen(slot);
    }

    void ScreenHandler::updateValueBar(ValueHandle handle, uint32_t value, bool force)
    {
        log_.i("== updateValueBar() ==");
        if (handle >= MAX_VALUE_BARS)
        {
            log_.e("Invalid handle: %d", handle);
            return;
        }

        ValueBarSlot &slot = barSlots_[handle];
        if (!slot.active)
        {
            log_.e("Slot %d is not active!", handle);
            return;
        }

        uint32_t clampedValue = value;
        if (clampedValue < slot.config.minValue)
        {
            clampedValue = slot.config.minValue;
        }
        else if (clampedValue > slot.config.maxValue)
        {
            clampedValue = slot.config.maxValue;
        }

        if (!force && slot.hasValue && slot.lastValue == clampedValue)
        {
            log_.i("No change in value for slot %d", handle);
            return;
        }

        slot.lastValue = clampedValue;
        slot.hasValue = true;

        applyValueBarToVirtualScreen(slot);
    }

    void ScreenHandler::updateTextField(ValueHandle handle, const char *text, bool force)
    {
        log_.i("== updateTextField() ==");
        if (handle >= MAX_TEXT_FIELDS)
        {
            log_.e("Invalid handle: %d", handle);
            return;
        }

        TextFieldSlot &slot = textSlots_[handle];
        if (!slot.active)
        {
            log_.e("Slot %d is not active!", handle);
            return;
        }

        if (text == nullptr)
        {
            log_.e("Text has not been passed!");
            return;
        }

        size_t length = 0;
        while (length < MAX_TEXT_LENGTH && text[length] != '\0')
        {
            ++length;
        }
        if (!force && slot.hasValue && slot.textLength == length && memcmp(slot.text, text, length) == 0)
        {
            log_.i("No change in text for slot %d", handle);
            return;
        }

        log_.i("length: %d", length);
        memcpy(slot.text, text, length);
        slot.text[length] = '\0';
        slot.textLength = static_cast<uint8_t>(length);
        slot.hasValue = true;

        applyTextFieldToVirtualScreen(slot);
    }

    uint8_t ScreenHandler::calculateBarFillHeight(const ValueBarConfig &config, uint32_t value, uint8_t maxLength) const
    {
        if (maxLength == 0 || config.maxValue <= config.minValue)
        {
            return 0;
        }

        const uint32_t clampedValue = (value < config.minValue)   ? config.minValue
                                      : (value > config.maxValue) ? config.maxValue
                                                                  : value;
        const uint64_t offset = static_cast<uint64_t>(clampedValue - config.minValue);
        const uint64_t range = static_cast<uint64_t>(config.maxValue - config.minValue);

        double fillLength = 0.0;
        if (config.scale == BarScale::LOGARITHMIC)
        {
            // log1p(0) == 0, тому нульове значення дає нульову довжину
            // і крива лишається безперервною в нулі.
            const double logRange = std::log1p(static_cast<double>(range));
            if (logRange > 0.0)
            {
                fillLength = (std::log1p(static_cast<double>(offset)) / logRange) * maxLength;
            }
        }
        else
        {
            fillLength = (static_cast<double>(offset) / static_cast<double>(range)) * maxLength;
        }

        if (fillLength < 0.0)
        {
            fillLength = 0.0;
        }
        if (fillLength > maxLength)
        {
            fillLength = maxLength;
        }

        return static_cast<uint8_t>(fillLength);
    }

    void ScreenHandler::applyValueBarToVirtualScreen(ValueBarSlot &slot)
    {
        const ValueBarConfig &config = slot.config;
        if (config.width == 0 || config.height == 0)
        {
            return;
        }

        // Для вертикальних барів довжина заливки визначається height,
        // для горизонтальних - width.
        const bool isVertical = (config.direction == BarDirection::UP || config.direction == BarDirection::DOWN);
        const uint8_t maxLength = isVertical ? config.height : config.width;
        const uint8_t thickness = isVertical ? config.width : config.height;

        const uint8_t oldFillLength = config.maxHeight;
        const uint8_t newFillLength = calculateBarFillHeight(config, slot.lastValue, maxLength);

        // Замальована частина: від 0 до max(oldFillLength, newFillLength).
        // Все, що ближче до нерухомого кінця - заливаємо, решта - затираємо.
        const uint8_t affectedLength = oldFillLength > newFillLength ? oldFillLength : newFillLength;
        if (affectedLength == 0)
        {
            slot.config.maxHeight = newFillLength;
            return;
        }

        mutex::MutexGuard lock(mutex_);
        if (lock.isLocked())
        {

            for (uint8_t pos = 0; pos < affectedLength; ++pos)
            {
                const bool shouldBeFilled = pos < newFillLength;

                for (uint8_t thick = 0; thick < thickness; ++thick)
                {
                    int32_t screenX;
                    int32_t screenY;
                    if (isVertical)
                    {
                        // pos 0 - це кінець бару, до якого він прив'язаний
                        // (низ для UP, верх для DOWN).
                        screenY = (config.direction == BarDirection::UP)
                                      ? static_cast<int32_t>(config.startY) - static_cast<int32_t>(pos)
                                      : static_cast<int32_t>(config.startY) + static_cast<int32_t>(pos);
                        screenX = static_cast<int32_t>(config.startX) + static_cast<int32_t>(thick);
                    }
                    else
                    {
                        // pos 0 - це кінець бару, до якого він прив'язаний
                        // (правий для LEFT, лівий для RIGHT).
                        screenX = (config.direction == BarDirection::LEFT)
                                      ? static_cast<int32_t>(config.startX) - static_cast<int32_t>(pos)
                                      : static_cast<int32_t>(config.startX) + static_cast<int32_t>(pos);
                        screenY = static_cast<int32_t>(config.startY) + static_cast<int32_t>(thick);
                    }

                    if (screenX < 0 || screenX >= static_cast<int32_t>(COL_COUNT) ||
                        screenY < 0 || screenY >= static_cast<int32_t>(PAGE_COUNT * 8))
                    {
                        continue;
                    }

                    const uint8_t page = static_cast<uint8_t>(screenY / 8);
                    const uint8_t bitMask = static_cast<uint8_t>(1u << (screenY % 8));

                    if (shouldBeFilled)
                    {
                        virtualBuf_[page][screenX] = static_cast<uint8_t>(virtualBuf_[page][screenX] | bitMask);
                    }
                    else
                    {
                        virtualBuf_[page][screenX] = static_cast<uint8_t>(virtualBuf_[page][screenX] & ~bitMask);
                    }
                }
            }

            slot.config.maxHeight = newFillLength;
        } // mutex
    }

    void ScreenHandler::applyTextFieldToVirtualScreen(TextFieldSlot &slot)
    {
        using namespace symbols;
        log_.i("== applyTextFieldToVirtualScreen() ==");
        if (!slot.active || !slot.hasValue)
        {
            log_.e("Slot is not active or has no value!");
            return;
        }

        mutex::MutexGuard lock(mutex_);
        if (lock.isLocked())
        {
            const uint8_t charWidth = font::CHAR_WIDTH;
            const uint8_t gapWidth = slot.config.gapWidth;

            // Ширина вмісту: кожен символ плюс проміжок після нього.
            log_.i("slot.textLength: %d", slot.textLength);
            uint16_t contentWidth = 0;
            for (uint8_t i = 0; i < slot.textLength; ++i)
            {
                contentWidth += charWidth + gapWidth;
            }
            if (contentWidth > 0)
            {
                // Проміжок після останнього символу не потрібен.
                contentWidth = static_cast<uint16_t>(contentWidth - gapWidth);
            }

            log_.i("contentWidth: %d", contentWidth);
            // Поле не звужується: maxWidth запам'ятовує найширший зі зображених рядків.
            if (contentWidth > slot.config.maxWidth)
            {
                slot.config.maxWidth = (contentWidth > 255) ? 255 : static_cast<uint8_t>(contentWidth);
            }

            const uint16_t maxW = slot.config.maxWidth;
            const uint16_t remainingWidth = (maxW > contentWidth) ? (maxW - contentWidth) : 0;
            log_.i("maxW: %d", maxW);
            log_.i("remainingWidth: %d", remainingWidth);

            int16_t baseX = slot.config.startX;
            if (slot.config.direction == DirectionFromX::LEFT)
            {
                baseX = static_cast<int16_t>(slot.config.startX) - static_cast<int16_t>(maxW);
            }
            else if (slot.config.direction == DirectionFromX::CENTER)
            {
                // Центр береться від зони, якщо вона задана, інакше від startX.
                const int16_t anchor = (slot.config.zoneWidth > 0)
                                           ? static_cast<int16_t>(slot.config.startX + slot.config.zoneWidth / 2)
                                           : slot.config.startX;
                baseX = static_cast<int16_t>(anchor) - static_cast<int16_t>(maxW / 2);
            }

            // Вертикальне вирівнювання в межах зони.
            uint8_t textY = slot.config.startY;
            if (slot.config.zoneHeight > font::CHAR_HEIGHT)
            {
                const uint8_t freeHeight = static_cast<uint8_t>(slot.config.zoneHeight - font::CHAR_HEIGHT);
                switch (slot.config.verticalAlign)
                {
                case VerticalAlign::TOP:
                    textY = slot.config.startY;
                    break;
                case VerticalAlign::CENTER:
                    textY = static_cast<uint8_t>(slot.config.startY + freeHeight / 2);
                    break;
                case VerticalAlign::BOTTOM:
                    textY = static_cast<uint8_t>(slot.config.startY + freeHeight);
                    break;
                }
            }

            // Розподіл вільного місця: RIGHT - праворуч, LEFT - ліворуч, CENTER - порівну.
            uint16_t leftPad = 0;
            uint16_t rightPad = 0;
            if (remainingWidth > 0)
            {
                if (slot.config.direction == DirectionFromX::LEFT)
                {
                    leftPad = remainingWidth;
                }
                else if (slot.config.direction == DirectionFromX::CENTER)
                {
                    leftPad = remainingWidth / 2;
                    rightPad = remainingWidth - leftPad;
                }
                else
                {
                    rightPad = remainingWidth;
                }
            }

            // Очищення ділянки. Проміжки порожні, тому це те саме, що малювання нулями.
            // Очищаємо на textY, а не на startY: текст може бути зміщений
            // вертикальним вирівнюванням всередині своєї зони.
            uint8_t clearBuf[CLEAR_CHUNK_WIDTH * MAX_GAP_BYTES];
            auto clearSpan = [&](int16_t x, uint16_t width)
            {
                while (width > 0)
                {
                    const uint8_t chunk = (width > CLEAR_CHUNK_WIDTH) ? CLEAR_CHUNK_WIDTH : static_cast<uint8_t>(width);
                    updateVirtualScreen(symbols::getVGapRect(clearBuf, chunk, font::CHAR_HEIGHT), x, textY);
                    x = static_cast<int16_t>(x + chunk);
                    width -= chunk;
                }
            };

            if (leftPad > 0)
            {
                clearSpan(baseX, leftPad);
            }

            int16_t currentX = baseX + static_cast<int16_t>(leftPad);

            // Очищаємо старий текст перед малюванням нового: коли текст порожній,
            // цикл нижче не виконається жодного разу, тож попередні символи
            // інакше лишилися б на екрані.
            // Чистимо на старій позиції та старій ширині: новий текст може бути
            // вужчим, іншим або порожнім.
            if (slot.drawnWidth > 0)
            {
                clearSpan(slot.drawnX, slot.drawnWidth);
            }

            for (uint8_t i = 0; i < slot.textLength; ++i)
            {
                const int8_t glyph = font::glyphIndex(slot.text[i]);
                if (glyph >= 0)
                {
                    symbols::Rect charRect = {
                        .width = charWidth,
                        .height = font::CHAR_HEIGHT,
                        .data = font::chars6x8[glyph],
                        .mask = nullptr,
                    };
                    updateVirtualScreen(charRect, currentX, textY);
                }
                currentX = static_cast<int16_t>(currentX + charWidth);

                if (gapWidth > 0 && i < slot.textLength - 1)
                {
                    clearSpan(currentX, gapWidth);
                    currentX = static_cast<int16_t>(currentX + gapWidth);
                }
            }

            if (rightPad > 0)
            {
                clearSpan(currentX, rightPad);
            }

            // Запам'ятовуємо позицію та ширину намальованого тексту, щоб наступного
            // разу очистити саме її - новий текст може бути вужчим або порожнім.
            slot.drawnX = baseX + static_cast<int16_t>(leftPad);
            slot.drawnWidth = contentWidth;
        } // mutex
    }

    void ScreenHandler::applyValueFieldToVirtualScreen(ValueFieldSlot &slot)
    {
        using namespace symbols;
        log_.i("== applyValueFieldToVirtualScreen() ==");
        if (!slot.active || !slot.hasValue)
        {
            log_.e("Slot is not active or has no value!");
            return;
        }

        mutex::MutexGuard lock(mutex_);
        if (lock.isLocked())
        {

            slot.rectCount = 0;

            if (slot.config.showSign)
            {
                slot.rects[slot.rectCount++] = (slot.lastIntPart < 0) ? getSymbolRect(Symbol::MINUS) : getSymbolRect(Symbol::PLUS);
            }

            addIntPartToValueFieldSlot(slot, slot.lastIntPart);

            if (slot.config.showDecimals)
            {
                slot.rects[slot.rectCount++] = getSymbolRect(Symbol::DOT, slot.config.size);
                addFracPartToValueFieldSlot(slot, slot.lastFracPart);
            }

            const uint8_t gapSize = (slot.config.size == symbols::Size::SMALL) ? 8 : 16;

            // Загальна ширина вмісту: кожен символ плюс проміжок після нього.
            uint16_t totalWidth = 0;
            for (uint8_t i = 0; i < slot.rectCount; ++i)
            {
                totalWidth += static_cast<uint16_t>(slot.rects[i].width) + slot.config.gapWidth;
            }

            // Поле не звужується: maxWidth запам'ятовує найширший зі зображених станів.
            if (totalWidth > slot.config.maxWidth)
            {
                slot.config.maxWidth = (totalWidth > 255) ? 255 : static_cast<uint8_t>(totalWidth);
            }

            const uint16_t maxW = slot.config.maxWidth;
            const uint16_t remainingWidth = (maxW > totalWidth) ? (maxW - totalWidth) : 0;

            int16_t baseX = slot.config.startX;
            if (slot.config.direction == DirectionFromX::LEFT)
            {
                baseX = static_cast<int16_t>(slot.config.startX) - static_cast<int16_t>(maxW);
            }
            else if (slot.config.direction == DirectionFromX::CENTER)
            {
                baseX = static_cast<int16_t>(slot.config.startX) - static_cast<int16_t>(maxW / 2);
            }

            // Розподіл вільного місця: RIGHT - праворуч, LEFT - ліворуч, CENTER - порівну.
            uint16_t leftPad = 0;
            uint16_t rightPad = 0;
            if (remainingWidth > 0)
            {
                if (slot.config.direction == DirectionFromX::LEFT)
                {
                    leftPad = remainingWidth;
                }
                else if (slot.config.direction == DirectionFromX::CENTER)
                {
                    leftPad = remainingWidth / 2;
                    rightPad = remainingWidth - leftPad;
                }
                else
                {
                    rightPad = remainingWidth;
                }
            }

            // Очищення ділянки. Проміжки порожні, тому це те саме, що малювання нулями.
            uint8_t clearBuf[CLEAR_CHUNK_WIDTH * MAX_GAP_BYTES];
            auto clearSpan = [&](int16_t x, uint16_t width)
            {
                while (width > 0)
                {
                    const uint8_t chunk = (width > CLEAR_CHUNK_WIDTH) ? CLEAR_CHUNK_WIDTH : static_cast<uint8_t>(width);
                    updateVirtualScreen(symbols::getVGapRect(clearBuf, chunk, gapSize), x, slot.config.startY);
                    x = static_cast<int16_t>(x + chunk);
                    width -= chunk;
                }
            };

            if (leftPad > 0)
            {
                clearSpan(baseX, leftPad);
            }

            int16_t currentX = baseX + static_cast<int16_t>(leftPad);
            for (uint8_t i = 0; i < slot.rectCount; ++i)
            {
                updateVirtualScreen(slot.rects[i], currentX, slot.config.startY);
                currentX = static_cast<int16_t>(currentX + slot.rects[i].width);

                if (slot.config.gapWidth > 0)
                {
                    clearSpan(currentX, slot.config.gapWidth);
                    currentX = static_cast<int16_t>(currentX + slot.config.gapWidth);
                }
            }

            if (rightPad > 0)
            {
                clearSpan(currentX, rightPad);
            }

            // Запам'ятовуємо намальовану частину, щоб потім можна було очистити
            // саме її, не зачіпаючи сусідні елементи.
            slot.baseX = baseX;
            slot.drawnWidth = maxW;
        } // mutex
    }

    void ScreenHandler::clearValueField(ValueHandle handle)
    {
        if (handle >= MAX_VALUE_FIELDS)
        {
            log_.e("Invalid handle: %d", handle);
            return;
        }

        ValueFieldSlot &slot = slots_[handle];
        if (!slot.active)
        {
            log_.e("Slot %d is not active!", handle);
            return;
        }

        if (slot.drawnWidth == 0)
        {
            return;
        }

        mutex::MutexGuard lock(mutex_);
        if (lock.isLocked())
        {
            const uint8_t gapSize = (slot.config.size == symbols::Size::SMALL) ? 8 : 16;
            uint8_t clearBuf[CLEAR_CHUNK_WIDTH * MAX_GAP_BYTES];
            int16_t x = slot.baseX;
            uint16_t width = slot.drawnWidth;
            while (width > 0)
            {
                const uint8_t chunk = (width > CLEAR_CHUNK_WIDTH) ? CLEAR_CHUNK_WIDTH : static_cast<uint8_t>(width);
                updateVirtualScreen(symbols::getVGapRect(clearBuf, chunk, gapSize), x, slot.config.startY);
                x = static_cast<int16_t>(x + chunk);
                width -= chunk;
            }
        } // mutex
    }

    void ScreenHandler::addIntPartToValueFieldSlot(ValueFieldSlot &slot, int32_t intPart)
    {
        uint32_t currentDigit = std::abs(intPart);
        uint8_t digits[10];
        uint8_t digitCount = 0;
        do
        {
            digits[digitCount++] = currentDigit % 10;
            currentDigit /= 10;
        } while (currentDigit > 0);

        // Ведучі нулі завжди попереду, незалежно від напрямку.
        if (slot.config.intDigits > 0 && digitCount < slot.config.intDigits)
        {
            const uint8_t leadingZeros = slot.config.intDigits - digitCount;
            for (uint8_t i = 0; i < leadingZeros; ++i)
            {
                slot.rects[slot.rectCount++] = symbols::getDigitRect(0, slot.config.size);
            }
        }

        // Цифри завжди MSB-first (найстарша перша), напрямок впливає лише на позиціонування.
        for (int8_t i = digitCount - 1; i >= 0; --i)
        {
            slot.rects[slot.rectCount++] = symbols::getDigitRect(digits[i], slot.config.size);
        }
    }

    void ScreenHandler::addFracPartToValueFieldSlot(ValueFieldSlot &slot, int16_t fracPart)
    {
        uint16_t currentDigit = fracPart;
        uint8_t digits[10];
        uint8_t digitCount = 0;
        for (uint8_t i = 0; i < slot.config.decimalPlaces; ++i)
        {
            digits[digitCount++] = currentDigit == 0 ? 0 : currentDigit % 10;
            currentDigit /= 10;
        }

        // Цифри завжди MSB-first (найстарша перша), напрямок впливає лише на позиціонування.
        for (int8_t i = digitCount - 1; i >= 0; --i)
        {
            slot.rects[slot.rectCount++] = symbols::getDigitRect(digits[i], slot.config.size);
        }
    }

    void ScreenHandler::updateVirtualScreen(symbols::Rect rect, int16_t startX, uint8_t startY)
    {
        log_.i("== updateVirtualScreen() ==");
        if (rect.data == nullptr || rect.width == 0 || rect.height == 0)
        {
            return;
        }

        // Обрізання по межах екрана: все, що поза масивом, просто не малюється.
        if (startX >= COL_COUNT || startX + rect.width <= 0 || startY >= PAGE_COUNT * 8)
        {
            return;
        }

        // Вертикальне обрізання.
        const uint8_t screenHeight = static_cast<uint8_t>(PAGE_COUNT * 8);
        if (static_cast<uint16_t>(startY) + rect.height > screenHeight)
        {
            rect.height = static_cast<uint8_t>(screenHeight - startY);
        }

        // Горизонтальне обрізання: зсуваємо прямокутник і звужуємо ширину.
        // srcWidth - крок (stride) у масиві даних, він залишається оригінальним.
        const uint8_t srcWidth = rect.width;
        uint16_t srcColOffset = 0;
        if (startX < 0)
        {
            srcColOffset = static_cast<uint16_t>(-startX);
            rect.width = static_cast<uint8_t>(rect.width > srcColOffset ? rect.width - srcColOffset : 0);
            startX = 0;
        }
        if (rect.width == 0)
        {
            return;
        }
        if (static_cast<uint16_t>(startX) + rect.width > COL_COUNT)
        {
            rect.width = static_cast<uint8_t>(COL_COUNT - startX);
        }

        const uint8_t startPage = startY / 8;
        const uint8_t endPage = (startY + rect.height - 1) / 8;
        const uint8_t endX = static_cast<uint8_t>(startX) + rect.width - 1;
        const uint8_t startPageShift = startY % 8;
        const uint8_t endPageShift = (startY + rect.height) % 8;

        // Розмір даних рахується по оригінальній ширині (крок у масиві).
        const size_t srcSize = static_cast<size_t>(srcWidth) * ((rect.height + 7) / 8);

        log_.i("startPage: %d", startPage);
        log_.i("endPage: %d", endPage);
        log_.i("endX: %d", endX);
        log_.i("startPageShift: %d", startPageShift);
        log_.i("endPageShift: %d", endPageShift);

        const int32_t startYSigned = static_cast<int32_t>(startY);
        const int32_t rectHeightSigned = static_cast<int32_t>(rect.height);

        for (size_t col = startX; col <= endX; ++col)
        {
            const size_t colOffset = (col - startX) + srcColOffset;

            for (size_t page = startPage; page <= endPage; ++page)
            {
                uint8_t newData = 0;
                uint8_t applyMask = 0;

                for (uint8_t bit = 0; bit < 8; ++bit)
                {
                    const int32_t screenY = static_cast<int32_t>(page) * 8 + static_cast<int32_t>(bit);
                    const int32_t relY = screenY - startYSigned;

                    if (relY < 0 || relY >= rectHeightSigned)
                    {
                        continue;
                    }

                    const size_t rectBand = static_cast<size_t>(relY) / 8;
                    const uint8_t rectBit = static_cast<uint8_t>(relY % 8);
                    const size_t idx = rectBand * srcWidth + colOffset;

                    if (idx >= srcSize)
                    {
                        continue;
                    }

                    const uint8_t maskByte = (rect.mask != nullptr) ? rect.mask[idx] : 0xFF;
                    const bool allowChange = ((maskByte >> rectBit) & 0x01u) != 0;

                    if (allowChange)
                    {
                        const uint8_t dataBit = static_cast<uint8_t>((rect.data[idx] >> rectBit) & 0x01u);
                        const uint8_t bitPosMask = static_cast<uint8_t>(1u << bit);
                        applyMask = static_cast<uint8_t>(applyMask | bitPosMask);
                        if (dataBit != 0)
                        {
                            newData = static_cast<uint8_t>(newData | bitPosMask);
                        }
                    }
                }

                const uint8_t oldData = virtualBuf_[page][col];
                virtualBuf_[page][col] = static_cast<uint8_t>(
                    (newData & applyMask) | (oldData & static_cast<uint8_t>(~applyMask)));
            }
        }
    }

    void ScreenHandler::clearRegion(int16_t startX, uint8_t startY, uint8_t width, uint8_t height)
    {
        log_.i("== clearRegion() ==");
        if (width == 0 || height == 0)
        {
            return;
        }

        // Обрізання по межах екрана.
        const int16_t screenHeight = static_cast<int16_t>(PAGE_COUNT * 8);
        if (startY >= screenHeight)
        {
            return;
        }
        if (startX >= COL_COUNT || startX + width <= 0)
        {
            return;
        }

        int16_t x = startX;
        int16_t w = width;
        if (x < 0)
        {
            w += x;
            x = 0;
        }
        if (x + w > COL_COUNT)
        {
            w = COL_COUNT - x;
        }
        if (w <= 0)
        {
            return;
        }

        int16_t h = height;
        if (startY + h > screenHeight)
        {
            h = screenHeight - startY;
        }

        mutex::MutexGuard lock(mutex_);
        if (lock.isLocked())
        {
            for (int16_t row = 0; row < h; ++row)
            {
                const int16_t screenY = startY + row;
                const uint8_t page = static_cast<uint8_t>(screenY / 8);
                const uint8_t bitMask = static_cast<uint8_t>(1u << (screenY % 8));

                for (int16_t col = 0; col < w; ++col)
                {
                    const int16_t screenX = x + col;
                    virtualBuf_[page][screenX] = static_cast<uint8_t>(virtualBuf_[page][screenX] & ~bitMask);
                }
            }
        } // mutex
    }

    void ScreenHandler::clearScreen()
    {
        log_.i("== clearScreen() ==");
        if (sendCommand({0x20, 0x00}) != ESP_OK ||
            sendCommand({0x21, 0, 127}) != ESP_OK ||
            sendCommand({
                0x22,
                0,
                7,
            }) != ESP_OK)
        {
            return;
        }
        uint8_t cmd[1025] = {0x40};
        esp_err_t ret;
        ret = i2cHandler_->transmit(devHandle_, cmd, sizeof(cmd), TIMEOUT);
        if (ret != ESP_OK)
        {
            log_.e("Clear screen transmit has been failed!");
        }
    }

    void ScreenHandler::compareChanges()
    {
        log_.i("== compareChanges() ==");
        isDirty_ = false;
        firstDirtyPage_ = NOT_SET;
        lastDirtyPage_ = NOT_SET;
        firstDirtyCol_ = NOT_SET;
        lastDirtyCol_ = NOT_SET;

        for (size_t page = 0; page < PAGE_COUNT; ++page)
        {
            for (size_t col = 0; col < COL_COUNT; ++col)
            {
                dirty_[page][col] = screenBuf_[page][col] != virtualBuf_[page][col];
                if (dirty_[page][col])
                {
                    isDirty_ = true;
                    if (firstDirtyPage_ == NOT_SET || page < firstDirtyPage_)
                    {
                        firstDirtyPage_ = page;
                    }
                    if (lastDirtyPage_ == NOT_SET || page > lastDirtyPage_)
                    {
                        lastDirtyPage_ = page;
                    }
                    if (firstDirtyCol_ == NOT_SET || col < firstDirtyCol_)
                    {
                        firstDirtyCol_ = col;
                    }
                    if (lastDirtyCol_ == NOT_SET || col > lastDirtyCol_)
                    {
                        lastDirtyCol_ = col;
                    }
                }
            }
        }
        log_.i("isDirty_: %s", isDirty_ ? "true" : "false");
        log_.i("First dirty page: %d", firstDirtyPage_);
        log_.i("Last dirty page: %d", lastDirtyPage_);
        log_.i("First dirty column: %d", firstDirtyCol_);
        log_.i("Last dirty column: %d", lastDirtyCol_);
    }

    void ScreenHandler::generateRangesToUpdate(EditRange *ranges, uint8_t *count)
    {
        log_.i("== generateRangesToUpdate() ==");
        if (ranges == nullptr || count == nullptr)
        {
            return;
        }

        *count = 0;
        rangeDataOffset_ = 0;

        if (!isDirty_)
        {
            return;
        }

        uint8_t emptyColCounter = 0;
        bool hitCombineLimit = false;

        for (size_t page = firstDirtyPage_; page <= lastDirtyPage_; ++page)
        {
            for (size_t col = firstDirtyCol_; col <= lastDirtyCol_; ++col)
            {
                if (!dirty_[page][col])
                {
                    emptyColCounter++;
                    continue;
                }

                if (*count == 0 || emptyColCounter >= UNCHANGED_COL_COUNT_TO_SEPARATE)
                {
                    if (*count >= RANGE_COUNT_TO_COMBINE_INTO_SINGLE)
                    {
                        hitCombineLimit = true;
                        break;
                    }

                    ranges[*count].startPage = page;
                    ranges[*count].endPage = page;
                    ranges[*count].startCol = col;
                    ranges[*count].endCol = col;
                    ranges[*count].data = nullptr;
                    (*count)++;
                }
                else
                {
                    EditRange &current = ranges[*count - 1];
                    if (col < current.startCol)
                    {
                        current.startCol = col;
                    }
                    if (col > current.endCol)
                    {
                        current.endCol = col;
                    }
                    if (page > current.endPage)
                    {
                        current.endPage = page;
                    }
                }

                emptyColCounter = 0;
            }

            if (hitCombineLimit)
            {
                break;
            }
        }
        log_.i("hitCombineLimit: %s", hitCombineLimit ? "true" : "false");

        if (hitCombineLimit)
        {
            const size_t rowBytes = lastDirtyCol_ - firstDirtyCol_ + 1;
            const size_t startOffset = rangeDataOffset_;
            size_t offset = startOffset;

            for (size_t page = firstDirtyPage_; page <= lastDirtyPage_; ++page)
            {
                memcpy(&rangeDataBuf_[offset], &virtualBuf_[page][firstDirtyCol_], rowBytes);
                offset += rowBytes;
            }

            ranges[0].startPage = firstDirtyPage_;
            ranges[0].endPage = lastDirtyPage_;
            ranges[0].startCol = firstDirtyCol_;
            ranges[0].endCol = lastDirtyCol_;
            ranges[0].data = &rangeDataBuf_[startOffset];
            rangeDataOffset_ = offset;
            *count = 1;
            return;
        }

        log_.i("Ranges to update: %d", *count);
        for (uint8_t i = 0; i < *count; ++i)
        {
            log_.i("Range %d: Page %d-%d, Column %d-%d", i, ranges[i].startPage, ranges[i].endPage, ranges[i].startCol, ranges[i].endCol);
            const size_t rowBytes = ranges[i].endCol - ranges[i].startCol + 1;
            const size_t startOffset = rangeDataOffset_;
            size_t offset = startOffset;

            for (size_t page = ranges[i].startPage; page <= ranges[i].endPage; ++page)
            {
                memcpy(&rangeDataBuf_[offset], &virtualBuf_[page][ranges[i].startCol], rowBytes);
                offset += rowBytes;
            }

            ranges[i].data = &rangeDataBuf_[startOffset];
            rangeDataOffset_ = offset;
        }
    }

    void ScreenHandler::sendUpdates()
    {
        log_.i("== sendUpdates() ==");
        uint64_t startTime = esp_timer_get_time();
        mutex::MutexGuard lock(mutex_);
        if (lock.isLocked())
        {
            compareChanges();
            if (!isDirty_)
            {
                return;
            }

            EditRange editRanges[MAX_RANGE_COUNT];
            uint8_t rangeCount = 0;
            generateRangesToUpdate(editRanges, &rangeCount);
            for (uint8_t i = 0; i < rangeCount; ++i)
            {
                log_.i("Sending update for range %d", i);
                uint16_t buffSize = (editRanges[i].endCol - editRanges[i].startCol + 1) * (editRanges[i].endPage - editRanges[i].startPage + 1);
                if (sendCommand({0x20, 0x00}) != ESP_OK)
                {
                    return;
                }
                if (sendCommand({0x21, editRanges[i].startCol, editRanges[i].endCol}) != ESP_OK)
                {
                    return;
                }
                if (sendCommand({
                        0x22,
                        editRanges[i].startPage,
                        editRanges[i].endPage,
                    }) != ESP_OK)
                {
                    return;
                }
                uint8_t cmd[buffSize + 1] = {
                    0x40, // Graphic data
                };
                memcpy(&cmd[1], editRanges[i].data, buffSize);
                log_.i("New buffer size: %d", buffSize);
                esp_err_t ret;
                log_.i("Transmitting data...");
                ret = i2cHandler_->transmit(devHandle_, cmd, sizeof(cmd), TIMEOUT);
                if (ret != ESP_OK)
                {
                    log_.e("Graphic data transmit has been failed!");
                }
                else
                {
                    for (uint8_t page = editRanges[i].startPage; page <= editRanges[i].endPage; ++page)
                    {
                        for (uint8_t col = editRanges[i].startCol; col <= editRanges[i].endCol; ++col)
                        {
                            screenBuf_[page][col] = virtualBuf_[page][col];
                        }
                    }
                    log_.i("Done");
                }
            }
        } // mutex
        uint64_t endTime = esp_timer_get_time();
        log_.i("Total update time: %llu ms", (endTime - startTime) / 1000);
    }
}