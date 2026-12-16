#pragma once

#include <stdio.h>
#include <cstdarg>
#include <cstring>
#include "helpers.hpp"
#include "logger.hpp"

namespace symbols
{
    inline logger::Logger log_{"SYMBOLS", logger::LogLevel::ERRORS};

    struct Rect
    {
        uint8_t width;
        uint8_t height;
        const uint8_t *data;
        const uint8_t *mask;

        uint16_t size() const
        {
            return width * ((height + 7) / 8);
        }
    };

    enum class Size
    {
        SMALL,
        LARGE,
    };

    enum class Symbol
    {
        DOT,
        MINUS,
        PLUS,
        COLON,
        DEGREE,
        PERCENT,
        TEMPERATURE_ICON,
        HUMIDITY_ICON,
        LIGHTNESS_ICON,
        PRESSURE_ICON
    };

    enum class Letter
    {
        C,
    };

    namespace symbol
    {
        constexpr uint8_t dot16Data[8] = {
            0x00,
            0x00,
            0x00,
            0x00,
            0x00,
            0x30,
            0x30,
            0x00,
        };
        inline constexpr Rect dot16Rect = {
            .width = 4,
            .height = 16,
            .data = dot16Data,
            .mask = nullptr,
        };

        const uint8_t dot8Data[4] = {
            0x00,
            0x30,
            0x30,
            0x00,
        };
        inline constexpr Rect dot8Rect = {
            .width = 4,
            .height = 8,
            .data = dot8Data,
            .mask = nullptr,
        };

        constexpr uint8_t minus16Data[16] = {
            0x00,
            0x00,
            0x00,
            0x00,
            0x00,
            0x00,
            0x00,
            0x00,
            0x00,
            0x01,
            0x01,
            0x01,
            0x01,
            0x01,
            0x01,
            0x01,
        };
        inline constexpr Rect minus16Rect = {
            .width = 8,
            .height = 16,
            .data = minus16Data,
            .mask = nullptr,
        };

        constexpr uint8_t minus8Data[6] = {
            0x00,
            0x08,
            0x08,
            0x08,
            0x08,
            0x08,
        };
        inline constexpr Rect minus8Rect = {
            .width = 6,
            .height = 8,
            .data = minus8Data,
            .mask = nullptr,
        };

        constexpr uint8_t plus16Data[16] = {
            0x00,
            0x00,
            0x00,
            0xF0,
            0x00,
            0x00,
            0x00,
            0x00,
            0x01,
            0x01,
            0x01,
            0x1F,
            0x01,
            0x01,
            0x01,
            0x00,
        };
        inline constexpr Rect plus16Rect = {
            .width = 8,
            .height = 16,
            .data = plus16Data,
            .mask = nullptr,
        };

        constexpr uint8_t colon8Data[6] = {
            0x00,
            0x00,
            0x36,
            0x36,
            0x00,
            0x00,
        };
        inline constexpr Rect colon8Rect = {
            .width = 6,
            .height = 8,
            .data = colon8Data,
            .mask = nullptr,
        };

        constexpr uint8_t degree[4] = {
            0b00001100, 0b00010010, 0b00010010, 0b00001100};
        inline constexpr Rect degreeRect = {
            .width = 4,
            .height = 8,
            .data = degree,
            .mask = nullptr,
        };

        constexpr uint8_t percent16Data[16] = {
            0xF0,
            0x08,
            0xF0,
            0x00,
            0xE0,
            0x18,
            0x00,
            0x00,
            0x00,
            0x21,
            0x1C,
            0x03,
            0x1E,
            0x21,
            0x1E,
            0x00,
        };
        inline constexpr Rect percent16Rect = {
            .width = 8,
            .height = 16,
            .data = percent16Data,
            .mask = nullptr,
        };

        constexpr uint8_t temperatureIconData[14] = {
            0,
            0b11111110,
            0b00000001,
            0b11111001,
            0b00000001,
            0b11111110,
            0b01010100,
            0b00011110,
            0b00100001,
            0b00101100,
            0b00101111,
            0b00101100,
            0b00100001,
            0b00011110,
        };
        inline constexpr Rect temperatureIconRect = {
            .width = 7,
            .height = 16,
            .data = temperatureIconData,
            .mask = nullptr,
        };

