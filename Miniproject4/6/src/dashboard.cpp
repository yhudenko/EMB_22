#include "dashboard.hpp"
#include "config.hpp"
#include "symbols.hpp"

namespace dashboard
{
    namespace
    {
        inline logger::Logger log_{"DASHBOARD", logger::LogLevel::ERRORS};

        bool rgbSectionVisible = false;
        // Секцію щойно очистили - бари треба перемалювати примусово, бо кеш
        // барів не знає, що їх зтерто.
        bool redrawBars = false;

        // Останні значення секції meteo - потрібні, щоб відновити їх після
        // повернення з RGB-сегмента.
        int32_t lastTempIntPart_ = 0;
        uint16_t lastTempFracPart_ = 0;
        int32_t lastHumidIntPart_ = 0;
        uint16_t lastHumidFracPart_ = 0;
        int32_t lastPresIntPart_ = 0;
        // Стан доступності модуля: MODULE_AVAILABLE - модуль є,
        // MODULE_MISSING - модуля немає, MODULE_STATE_UNKNOWN - стан ще не
        // відомий (тоді перший виклик вважається зміною доступності).
        constexpr uint8_t MODULE_AVAILABLE = 1;
        constexpr uint8_t MODULE_MISSING = 0;
        constexpr uint8_t MODULE_STATE_UNKNOWN = 0xFF;

        // Стан доступності модуля meteo.
        uint8_t lastMeteoState_ = MODULE_STATE_UNKNOWN;
        // Стан доступності модуля світла.
        uint8_t lastLightState_ = MODULE_STATE_UNKNOWN;
        // Зона, яку займає секція дати (день, місяць, рік).
        // Цифри дати та роздільники малюються з startY = 2 і мають висоту 8,
        // тобто займають рядки 2..9.
        constexpr uint8_t DATE_SECTION_X = 0;
        constexpr uint8_t DATE_SECTION_WIDTH = 55;
        constexpr uint8_t DATE_SECTION_Y = 2;
        constexpr uint8_t DATE_SECTION_HEIGHT = 8;

        // Зона meteo: три рядки по 16px кожен (температура, вологість, тиск).
        // Текст "no meteo data" займає по одному слову в кожному рядку.
        constexpr uint8_t METEO_SECTION_X = 9;
        constexpr uint8_t METEO_SECTION_Y = 16;
        constexpr uint8_t METEO_SECTION_HEIGHT = 16;
        constexpr uint8_t METEO_SECTION_WIDTH = 50;

        // Одиниці вимірювання (шрифт 6x8, висота 8px).
        // "mm" - статичний текст праворуч від значення тиску.
        // "lux" - під значенням освітленості, по центру з ним.
        constexpr uint8_t PRESSURE_UNIT_X = 60;
        constexpr uint8_t PRESSURE_UNIT_Y = 54;
        constexpr uint8_t UNIT_Y = 56;
        constexpr uint8_t LIGHT_UNIT_X = 100;

        // Секція світла: значення (y=48..56) та одиниця вимірювання (y=56..64).
        // Обидва рядки центруються на LIGHT_UNIT_X.
        constexpr uint8_t LIGHT_SECTION_X = 100;
        constexpr uint8_t LIGHT_SECTION_Y = 48;

