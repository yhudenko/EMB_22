#pragma once

#include <stdio.h>
#include "driver/i2c_master.h"
#include "freertos/FreeRTOS.h"
#include <initializer_list>
#include "symbols.hpp"
#include "i2c.hpp"
#include "logger.hpp"

namespace
{
    const uint8_t up = 0b00000001;
    const uint8_t down = 0b10000000;
    const uint8_t upDown = 0b10000001;
    constexpr uint8_t frame[6][18] = {
        {0b01111001, up, upDown, upDown, down, down, up, up, upDown, upDown, down, down, up, up, upDown, upDown, down, 0b10011110},
        {0b00111100, upDown, upDown, upDown, upDown, 0, 0, upDown, upDown, upDown, upDown, 0, 0, upDown, upDown, upDown, upDown, 0b00111100},
        {0b10011110, down, upDown, upDown, up, up, down, down, upDown, upDown, up, up, down, down, upDown, upDown, up, 0b01111001},
        {0b11001111, down, down, up, up, upDown, upDown, down, down, up, up, upDown, upDown, down, down, up, up, 0b11110011},
        {0b11100111, upDown, 0, 0, upDown, upDown, upDown, upDown, 0, 0, upDown, upDown, upDown, upDown, 0, 0, upDown, 0b11100111},
        {0b11110011, up, up, down, down, upDown, upDown, up, up, down, down, upDown, upDown, up, up, down, down, 0b11001111},
    };

} // namespace

namespace screen
{
    enum class DATA_COMMAND
    {
        COMMAND = 0,
        GRAPHIC_DATA = 1,
    };

    struct EditRange
    {
        uint8_t startPage = 0;
        uint8_t endPage = 0;
        uint8_t startCol = 0;
        uint8_t endCol = 0;
        const uint8_t *data;
    };

    enum class DirectionFromX
    {
        RIGHT,
        LEFT,
        CENTER,
    };

    // Напрямок заповнення бару.
    enum class BarDirection
    {
        // Бар заповнюється по вертикалі: вгору або вниз.
        // Довжина заливки - це height, товщина - width.
        UP,
        DOWN,
        // Бар заповнюється по горизонталі: вліво або вправо.
        // Довжина заливки - це width, товщина - height.
        LEFT,
        RIGHT,
    };

    // Шкала відображення значення у висоту бару.
    enum class BarScale
    {
        // fill = (value - min) / (max - min) * height
        LINEAR,
        // fill = log1p(value - min) / log1p(max - min) * height.
        // Нуль завжди дає нульову висоту, розподіл рівномірний по десятковим порядкам.
        LOGARITHMIC,
    };

    struct ValueFieldConfig
    {
        uint8_t startX = 0;
        uint8_t startY = 0;
        bool showDecimals = false;
        bool showSign = false;
        uint8_t decimalPlaces = 1;
        uint8_t intDigits = 0;
        uint8_t maxWidth = 0;
        uint8_t gapWidth = 1;
        DirectionFromX direction = DirectionFromX::RIGHT;
        symbols::Size size = symbols::Size::LARGE;
    };

    struct ValueBarConfig
    {
        uint8_t startX = 0;
        // Нерухомий кінець бару: для UP - нижній, для DOWN - верхній,
        // для LEFT - правий, для RIGHT - лівий.
        uint8_t startY = 0;
        // Розмір бару. Для вертикальних барів width - товщина, height - довжина.
        // Для горизонтальних - навпаки: width - довжина, height - товщина.
        uint8_t width = 1;
        uint8_t height = 1;
        // Поточна довжина заливки бару в пікселях. Ведеться автоматично в updateValueBar().
        // Завдяки цьому при оновленні затирається тільки те, що вже було замальовано.
        uint8_t maxHeight = 0;
        uint32_t minValue = 0;
        uint32_t maxValue = 0;
        BarDirection direction = BarDirection::UP;
        BarScale scale = BarScale::LINEAR;
    };