        constexpr uint8_t humidityIconData[20] = {
            0,
            0b11100000,
            0b00010000,
            0b00001100,
            0b00000010,
            0b00000010,
            0b00001100,
            0b00010000,
            0b11100000,
            0,
            0b00000111,
            0b00011000,
            0b00100000,
            0b00100000,
            0b01000000,
            0b01001000,
            0b00101000,
            0b00100110,
            0b00011000,
            0b00000111,
        };
        inline constexpr Rect humidityIconRect = {
            .width = 10,
            .height = 16,
            .data = humidityIconData,
            .mask = nullptr,
        };

        constexpr uint8_t lightnessIconData[28] = {
            0b00100000,
            0b00100000,
            0b00000010,
            0b11100100,
            0b00010000,
            0b00001000,
            0b00001011,
            0b00001000,
            0b00001000,
            0b00010000,
            0b11100100,
            0b00000010,
            0b00100000,
            0b00100000,
            0,
            0,
            0,
            0b00000001,
            0b00000110,
            0b00111000,
            0b01010000,
            0b01010000,
            0b00111000,
            0b00000110,
            0b00000001,
            0,
            0,
            0,
        };
        constexpr Rect lightnessIconRect = {
            .width = 14,
            .height = 16,
            .data = lightnessIconData,
            .mask = nullptr,
        };

        constexpr uint8_t pressureIconData[] = {
            0,
            0b10000000,
            0,
            0,
            0b11111110,
            0,
            0,
            0b10000000,
            0,
            0b01000000,
            0b01000000,
            0b01000011,
            0b01000100,
            0b01001111,
            0b01000100,
            0b01000011,
            0b01000000,
            0b01000000,
        };
        inline constexpr Rect pressureIconRect = {
            .width = 9,
            .height = 16,
            .data = pressureIconData,
            .mask = nullptr,
        };

    } // symbol

    namespace digit
    {
        const uint8_t digits8x16[10][16] = {
            {0x00, 0xE0, 0x10, 0x08, 0x08, 0x10, 0xE0, 0x00, 0x00, 0x0F, 0x10, 0x20, 0x20, 0x10, 0x0F, 0x00}, // 0 16
            {0x00, 0x10, 0x10, 0xF8, 0x00, 0x00, 0x00, 0x00, 0x00, 0x20, 0x20, 0x3F, 0x20, 0x20, 0x00, 0x00}, // 1 17
            {0x00, 0x70, 0x08, 0x08, 0x08, 0x88, 0x70, 0x00, 0x00, 0x30, 0x28, 0x24, 0x22, 0x21, 0x30, 0x00}, // 2 18
            {0x00, 0x30, 0x08, 0x88, 0x88, 0x48, 0x30, 0x00, 0x00, 0x18, 0x20, 0x20, 0x20, 0x11, 0x0E, 0x00}, // 3 19
            {0x00, 0x00, 0xC0, 0x20, 0x10, 0xF8, 0x00, 0x00, 0x00, 0x07, 0x04, 0x24, 0x24, 0x3F, 0x24, 0x00}, // 4 20
            {0x00, 0xF8, 0x08, 0x88, 0x88, 0x08, 0x08, 0x00, 0x00, 0x19, 0x21, 0x20, 0x20, 0x11, 0x0E, 0x00}, // 5 21
            {0x00, 0xE0, 0x10, 0x88, 0x88, 0x18, 0x00, 0x00, 0x00, 0x0F, 0x11, 0x20, 0x20, 0x11, 0x0E, 0x00}, // 6 22
            {0x00, 0x38, 0x08, 0x08, 0xC8, 0x38, 0x08, 0x00, 0x00, 0x00, 0x00, 0x3F, 0x00, 0x00, 0x00, 0x00}, // 7 23
            {0x00, 0x70, 0x88, 0x08, 0x08, 0x88, 0x70, 0x00, 0x00, 0x1C, 0x22, 0x21, 0x21, 0x22, 0x1C, 0x00}, // 8 24
            {0x00, 0xE0, 0x10, 0x08, 0x08, 0x10, 0xE0, 0x00, 0x00, 0x00, 0x31, 0x22, 0x22, 0x11, 0x0F, 0x00}, // 9 25
        };

        const uint8_t digits6x8[10][8] = {
            {0x00, 0x3E, 0x51, 0x49, 0x45, 0x3E}, // 0
            {0x00, 0x00, 0x42, 0x7F, 0x40, 0x00}, // 1
            {0x00, 0x42, 0x61, 0x51, 0x49, 0x46}, // 2
            {0x00, 0x21, 0x41, 0x45, 0x4B, 0x31}, // 3
            {0x00, 0x18, 0x14, 0x12, 0x7F, 0x10}, // 4
            {0x00, 0x27, 0x45, 0x45, 0x45, 0x39}, // 5
            {0x00, 0x3C, 0x4A, 0x49, 0x49, 0x30}, // 6
            {0x00, 0x01, 0x71, 0x09, 0x05, 0x03}, // 7
            {0x00, 0x36, 0x49, 0x49, 0x49, 0x36}, // 8
            {0x00, 0x06, 0x49, 0x49, 0x29, 0x1E},
        };

    } // digit