        // RGB-сегмент: займає зону meteo (x=0..73, три рядки по 16px).
        // Кожен рядок: підпис кольору зі значенням (8px) та рамка з баром (8px).
        // Підпис та рамка починаються з лівого краю зони.
        constexpr uint8_t RGB_SECTION_X = 0;
        constexpr uint8_t RGB_SECTION_WIDTH = 73;
        constexpr uint8_t RGB_SECTION_Y = 16;
        constexpr uint8_t RGB_ROW_HEIGHT = 16;
        // Рамка бару займає всю ширину зони meteo. Під час показу RGB-сегмента
        // секція meteo повністю стирається, тому рамка може проходити на місці
        // статики meteo (%, °C) без жодних побічових ефектів.
        constexpr uint8_t RGB_BAR_X = RGB_SECTION_X;
        constexpr uint8_t RGB_BAR_WIDTH = RGB_SECTION_WIDTH;
        constexpr uint8_t RGB_BAR_HEIGHT = 8;
        constexpr uint8_t RGB_BAR_Y_OFFSET = 8; // всередині рядка 16px
        // Відступи заливки від рамки: 1px зазор + 1px сама рамка.
        constexpr uint8_t RGB_BAR_INSET_LEFT = 2;
        constexpr uint8_t RGB_BAR_INSET_RIGHT = 2;
        constexpr uint8_t RGB_BAR_INSET_TOP = 2;
        constexpr uint8_t RGB_BAR_INSET_BOTTOM = 2;

        uint8_t pressureUnitData[symbols::getTextWidth("mm")];
        symbols::Rect pressureUnitRect = symbols::getTextRect(pressureUnitData, "mm");

        // Рамки барів RGB-сегмента. Маска = контур, тому всередині
        // заливка бару не затирає рамку.
        // Ширина обмежена зоною meteo-статики (іконки та одиниці вимірювання
        // у правій частині), щоб рамка не проходила поверх них.
        void createRgbGraphics(screen::ScreenHandler &handler)
        {
            using namespace symbols;

            // Буфер для однієї рамки: ширина * 1 сторінка (висота 8px).
            uint8_t frameData[RGB_BAR_WIDTH];
            uint8_t frameMask[RGB_BAR_WIDTH];

            for (uint8_t row = 0; row < 3; ++row)
            {
                const uint8_t barY = RGB_SECTION_Y + row * RGB_ROW_HEIGHT + RGB_BAR_Y_OFFSET;
                symbols::Rect frameRect = getFrameRect(frameData, frameMask, RGB_BAR_WIDTH, RGB_BAR_HEIGHT);
                handler.updateVirtualScreen(frameRect, RGB_BAR_X, barY);
            }
        }

        // Статична графіка секції meteo: іконки та одиниці вимірювання.
        void createMeteoGraphics(screen::ScreenHandler &handler)
        {
            using namespace symbols;

            handler.updateVirtualScreen(getSymbolRect(Symbol::TEMPERATURE_ICON), 1, 17);
            handler.updateVirtualScreen(getSymbolRect(Symbol::DEGREE), 60, 16);
            handler.updateVirtualScreen(getLetterRect(Letter::C), 65, 16);

            handler.updateVirtualScreen(getSymbolRect(Symbol::HUMIDITY_ICON), 0, 32);
            handler.updateVirtualScreen(getSymbolRect(Symbol::PERCENT), 63, 32);
            handler.updateVirtualScreen(getSymbolRect(Symbol::PRESSURE_ICON), 0, 48);

            handler.updateVirtualScreen(pressureUnitRect, PRESSURE_UNIT_X, PRESSURE_UNIT_Y);
        }

        // Статична графіка секції світла: іконка та лінії бару.
        void createLightGraphics(screen::ScreenHandler &handler)
        {
            using namespace symbols;

            handler.updateVirtualScreen(getSymbolRect(Symbol::LIGHTNESS_ICON), 95, 24);
            uint8_t vLineBuff[16];
            handler.updateVirtualScreen(getVLineRect(vLineBuff, 1, 48), 78, 16);
            uint8_t lightFrameData[36];
            uint8_t lightFrameMask[36];

            // handler.updateVirtualScreen(getVLineRect(vLineBuff, 1, 43), 120, 19);
            // handler.updateVirtualScreen(getVLineRect(vLineBuff, 1, 43), 125, 19);
            handler.updateVirtualScreen(getFrameRect(lightFrameData, lightFrameMask, 6, 44), 120, 17);
            uint8_t hLineBuff[10];
            for (uint8_t i = 0; i < 10; ++i)
            {
                hLineBuff[i] = 0b00100000;
            }
            symbols::Rect hLineRect = {
                .width = 10,
                .height = 8,
                .data = hLineBuff,
                .mask = hLineBuff,
            };
            handler.updateVirtualScreen(hLineRect, 118, 56);
        }