    // Вертикальне вирівнювання вмісту в межах його зони.
    enum class VerticalAlign
    {
        TOP,
        CENTER,
        BOTTOM,
    };

    struct TextFieldConfig
    {
        uint8_t startX = 0;
        uint8_t startY = 0;
        // Максимальна ширина текстового поля в пікселях. Поле не звужується:
        // ширина запам'ятовує найширший зі зображених рядків.
        uint8_t maxWidth = 0;
        uint8_t gapWidth = 1;
        // Висота зони, в межах якої вирівнюється текст по вертикалі.
        uint8_t zoneHeight = 0;
        // Ширина зони. Для DirectionFromX::CENTER центр береться від зони,
        // а не від startX (який є точкою прив'язки для RIGHT та LEFT).
        uint8_t zoneWidth = 0;
        DirectionFromX direction = DirectionFromX::RIGHT;
        VerticalAlign verticalAlign = VerticalAlign::TOP;
    };

    using ValueHandle = uint8_t;

    // Значення, яке повертається, якщо створити поле/bar не вдалося.
    constexpr uint8_t NOT_SET = 0xFF;

    constexpr uint8_t MAX_VALUE_FIELD_RECTS = 8;
    constexpr uint8_t CLEAR_CHUNK_WIDTH = 20;
    constexpr uint8_t MAX_GAP_BYTES = 2; // gapSize / 8: 16px / 8
    constexpr uint8_t MAX_TEXT_LENGTH = 20;
    constexpr uint8_t MAX_TEXT_FIELDS = 12;

    struct ValueFieldSlot
    {
        ValueFieldConfig config{};
        symbols::Rect rects[MAX_VALUE_FIELD_RECTS]{};
        uint8_t rectCount = 0;
        int32_t lastIntPart = 0;
        uint16_t lastFracPart = 0;
        // Початок намальованої частини поля та її ширина - потрібні для очищення.
        int16_t baseX = 0;
        uint16_t drawnWidth = 0;
        bool hasValue = false;
        bool active = false;
    };

    struct TextFieldSlot
    {
        TextFieldConfig config{};
        char text[MAX_TEXT_LENGTH + 1]{};
        uint8_t textLength = 0;
        // Позиція та ширина останнього намальованого тексту - потрібні для
        // очищення, бо новий текст може бути вужчим, іншим або порожнім.
        int16_t drawnX = 0;
        uint16_t drawnWidth = 0;
        bool hasValue = false;
        bool active = false;
    };

    struct ValueBarSlot
    {
        ValueBarConfig config{};
        uint32_t lastValue = 0;
        bool hasValue = false;
        bool active = false;
    };

    class ScreenHandler
    {
    public:
        void init(i2c::I2CHandler *i2cHandler);
        // void sendCommand(uint8_t *data, uint8_t size);
        esp_err_t sendCommand(std::initializer_list<uint8_t> bytes);
        ValueHandle createValueField(ValueFieldConfig &config);
        ValueHandle createValueBar(ValueBarConfig &config);
        ValueHandle createTextField(TextFieldConfig &config);
        void updateValueField(ValueHandle handle, int32_t intPart, uint16_t fracPart, bool force = false);
        void updateValueBar(ValueHandle handle, uint32_t value, bool force = false);
        void updateTextField(ValueHandle handle, const char *text, bool force = false);
        void updateVirtualScreen(symbols::Rect rect, int16_t startX, uint8_t startY);
        // Очищає прямокутник на екрані: знімає всі пікселі у вказаній зоні.
        void clearRegion(int16_t startX, uint8_t startY, uint8_t width, uint8_t height);
        // Очищає намальовану частину числового поля, не зачіпаючи сусідніх
        // елементів (наприклад, статичних ліній поруч).
        void clearValueField(ValueHandle handle);
        void clearScreen();
        void sendUpdates();