    namespace font
    {
        // Шрифт 6x8 (колонковий формат: 6 байт на символ, біт 0 - верхній рядок).
        // Джерело: ssd1306xled_font6x8, (c) Neven Boyanov, Tinusaur Team, MIT License.
        // https://github.com/lexus2k/ssd1306/blob/master/src/ssd1306_fonts.c
        // Порядок: пробіл, цифри, літери нижнього регістру, '-', ':', '.', '/'
        constexpr uint8_t CHAR_WIDTH = 6;
        constexpr uint8_t CHAR_HEIGHT = 8;
        // Проміжок між символами - такий самий, як у текстових полях екрана.
        constexpr uint8_t GAP_WIDTH = 1;

        constexpr uint8_t chars6x8[][6] = {
    {0x00, 0x00, 0x00, 0x00, 0x00, 0x00}, // sp
    {0x00, 0x3E, 0x51, 0x49, 0x45, 0x3E}, // 0
    {0x00, 0x00, 0x42, 0x7F, 0x40, 0x00}, // 1
    {0x00, 0x42, 0x61, 0x51, 0x49, 0x46}, // 2
    {0x00, 0x21, 0x41, 0x45, 0x4B, 0x31}, // 3
    {0x00, 0x18, 0x14, 0x12, 0x7F, 0x10}, // 4
    {0x00, 0x27, 0x45, 0x45, 0x45, 0x39}, // 5
    {0x00, 0x3C, 0x4A, 0x49, 0x49, 0x30}, // 6
    {0x00, 0x01, 0x71, 0x09, 0x05, 0x03}, // 7
    {0x00, 0x36, 0x49, 0x49, 0x49, 0x36}, // 8
    {0x00, 0x06, 0x49, 0x49, 0x29, 0x1E}, // 9
    {0x00, 0x20, 0x54, 0x54, 0x54, 0x78}, // a
    {0x00, 0x7F, 0x48, 0x44, 0x44, 0x38}, // b
    {0x00, 0x38, 0x44, 0x44, 0x44, 0x20}, // c
    {0x00, 0x38, 0x44, 0x44, 0x48, 0x7F}, // d
    {0x00, 0x38, 0x54, 0x54, 0x54, 0x18}, // e
    {0x00, 0x08, 0x7E, 0x09, 0x01, 0x02}, // f
    {0x00, 0x18, 0xA4, 0xA4, 0xA4, 0x7C}, // g
    {0x00, 0x7F, 0x08, 0x04, 0x04, 0x78}, // h
    {0x00, 0x00, 0x44, 0x7D, 0x40, 0x00}, // i
    {0x00, 0x40, 0x80, 0x84, 0x7D, 0x00}, // j
    {0x00, 0x7F, 0x10, 0x28, 0x44, 0x00}, // k
    {0x00, 0x00, 0x41, 0x7F, 0x40, 0x00}, // l
    {0x00, 0x7C, 0x04, 0x18, 0x04, 0x78}, // m
    {0x00, 0x7C, 0x08, 0x04, 0x04, 0x78}, // n
    {0x00, 0x38, 0x44, 0x44, 0x44, 0x38}, // o
    {0x00, 0xFC, 0x24, 0x24, 0x24, 0x18}, // p
    {0x00, 0x18, 0x24, 0x24, 0x18, 0xFC}, // q
    {0x00, 0x7C, 0x08, 0x04, 0x04, 0x08}, // r
    {0x00, 0x48, 0x54, 0x54, 0x54, 0x20}, // s
    {0x00, 0x04, 0x3F, 0x44, 0x40, 0x20}, // t
    {0x00, 0x3C, 0x40, 0x40, 0x20, 0x7C}, // u
    {0x00, 0x1C, 0x20, 0x40, 0x20, 0x1C}, // v
    {0x00, 0x3C, 0x40, 0x30, 0x40, 0x3C}, // w
    {0x00, 0x44, 0x28, 0x10, 0x28, 0x44}, // x
    {0x00, 0x1C, 0xA0, 0xA0, 0xA0, 0x7C}, // y
    {0x00, 0x44, 0x64, 0x54, 0x4C, 0x44}, // z
    {0x00, 0x08, 0x08, 0x08, 0x08, 0x08}, // -
    {0x00, 0x00, 0x36, 0x36, 0x00, 0x00}, // :
    {0x00, 0x00, 0x60, 0x60, 0x00, 0x00}, // .
    {0x00, 0x20, 0x10, 0x08, 0x04, 0x02}, // /
        };