        // Статична графіка, спільна для обох секцій.
        void createCommonGraphics(screen::ScreenHandler &handler)
        {
            // Дата і час: роздільник та лінія під рядком.
            uint8_t dateTimeLineBuff[128];
            handler.updateVirtualScreen(symbols::getHLineRect(dateTimeLineBuff, 128, 1, 6), 0, 8);
        }

        void createStaticGraphics(screen::ScreenHandler &handler)
        {
            createMeteoGraphics(handler);
            createLightGraphics(handler);
            createCommonGraphics(handler);
        }

        // Роздільники дати: тире між днем, місяцем і роком.
        void createDateSeparators(screen::ScreenHandler &handler)
        {
            using namespace symbols;
            handler.updateVirtualScreen(getSymbolRect(Symbol::MINUS, Size::SMALL), 14, 2);
            handler.updateVirtualScreen(getSymbolRect(Symbol::MINUS, Size::SMALL), 34, 2);

            handler.updateVirtualScreen(getSymbolRect(Symbol::COLON, Size::SMALL), 89, 2);
            handler.updateVirtualScreen(getSymbolRect(Symbol::COLON, Size::SMALL), 109, 2);
        }
    } // namespace

    Handles init(screen::ScreenHandler &handler)
    {
        Handles handles{};

        createStaticGraphics(handler);

        screen::ValueFieldConfig valueConfig = {
            .startX = 55,
            .startY = 16,
            .showDecimals = true,
            .showSign = true,
            .decimalPlaces = meteoConfig::tempDecimalPlaces,
            .maxWidth = 0,
            .gapWidth = 1,
            .direction = screen::DirectionFromX::LEFT,
            .size = symbols::Size::LARGE,
        };
        handles.temp = handler.createValueField(valueConfig);

        valueConfig.startY = 32;
        valueConfig.showSign = false;
        handles.humid = handler.createValueField(valueConfig);

        valueConfig.startY = 48;
        valueConfig.showDecimals = false;
        handles.pres = handler.createValueField(valueConfig);

        // Текстові поля для індикації відсутності модуля meteo.
        // Кожне слово вирівнюється по вертикалі у своїй зоні 16px, щоб
        // слова стояли ближче один до одного.
        screen::TextFieldConfig meteoTextConfig = {
            .startX = METEO_SECTION_X,
            .startY = METEO_SECTION_Y,
            .maxWidth = 0,
            .gapWidth = 1,
            .zoneHeight = METEO_SECTION_HEIGHT,
            .zoneWidth = METEO_SECTION_WIDTH,
            .direction = screen::DirectionFromX::CENTER,
            .verticalAlign = screen::VerticalAlign::BOTTOM,
        };
        handles.noMeteo = handler.createTextField(meteoTextConfig);

        meteoTextConfig.startY = METEO_SECTION_Y + METEO_SECTION_HEIGHT;
        meteoTextConfig.verticalAlign = screen::VerticalAlign::CENTER;
        handles.meteoWord = handler.createTextField(meteoTextConfig);

        meteoTextConfig.startY = METEO_SECTION_Y + 2 * METEO_SECTION_HEIGHT;
        meteoTextConfig.verticalAlign = screen::VerticalAlign::TOP;
        handles.meteoData = handler.createTextField(meteoTextConfig);

        valueConfig.startX = 100;
        valueConfig.direction = screen::DirectionFromX::CENTER;
        valueConfig.size = symbols::Size::SMALL;
        handles.light = handler.createValueField(valueConfig);

        // Одиниця вимірювання освітленості. Одиниця тиску ("mm") - статична,
        // вона малюється разом з іншою статичною графікою секції meteo.
        screen::TextFieldConfig unitConfig = {
            .startX = LIGHT_UNIT_X,
            .startY = UNIT_Y,
            .maxWidth = 0,
            .gapWidth = 1,
            .zoneHeight = symbols::font::CHAR_HEIGHT,
            .zoneWidth = 0,
            .direction = screen::DirectionFromX::CENTER,
            .verticalAlign = screen::VerticalAlign::TOP,
        };
        handles.lightUnit = handler.createTextField(unitConfig);
        handler.updateTextField(handles.lightUnit, "lux");

        // Текстові поля секції світла: "no" замість значення,
        // "data" замість одиниці вимірювання.
        screen::TextFieldConfig lightTextConfig = {
            .startX = LIGHT_SECTION_X,
            .startY = LIGHT_SECTION_Y,
            .maxWidth = 0,
            .gapWidth = 1,
            .zoneHeight = symbols::font::CHAR_HEIGHT,
            .zoneWidth = 0,
            .direction = screen::DirectionFromX::CENTER,
            .verticalAlign = screen::VerticalAlign::TOP,
        };
        handles.noLight = handler.createTextField(lightTextConfig);

        lightTextConfig.startY = LIGHT_SECTION_Y + symbols::font::CHAR_HEIGHT;
        handles.lightData = handler.createTextField(lightTextConfig);

        screen::ValueBarConfig barConfig = {
            .startX = 122,
            .startY = 60,
            .width = 2,
            .height = 42,
            .minValue = 0,
            .maxValue = 100000,
            .direction = screen::BarDirection::UP,
            .scale = screen::BarScale::LOGARITHMIC,
        };
        handles.lightBar = handler.createValueBar(barConfig);

        // RGB-сегмент: підписи зі значеннями та горизонтальні бари.
        // Підпис займає перші рядки, бар - решту ширини зони.
        screen::TextFieldConfig rgbLabelConfig = {
            .startX = RGB_SECTION_X,
            .startY = RGB_SECTION_Y,
            .maxWidth = 0,
            .gapWidth = 1,
            .zoneHeight = symbols::font::CHAR_HEIGHT,
            .zoneWidth = 0,
            // Підпис починається з лівого краю зони, тому напрямок RIGHT.
            .direction = screen::DirectionFromX::RIGHT,
            .verticalAlign = screen::VerticalAlign::TOP,
        };
        handles.redLabel = handler.createTextField(rgbLabelConfig);

        rgbLabelConfig.startY = RGB_SECTION_Y + RGB_ROW_HEIGHT;
        handles.greenLabel = handler.createTextField(rgbLabelConfig);

        rgbLabelConfig.startY = RGB_SECTION_Y + 2 * RGB_ROW_HEIGHT;
        handles.blueLabel = handler.createTextField(rgbLabelConfig);

        // Горизонтальні бари: довжина - width, товщина - height.
        // Заливка малюється всередині рамки з відступом 1px, щоб не стирати її.
        screen::ValueBarConfig rgbBarConfig = {
            .startX = RGB_BAR_X + RGB_BAR_INSET_LEFT,
            .startY = RGB_SECTION_Y + RGB_BAR_Y_OFFSET + RGB_BAR_INSET_TOP,
            .width = RGB_BAR_WIDTH - RGB_BAR_INSET_LEFT - RGB_BAR_INSET_RIGHT,
            .height = RGB_BAR_HEIGHT - RGB_BAR_INSET_TOP - RGB_BAR_INSET_BOTTOM,
            .minValue = 0,
            .maxValue = 255,
            .direction = screen::BarDirection::RIGHT,
            .scale = screen::BarScale::LINEAR,
        };
        handles.redBar = handler.createValueBar(rgbBarConfig);

        rgbBarConfig.startY = RGB_SECTION_Y + RGB_ROW_HEIGHT + RGB_BAR_Y_OFFSET + RGB_BAR_INSET_TOP;
        handles.greenBar = handler.createValueBar(rgbBarConfig);

        rgbBarConfig.startY = RGB_SECTION_Y + 2 * RGB_ROW_HEIGHT + RGB_BAR_Y_OFFSET + RGB_BAR_INSET_TOP;
        handles.blueBar = handler.createValueBar(rgbBarConfig);

        screen::ValueFieldConfig dateTimeValueConfig = {
            .startX = 0,
            .startY = 2,
            .showDecimals = false,
            .showSign = false,
            .decimalPlaces = 0,
            .intDigits = 2,
            .maxWidth = 0,
            .gapWidth = 1,
            .direction = screen::DirectionFromX::RIGHT,
            .size = symbols::Size::SMALL,
        };
        handles.day = handler.createValueField(dateTimeValueConfig);
        dateTimeValueConfig.startX = 20;
        handles.month = handler.createValueField(dateTimeValueConfig);
        dateTimeValueConfig.startX = 40;
        handles.year = handler.createValueField(dateTimeValueConfig);

        screen::TextFieldConfig noRtcConfig = {
            .startX = DATE_SECTION_X,
            .startY = DATE_SECTION_Y,
            .maxWidth = 0,
            .gapWidth = 1,
            // Текст починається з лівого краю зони дати, тому напрямок RIGHT.
            .direction = screen::DirectionFromX::RIGHT,
        };
        handles.noRtc = handler.createTextField(noRtcConfig);

        dateTimeValueConfig.startX = 75;
        handles.hours = handler.createValueField(dateTimeValueConfig);
        dateTimeValueConfig.startX = 95;
        handles.minutes = handler.createValueField(dateTimeValueConfig);
        dateTimeValueConfig.startX = 115;
        handles.seconds = handler.createValueField(dateTimeValueConfig);

        // Перевіряємо, що всі поля та бари створились: інакше відсутність
        // модуля просто не буде показана на екрані.
        const screen::ValueHandle textHandles[] = {
            handles.noMeteo,
            handles.meteoWord,
            handles.meteoData,
            handles.lightUnit,
            handles.noLight,
            handles.lightData,
            handles.redLabel,
            handles.greenLabel,
            handles.blueLabel,
            handles.noRtc,
        };
        for (const screen::ValueHandle handle : textHandles)
        {
            if (handle == screen::NOT_SET)
            {
                log_.e("Not enough text field slots!");
            }
        }

        const screen::ValueHandle barHandles[] = {
            handles.redBar,
            handles.greenBar,
            handles.blueBar,
            handles.lightBar,
        };
        for (const screen::ValueHandle handle : barHandles)
        {
            if (handle == screen::NOT_SET)
            {
                log_.e("Not enough bar slots!");
            }
        }

        return handles;
    }

