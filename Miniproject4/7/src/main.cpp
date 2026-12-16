#include <Arduino.h>
#include <Wire.h>
#include "Bme280.h"
#include "Button.h"
#include "Config.h"
#include "Console.h"
#include "DinoGame.h"
#include "Display.h"
#include "Ds1307.h"
#include "Report.h"

static Ds1307 g_rtc(Wire, cfg::DS1307_ADDR);
static Bme280 g_bme(Wire, cfg::BME280_ADDR);
static ClockDisplay g_display(Wire, cfg::OLED_ADDR);
static Button g_button(cfg::PIN_BUTTON, cfg::BUTTON_LONG_MS, cfg::BUTTON_DEBOUNCE_MS);
static DinoGame g_game;

static DateTime g_now{2026, 2, 14, 6, 15, 33, 59};
static EnvData g_env;

enum class Mode { Clock, Game };
static Mode g_mode = Mode::Clock;

static uint32_t g_lastFrame = 0;
static uint32_t g_lastEnv = 0;
static uint32_t g_lastLog = 0;
static uint32_t g_lastGame = 0;
static bool g_bmeOk = false;

static Console g_console(Serial, Console::Handlers{onGet, onSet});

static void onGet(Print& out)
{
    // DS1307 працює максимум на 100 кГц; у грі шина швидша, тож на час читання знижуємо.
    // Перед наступним кадром гри U8g2 сам поверне 400 кГц.
    if (g_mode == Mode::Game) {
        Wire.setClock(cfg::I2C_FREQ_HZ);
    }

    DateTime dt;
    if (g_rtc.read(dt)) {
        g_now = dt;
    }

    char line[STATUS_LINE_MAX];
    formatStatus(line, sizeof line, g_now, g_env);
    out.println(line);
}

static bool onSet(const DateTime& dt)
{
    if (g_mode == Mode::Game) {
        Wire.setClock(cfg::I2C_FREQ_HZ);
    }
    if (!g_rtc.write(dt)) {
        return false;
    }
    g_now = dt;
    return true;
}

static void initI2C()
{
    Wire.setSDA(cfg::PIN_SDA);
    Wire.setSCL(cfg::PIN_SCL);
    Wire.begin();
    Wire.setClock(cfg::I2C_FREQ_HZ);
}

static bool initRtc()
{
    return g_rtc.begin();
}

static bool initDisplay()
{
    return g_display.begin();
}

static bool initBme()
{
    return g_bme.begin();
}

static bool readTime(DateTime& dt)
{
    return g_rtc.read(dt);
}

static bool readEnv(EnvData& env)
{
    return g_bme.read(env);
}

static void enterGame(uint32_t now)
{
    g_mode = Mode::Game;
    g_display.setBusClock(cfg::I2C_FREQ_GAME_HZ);  // швидше оновлення екрана
    g_game.reset();
    g_lastGame = now;
}

static void leaveGame()
{
    g_mode = Mode::Clock;
    g_display.setBusClock(cfg::I2C_FREQ_HZ);  // DS1307: максимум 100 кГц
    g_lastFrame = 0;                          // одразу перемалювати годинник
}

static void clockLoop(uint32_t now)
{
    if (g_bmeOk && now - g_lastEnv >= cfg::ENV_READ_MS) {
        g_lastEnv = now;
        readEnv(g_env);
    }

    if (now - g_lastFrame >= cfg::DISPLAY_REFRESH_MS) {
        g_lastFrame = now;

        DateTime dt;
        if (readTime(dt)) {
            g_now = dt;
        }

        // Підказка "Hold to play" зі смужкою з'являється, поки кнопку утримують
        const uint32_t held = g_button.heldMs();
        const float hold = (held >= cfg::HOLD_HINT_MS) ? (float)held / cfg::BUTTON_LONG_MS : 0.0f;

        g_display.render(g_now, g_env, now, hold);
    }

    if (g_console.streaming() && now - g_lastLog >= cfg::STREAM_PERIOD_MS) {
        g_lastLog = now;
        char line[STATUS_LINE_MAX];
        formatStatus(line, sizeof line, g_now, g_env);
        Serial.println(line);
    }
}

static void gameLoop(uint32_t now)
{
    // Події кнопки обробляємо в кожній ітерації, щоб не пропустити натискання між кадрами
    if (g_button.pressed()) {
        g_game.onPress();  // стрибок
    }
    if (g_button.shortPress()) {
        g_game.onTap();  // старт / рестарт
    }

    if (g_button.longPress() && g_game.canExit()) {
        leaveGame();
        return;
    }

    const uint32_t dt = now - g_lastGame;
    if (dt >= cfg::GAME_FRAME_MS) {
        g_lastGame = now;
        g_game.update(dt > cfg::MAX_FRAME_DT_MS ? cfg::MAX_FRAME_DT_MS : dt);  // клемп dt, щоб гра не "стрибнула" після затримки
        g_display.renderGame(g_game);
    }
}

void setup()
{
    Serial.begin(cfg::SERIAL_BAUD);
    g_button.begin();
    initI2C();

    if (!initDisplay()) {
        while (true) {
            delay(1000);
        }
    }
    if (!initRtc()) {
        g_display.showError("DS1307 not found");
        while (true) {
            delay(1000);
        }
    }

    g_bmeOk = initBme();
    g_console.begin();
}

void loop()
{
    const uint32_t now = millis();

    g_button.update(now);
    g_console.poll();

    if (g_mode == Mode::Clock) {
        if (g_button.longPress()) {
            enterGame(now);
            return;
        }
        clockLoop(now);
    }
    else {
        gameLoop(now);
    }
}