        // Індекс символу у chars6x8 або -1, якщо символу немає у шрифті.
        constexpr int8_t glyphIndex(char c)
        {
            if (c >= '0' && c <= '9')
            {
                return static_cast<int8_t>(1 + (c - '0'));
            }
            if (c >= 'a' && c <= 'z')
            {
                return static_cast<int8_t>(11 + (c - 'a'));
            }
            switch (c)
            {
            case ' ':
                return 0;
            case '-':
                return 37;
            case ':':
                return 38;
            case '.':
                return 39;
            case '/':
                return 40;
            default:
                return -1;
            }
        }
    } // font

    namespace letter
    {
        namespace upper
        {
            constexpr uint8_t c8x16[16] = {
                0xC0,
                0x30,
                0x08,
                0x08,
                0x08,
                0x08,
                0x38,
                0x00,
                0x07,
                0x18,
                0x20,
                0x20,
                0x20,
                0x10,
                0x08,
                0x00,
            };
            inline constexpr Rect cRect = {
                .width = 8,
                .height = 16,
                .data = c8x16,
                .mask = nullptr,
            };
        }

    } // letter
    inline Rect getDigitRect(uint8_t digit, Size size = Size::LARGE)
    {
        using namespace digit;
        while (digit > 9)
        {
            digit /= 10;
        }

        if (size == Size::SMALL)
        {
            return Rect{
                .width = 6,
                .height = 8,
                .data = digits6x8[digit],
                .mask = nullptr,
            };
        }
        else
        {
            return Rect{
                .width = 8,
                .height = 16,
                .data = digits8x16[digit],
                .mask = nullptr,
            };
        }
    }

    // Ширина тексту в пікселях: символ 6px + відступ 1px між символами.
    // Це ж ширина, яку займає такий самий текст у текстовому полі екрана.
    // constexpr - щоб можна було оголосити буфер під текст, наприклад:
    // uint8_t buf[symbols::getTextWidth("mm")];
    constexpr uint16_t getTextWidth(const char *text)
    {
        if (text == nullptr)
        {
            return 0;
        }

        size_t length = 0;
        while (text[length] != '\0')
        {
            ++length;
        }
        if (length == 0)
        {
            return 0;
        }

        using namespace font;
        const size_t step = CHAR_WIDTH + GAP_WIDTH;
        return static_cast<uint16_t>(length * step - GAP_WIDTH);
    }

    // Створює Rect зі статичним текстом. Шрифт - 6x8, між символами такий
    // самий відступ, як у текстових полях екрана (1px).
    // data повинна мати щонайменше getTextWidth(text) байт, де ширина тексту
    // в пікселях. Текст записується у data, тому буфер має жити доти, доки
    // Rect використовується.
    inline Rect getTextRect(uint8_t *data, const char *text)
    {
        if (data == nullptr || text == nullptr)
        {
            return {};
        }

        const size_t length = strlen(text);
        if (length == 0)
        {
            return {};
        }

        using namespace font;
        const size_t step = CHAR_WIDTH + GAP_WIDTH;
        const size_t textWidth = getTextWidth(text);
        if (textWidth == 0 || textWidth > 255)
        {
            log_.e("Text is too long!");
            return {};
        }

        // Прямокутник має висоту одного рядка (8px), тому data - це одна
        // сторінка: один байт на стовпець.
        memset(data, 0, textWidth);

        for (size_t i = 0; i < length; ++i)
        {
            const int8_t glyph = glyphIndex(text[i]);
            if (glyph < 0)
            {
                // Символу немає у шрифті - лишаємо порожнє місце.
                continue;
            }

            const size_t startCol = i * step;
            for (uint8_t col = 0; col < CHAR_WIDTH; ++col)
            {
                // Біт 0 у шрифті - верхній рядок, тому переносимо його без зсуву.
                data[startCol + col] = chars6x8[glyph][col];
            }
        }

        return Rect{
            .width = static_cast<uint8_t>(textWidth),
            .height = CHAR_HEIGHT,
            .data = data,
            .mask = nullptr,
        };
    }