    void updateDateSection(screen::ScreenHandler &handler, Handles &handles,
                           uint8_t day, uint8_t month, uint8_t year, bool rtcAvailable)
    {
        // Порядок важливий: спершу очищаємо зону, потім малюємо вміст.
        // Текстове поле "no rtc" очищає власну ширину, тому дата має бути
        // намальована після нього, а не до.
        if (!rtcAvailable)
        {
            // Стираємо всю дату разом з роздільниками і показуємо повідомлення.
            handler.clearRegion(DATE_SECTION_X, DATE_SECTION_Y, DATE_SECTION_WIDTH, DATE_SECTION_HEIGHT);
            handler.updateTextField(handles.noRtc, "no rtc");
            return;
        }

        // RTC знову доступний: прибираємо повідомлення і повертаємо дату.
        handler.updateTextField(handles.noRtc, "");
        createDateSeparators(handler);
        handler.updateValueField(handles.day, day, 0, true);
        handler.updateValueField(handles.month, month, 0, true);
        handler.updateValueField(handles.year, year, 0, true);
    }

    void updateMeteoSection(screen::ScreenHandler &handler, Handles &handles,
                            int32_t tempIntPart, uint16_t tempFracPart,
                            int32_t humidIntPart, uint16_t humidFracPart,
                            int32_t presIntPart, bool meteoAvailable)
    {
        // Чи змінилась доступність модуля. Якщо так, секцію треба
        // перемалювати навіть тоді, коли самі числа не змінились: після
        // відсутності модуля поля були стерті, а кеш screen-поля пам'ятає
        // старе значення і тому нічого б не намалював.
        const uint8_t meteoState = meteoAvailable ? MODULE_AVAILABLE : MODULE_MISSING;
        const bool availabilityChanged = (meteoState != lastMeteoState_);

        // Запам'ятовуємо значення, щоб їх можна було відновити після
        // повернення з RGB-сегмента.
        lastTempIntPart_ = tempIntPart;
        lastTempFracPart_ = tempFracPart;
        lastHumidIntPart_ = humidIntPart;
        lastHumidFracPart_ = humidFracPart;
        lastPresIntPart_ = presIntPart;
        lastMeteoState_ = meteoState;

        // Поки показується RGB-сегмент, секцію meteo не чіпаємо - інакше
        // метео-значення намалюються поверх нього. Значення вже збережені
        // вище, тож секція відновиться з ними, коли RGB зникне.
        if (rgbSectionVisible)
        {
            return;
        }

        // Поки доступність не змінюється, повідомлення про відсутність модуля
        // не чіпаємо: воно вже на екрані. Без цієї перевірки clearValueField()
        // стирав би повідомлення щоразу, а updateTextField() нічого б не
        // малював натомість - текст зник би.
        if (!meteoAvailable)
        {
            if (availabilityChanged)
            {
                // Очищаємо тільки намальовані значення, щоб не зачепити іконки
                // та одиниці вимірювання поруч.
                handler.clearValueField(handles.temp);
                handler.clearValueField(handles.humid);
                handler.clearValueField(handles.pres);
                handler.updateTextField(handles.noMeteo, "no");
                handler.updateTextField(handles.meteoWord, "meteo");
                handler.updateTextField(handles.meteoData, "data");
            }
            return;
        }

        // Модуль доступний. Прибираємо повідомлення (якщо воно було) та
        // повертаємо значення.
        handler.updateTextField(handles.noMeteo, "");
        handler.updateTextField(handles.meteoWord, "");
        handler.updateTextField(handles.meteoData, "");
        // force - лише якщо змінилась доступність: інакше перемальовувати
        // нічого не треба, updateValueField() сам нічого не робить, коли
        // значення не змінилось. Після відсутності модуля поля стерті, тому
        // у цьому випадку малюємо примусово.
        handler.updateValueField(handles.temp, tempIntPart, tempFracPart, availabilityChanged);
        handler.updateValueField(handles.humid, humidIntPart, humidFracPart, availabilityChanged);
        handler.updateValueField(handles.pres, presIntPart, 0, availabilityChanged);
    }