    private:
        static constexpr uint8_t PAGE_COUNT = 8;
        static constexpr uint8_t COL_COUNT = 128;
        static constexpr uint8_t MAX_RANGE_COUNT = 10;
        static constexpr uint8_t RANGE_COUNT_TO_COMBINE_INTO_SINGLE = 10;

        static constexpr uint8_t UNCHANGED_PAGE_COUNT_TO_SEPARATE = 2;
        static constexpr uint8_t UNCHANGED_COL_COUNT_TO_SEPARATE = 8;

        static constexpr uint8_t MAX_VALUE_FIELDS = 12;
        static constexpr uint8_t MAX_VALUE_BARS = 5;

        static constexpr uint8_t CMD_SET_MUX_RATIO = 0xA8;
        static constexpr uint8_t CMD_DISPLAY_OFFSET = 0xD3;
        static constexpr uint8_t CMD_SET_DISPLAY_START_LINE = 0x40;
        static constexpr uint8_t CMD_SET_SEGMENT_REMAP = 0xA1;             // 0xA0 - звичайний, 0xA1 - перевернутий
        static constexpr uint8_t CMD_SET_COM_OUTPUT_SCAN_DIRECTION = 0xC8; // 0xC8 - вертикальний переворот, 0xC0 - звичайний
        static constexpr uint8_t CMD_COM_PINS_HARDWARE_CONFIG = 0xDA;      // 0x02 або 0x12
        static constexpr uint8_t CMD_CONTRAST_CONTROL = 0x81;
        static constexpr uint8_t CMD_DISABLE_ENTIRE_DISPLAY_ON = 0xA4;
        static constexpr uint8_t CMD_SET_NORMAL_DISPLAY = 0xA6;
        static constexpr uint8_t CMD_SET_OSC_FREQUENCY = 0xD5;
        static constexpr uint8_t CMD_ENABLE_CHARGE_PUMP_REGULATOR = 0x8D;
        static constexpr uint8_t CMD_DISPLAY_ON = 0xAF;
        static constexpr uint8_t CMD_DISPLAY_OFF = 0xAE;

        bool isDirty_ = false;
        uint8_t firstDirtyPage_ = NOT_SET;
        uint8_t lastDirtyPage_ = NOT_SET;
        uint8_t firstDirtyCol_ = NOT_SET;
        uint8_t lastDirtyCol_ = NOT_SET;

        // Таймаут I2C-операцій у мілісекундах (як очікує драйвер i2c_master).
        static constexpr int TIMEOUT = 500;
        i2c::I2CHandler *i2cHandler_ = nullptr;
        i2c_master_dev_handle_t devHandle_;
        uint8_t screenBuf_[PAGE_COUNT][COL_COUNT] = {};
        uint8_t virtualBuf_[PAGE_COUNT][COL_COUNT] = {};
        bool dirty_[PAGE_COUNT][COL_COUNT] = {};

        uint8_t rangeDataBuf_[PAGE_COUNT * COL_COUNT];
        size_t rangeDataOffset_ = 0;

        ValueFieldSlot slots_[MAX_VALUE_FIELDS];
        ValueBarSlot barSlots_[MAX_VALUE_BARS];
        TextFieldSlot textSlots_[MAX_TEXT_FIELDS];

        SemaphoreHandle_t mutex_ = nullptr;

        void compareChanges();
        void generateRangesToUpdate(EditRange *ranges, uint8_t *count);
        void applyValueFieldToVirtualScreen(ValueFieldSlot &slot);
        void addIntPartToValueFieldSlot(ValueFieldSlot &slot, int32_t intPart);
        void addFracPartToValueFieldSlot(ValueFieldSlot &slot, int16_t fracPart);
        uint8_t calculateBarFillHeight(const ValueBarConfig &config, uint32_t value, uint8_t maxLength) const;
        void applyValueBarToVirtualScreen(ValueBarSlot &slot);
        void applyTextFieldToVirtualScreen(TextFieldSlot &slot);
        logger::Logger log_{"SCREEN", logger::LogLevel::ERRORS};
    };
} // screen