    inline Rect getSymbolRect(Symbol symbol, Size size = Size::LARGE)
    {
        switch (symbol)
        {
        case Symbol::DOT:
            return size == Size::SMALL ? symbol::dot8Rect : symbol::dot16Rect;
        case Symbol::MINUS:
            return size == Size::SMALL ? symbol::minus8Rect : symbol::minus16Rect;
        case Symbol::PLUS:
            return symbol::plus16Rect;
        case Symbol::COLON:
            return symbol::colon8Rect;
        case Symbol::DEGREE:
            return symbol::degreeRect;
        case Symbol::PERCENT:
            return symbol::percent16Rect;
        case Symbol::TEMPERATURE_ICON:
            return symbol::temperatureIconRect;
        case Symbol::HUMIDITY_ICON:
            return symbol::humidityIconRect;
        case Symbol::LIGHTNESS_ICON:
            return symbol::lightnessIconRect;
        case Symbol::PRESSURE_ICON:
            return symbol::pressureIconRect;
        default:
            return {};
        }
    }

    inline Rect getLetterRect(Letter letter, Size size = Size::LARGE)
    {
        using namespace letter;
        switch (letter)
        {
        case Letter::C:
            return upper::cRect;
            default:
            return {};
        }
    }

    // Рамка товщиною 1px: контур прямокутника. Маска дорівнює контуру,
    // тому всередині рамки маска нульова і намальоване зображення не затирається.
    // data та mask повинні мати розмір width * ((height + 7) / 8) байт.
    inline Rect getFrameRect(uint8_t *data, uint8_t *mask, uint8_t width, uint8_t height)
    {
        const uint8_t pageCount = static_cast<uint8_t>((height + 7) / 8);
        for (uint8_t page = 0; page < pageCount; ++page)
        {
            for (uint8_t col = 0; col < width; ++col)
            {
                uint8_t pageMask = 0;
                for (uint8_t bit = 0; bit < 8; ++bit)
                {
                    const uint16_t row = static_cast<uint16_t>(page) * 8 + bit;
                    if (row >= height)
                    {
                        break;
                    }
                    const bool isVerticalSide = (col == 0 || col == width - 1);
                    const bool isHorizontalSide = (row == 0 || row == height - 1);
                    if (isVerticalSide || isHorizontalSide)
                    {
                        pageMask = static_cast<uint8_t>(pageMask | (1u << bit));
                    }
                }
                const size_t idx = static_cast<size_t>(page) * width + col;
                mask[idx] = pageMask;
                data[idx] = pageMask;
            }
        }

        return Rect{
            .width = width,
            .height = height,
            .data = data,
            .mask = mask,
        };
    }

    inline Rect getHLineRect(uint8_t *data, uint8_t width, uint8_t height, uint8_t topY)
    {
        uint8_t buffItem = helpers::maskLowOnes(height - 1) << topY;
        for (uint8_t i = 0; i < width; ++i)
        {
            data[i] = buffItem;
        }
        return Rect{
            .width = width,
            .height = 8,
            .data = data,
            .mask = data,
        };
    }

    inline Rect getVLineRect(uint8_t *data, uint8_t width, uint8_t height)
    {
        log_.i("== getVLineRect() ==");
        uint8_t lastPage = (height - 1) / 8;
        for (uint8_t page = 0; page <= lastPage; ++page)
        {
            log_.i("SYMBOLS", "page: %d", page);
            uint8_t buffItem;
            if (page == lastPage && height % 8 != 0)
            {
                buffItem = helpers::maskLowOnes(height % 8 - 1);
            }
            else
            {
                buffItem = 0b11111111;
            }
            log_.i("SYMBOLS", "buffItem: %d", buffItem);
            helpers::printBinary(buffItem, "buffItem");
            for (uint8_t col = 0; col < width; ++col)
            {
                data[col + page * width] = buffItem;
            }
        }

        return Rect{
            .width = width,
            .height = static_cast<uint8_t>((lastPage + 1) * 8),
            .data = data,
            .mask = data,
        };
    }

    inline Rect getVGapRect(uint8_t *data, uint8_t width, uint8_t height)
    {
        for (uint8_t i = 0; i < width; ++i)
        {
            for (uint8_t j = 0; j < height / 8; ++j)
            {
                data[i + j * width] = 0;
            }
        }
        return Rect{
            .width = width,
            .height = height,
            .data = data,
            .mask = nullptr,
        };
    }
}