    void showRgbSection(screen::ScreenHandler &handler, Handles &handles,
                        uint8_t red, uint8_t green, uint8_t blue)
    {
        if (!rgbSectionVisible)
        {
            // Спочатку прибираємо елементи секції meteo. Їхнє очищення стирає
            // центровану частину зони, тому це має бути до малювання RGB.
            handler.updateTextField(handles.noMeteo, "");
            handler.updateTextField(handles.meteoWord, "");
            handler.updateTextField(handles.meteoData, "");

            // Ховаємо секцію meteo: стираємо її зону та малюємо RGB-статику.
            handler.clearRegion(RGB_SECTION_X, RGB_SECTION_Y, RGB_SECTION_WIDTH, RGB_ROW_HEIGHT * 3);
            createRgbGraphics(handler);
            rgbSectionVisible = true;

            // Секція щойно очищена, тому бари треба перемалювати примусово -
            // інакше кеш барів не знатиме, що їх зтерто.
            redrawBars = true;
        }

        char label[8];
        snprintf(label, sizeof(label), "r: %u", red);
        handler.updateTextField(handles.redLabel, label, redrawBars);
        snprintf(label, sizeof(label), "g: %u", green);
        handler.updateTextField(handles.greenLabel, label, redrawBars);
        snprintf(label, sizeof(label), "b: %u", blue);
        handler.updateTextField(handles.blueLabel, label, redrawBars);

        handler.updateValueBar(handles.redBar, red, redrawBars);
        handler.updateValueBar(handles.greenBar, green, redrawBars);
        handler.updateValueBar(handles.blueBar, blue, redrawBars);
        redrawBars = false;
    }

    void showMeteoSection(screen::ScreenHandler &handler, Handles &handles)
    {
        if (!rgbSectionVisible)
        {
            return;
        }

        // Ховаємо RGB-сегмент та повертаємо секцію meteo.
        handler.clearRegion(RGB_SECTION_X, RGB_SECTION_Y, RGB_SECTION_WIDTH, RGB_ROW_HEIGHT * 3);
        createMeteoGraphics(handler);
        rgbSectionVisible = false;

        // Відновлюємо метео-значення, які були під RGB-сегментом.
        // force = true: зону щойно стерто, тому значення треба намалювати
        // знову, навіть якщо воно не змінилось.
        if (lastMeteoState_ == MODULE_AVAILABLE)
        {
            handler.updateValueField(handles.temp, lastTempIntPart_, lastTempFracPart_, true);
            handler.updateValueField(handles.humid, lastHumidIntPart_, lastHumidFracPart_, true);
            handler.updateValueField(handles.pres, lastPresIntPart_, 0, true);
        }
        else
        {
            handler.updateTextField(handles.noMeteo, "no", true);
            handler.updateTextField(handles.meteoWord, "meteo", true);
            handler.updateTextField(handles.meteoData, "data", true);
        }
    }

    bool isRgbSectionVisible()
    {
        return rgbSectionVisible;
    }

    void updateLightSection(screen::ScreenHandler &handler, Handles &handles,
                            uint32_t lightValue, bool lightAvailable)
    {
        // Чи змінилась доступність модуля. Якщо так, значення треба
        // перемалювати навіть тоді, коли саме число не змінилось: після
        // відсутності модуля поле було стерте, а кеш screen-поля пам'ятає
        // старе значення і тому нічого б не намалював.
        const uint8_t lightState = lightAvailable ? MODULE_AVAILABLE : MODULE_MISSING;
        const bool availabilityChanged = (lightState != lastLightState_);
        lastLightState_ = lightState;

        if (!lightAvailable)
        {
            // Поки доступність не змінюється, повідомлення не чіпаємо: воно
            // вже на екрані. Без цієї перевірки clearValueField() стирав би
            // повідомлення щоразу, а updateTextField() нічого б не малював
            // натомість - текст зник би.
            if (availabilityChanged)
            {
                // Очищаємо тільки намальоване значення, щоб не зачепити статичні
                // лінії бару поруч.
                handler.clearValueField(handles.light);
                handler.updateTextField(handles.noLight, "no");
                // "lux" і "data" займають той самий рядок, тому одиницю вимірювання
                // прибираємо першою - інакше її очищення з'їсть частину "data".
                handler.updateTextField(handles.lightUnit, "");
                handler.updateTextField(handles.lightData, "data");
                // Без даних бар порожній.
                handler.updateValueBar(handles.lightBar, 0);
            }
            return;
        }
        // Модуль доступний. Прибираємо повідомлення (якщо воно було) та
        // повертаємо значення.
        handler.updateTextField(handles.noLight, "");
        // "data" та "lux" займають той самий рядок: спершу прибираємо "data",
        // інакше очищення "lux" з'їсть його залишки.
        handler.updateTextField(handles.lightData, "");
        handler.updateTextField(handles.lightUnit, "lux");
        // force - лише якщо змінилась доступність: інакше перемальовувати
        // нічого не треба, updateValueField() сам нічого не робить, коли
        // значення не змінилось. Після відсутності модуля поле стерте, тому
        // у цьому випадку малюємо примусово.
        handler.updateValueField(handles.light, static_cast<int32_t>(lightValue), 0, availabilityChanged);
        handler.updateValueBar(handles.lightBar, lightValue);
    }
} // namespace dashboard
