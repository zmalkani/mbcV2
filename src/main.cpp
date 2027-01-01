#include "BikeBluetooth.h"
#include <Arduino.h>
#include <TFT_eSPI.h>
#include <XPT2046_Touchscreen.h>
#include "Workout.h"

constexpr int cadencePin = 22, wheelPin = 27;
TFT_eSPI lcd;
TFT_eSprite tile(&lcd);
SPIClass touchBus(VSPI);
XPT2046_Touchscreen touch(33);
Workout workout;
Csc csc;
BikeBluetooth bluetooth;
portMUX_TYPE guard = portMUX_INITIALIZER_UNLOCKED;

// Keep the original 10 ms sampling loop independent of SPI drawing.
void sampleSensors(void *) {
    TickType_t tick = xTaskGetTickCount();
    for (;;) {
        portENTER_CRITICAL(&guard);
        const bool cadence = digitalRead(cadencePin) == LOW;
        const bool wheel = digitalRead(wheelPin) == LOW;
        const auto now = millis();
        workout.sample(cadence, wheel, now);
        csc.sample(cadence, wheel, now);
        portEXIT_CRITICAL(&guard);
        vTaskDelayUntil(&tick, pdMS_TO_TICKS(10));
    }
}

enum class Page { Data, Graph, Menu, Entry };
Page page = Page::Data;
Goal editing;
uint32_t digits = 0;
constexpr int topKeys = 222, bottomKeys = 270;

String clockText(unsigned sec) {
    char text[16];
    snprintf(text, sizeof text, "%02u:%02u", sec / 60, sec % 60);
    return text;
}

String lengthText(float meters) {
    return meters >= 1000 ? String(meters / 1000, 2) + " km" : String(int(meters)) + " m";
}

void key(int x, int y, int w, String label, bool dark = false) {
    lcd.fillRoundRect(x, y, w, 42, 7, dark ? TFT_BLACK : TFT_WHITE);
    lcd.drawRoundRect(x, y, w, 42, 7, TFT_BLACK);
    lcd.setTextColor(dark ? TFT_WHITE : TFT_BLACK);
    lcd.drawString(label, x + w / 2, y + 21, 2);
}

void row(int i, String name, String detail, String number) {
    tile.fillSprite(TFT_WHITE);
    tile.setTextDatum(ML_DATUM);
    tile.drawString(name, 7, 13, 2);
    tile.drawString(detail, 7, 34, 2);
    tile.setTextDatum(MR_DATUM);
    int width = 222 - max(tile.textWidth(name, 2), tile.textWidth(detail, 2));
    int font = tile.textWidth(number, 6) <= width ? 6 : 4;
    tile.drawString(number, 233, 24, font);
    tile.pushSprite(0, 26 + i * 49, 0, 0, 240, 48);
}

void plot(const Workout &w, bool cadence, int y) {
    const History &h = w.history;
    auto reading = [&](unsigned i) -> float {
        return cadence ? h.points[i].crank : h.points[i].wheel * Ride::circumference * .06f;
    };
    int ceiling = cadence ? 120 : 40;
    for (unsigned i = 0; i < h.count; ++i)
        while (reading(i) > ceiling)
            ceiling += 20;

    tile.fillSprite(TFT_WHITE);
    tile.setTextDatum(ML_DATUM);
    tile.drawString(cadence ? "Cadence   rpm" : "Speed   km/h", 7, 14, 2);
    tile.setTextDatum(MR_DATUM);
    tile.drawString(cadence ? String(w.ride.crank.rpm) : String(w.ride.kmh(), 1), 233, 14, 4);
    tile.drawString(String(ceiling), 31, 38, 2);

    tile.drawString("0", 31, 68, 2);
    tile.setTextDatum(ML_DATUM);
    tile.drawString(clockText(h.origin), 34, 87, 2);
    tile.setTextDatum(MC_DATUM);
    tile.drawString(clockText(h.origin + 60), 134, 87, 2);
    tile.setTextDatum(MR_DATUM);
    tile.drawString(clockText(h.origin + 120), 236, 87, 2);

    for (int i = 0; i <= 2; ++i)
        tile.drawFastHLine(35, 32 + i * 20, 199, TFT_LIGHTGREY);
    tile.drawFastVLine(134, 32, 41, TFT_LIGHTGREY);
    int px = 35, py = 0;
    for (unsigned i = 0; i < h.count; ++i) {
        int x = 35 + (i + 1) * 198 / 120, pos = 72 - int(40 * reading(i) / ceiling);
        if (!i)
            py = pos;
        tile.drawLine(px, py, x, pos, TFT_BLACK);
        tile.drawLine(px, py - 1, x, pos - 1, TFT_BLACK);
        px = x;
        py = pos;
    }
    tile.pushSprite(0, y);
}

bool displayedFinished = false;

void dashboard(const Workout &w, bool redraw, bool linked) {
    const Ride &r = w.ride;
    static unsigned lastSecond = 0;
    const unsigned sec = r.elapsed / 1000;
    const bool timed = w.goal == Goal::Time, dist = w.goal == Goal::Distance;
    const unsigned remaining = timed && sec < w.target ? w.target - sec : 0;
    const float left = dist && w.distance() < w.target ? w.target - w.distance() : 0;
    if (redraw) {
        lcd.fillScreen(TFT_WHITE);
        lcd.setTextColor(TFT_BLACK);
        lcd.drawString("MBC", 24, 12, 2);
        lcd.drawString(linked ? "BLE connected" : "BLE ready", 106, 12, 2);
        lcd.drawString(w.finished  ? "DONE"
                       : r.paused  ? "PAUSED"
                       : r.running ? "RUNNING"
                                   : "READY",
                       201, 12, 2);
        lcd.drawFastHLine(7, 24, 226, TFT_BLACK);
        if (page == Page::Data)
            for (int i = 1; i < 4; ++i)
                lcd.drawFastHLine(7, 25 + i * 49, 226, TFT_LIGHTGREY);
        key(124, topKeys, 108, page == Page::Data ? "Graph" : "Data");
        key(8, bottomKeys, 108, w.finished ? "Reset" : r.running ? "Stop" : "Start", true);
        if (r.running)
            key(124, bottomKeys, 108, r.paused ? "Resume" : "Pause");
        else
            key(124, bottomKeys, 108, w.finished ? "Repeat" : "Workout");
    }
    if (redraw || lastSecond != sec || dist) {
        String status = timed  ? clockText(remaining) + " left"
                        : dist ? String(int(ceilf(left))) + " m left"
                               : "Just Ride";
        tile.fillSprite(TFT_WHITE);
        tile.setTextDatum(MC_DATUM);
        tile.drawString(status, 57, 11, 2);
        tile.drawString(timed  ? "Single time"
                        : dist ? "Single distance"
                               : clockText(sec),
                        57, 30, 2);
        tile.pushSprite(5, topKeys, 0, 0, 114, 42);
    }
    if (page == Page::Data) {
        row(0, "Cadence rpm", "Avg " + String(w.avgCadence(), 0), String(r.crank.rpm));
        row(1, "Speed km/h", "Avg " + String(w.avgSpeed(), 1), String(r.kmh(), 1));
        float meters = (dist || timed) && !r.running && !w.finished ? 0 : r.meters;
        row(2, "Distance", meters >= 1000 ? "km" : "m",
            meters >= 1000 ? String(meters / 1000, 2) : String(int(meters)));
        row(3, "Time", "min:sec", clockText(sec));
    } else if (redraw || lastSecond != sec || (!r.running && !w.finished)) {
        plot(w, true, 26);
        plot(w, false, 123);
    }
    lastSecond = sec;
}

uint32_t entryValue() {
    if (editing == Goal::Distance)
        return digits;
    return digits % 100 < 60 ? digits / 100 * 60 + digits % 100 : 0;
}

void configuration(bool redraw) {
    if (redraw)
        lcd.fillScreen(TFT_WHITE);
    lcd.setTextColor(TFT_BLACK);
    if (page == Page::Menu) {
        lcd.drawString("Workout", 120, 40, 4);
        const char *names[] = {"Just Ride", "Single time", "Single distance", "Cancel"};
        for (int i = 0; i < 4; ++i)
            key(12, 76 + i * 58, 216, names[i], i == 0);
        return;
    }
    lcd.drawString(editing == Goal::Time ? "Time   (minutes : seconds)" : "Distance   (meters)",
                   120, 16, 2);
    String value = String(digits);
    if (editing == Goal::Time) {
        char text[16];
        snprintf(text, sizeof text, "%02u:%02u", unsigned(digits / 100), unsigned(digits % 100));
        value = text;
    }
    lcd.fillRect(0, 30, 240, 42, TFT_WHITE);
    lcd.drawString(value, 120, 50, 4);
    if (redraw)
        for (int i = 0; i < 12; ++i)
            key(6 + 77 * (i % 3), 76 + 48 * (i / 3), 72,
                i == 9    ? String("Back")
                : i == 11 ? String("Delete")
                          : String(i == 10 ? 0 : i + 1));
    key(6, bottomKeys, 228, entryValue() ? "Set workout" : "Enter a valid target",
        entryValue() != 0);
}

void selectGoal(Goal goal, uint32_t target) {
    portENTER_CRITICAL(&guard);
    workout.goal = goal;
    workout.target = target;
    portEXIT_CRITICAL(&guard);
    page = Page::Data;
}

bool tap(int x, int y) {
    if (page == Page::Menu) {
        if (x < 12 || x >= 228 || y < 76 || (y - 76) % 58 >= 42)
            return false;
        int i = (y - 76) / 58;
        if (i == 0)
            selectGoal(Goal::Free, 0);
        else if (i == 3)
            page = Page::Data;
        else {
            editing = i == 1 ? Goal::Time : Goal::Distance;
            digits = 0;
            page = Page::Entry;
        }
        return true;
    }
    if (page == Page::Entry) {
        if (x < 6 || x >= 234 || y < 76)
            return false;
        if (y >= bottomKeys && y < bottomKeys + 42 && entryValue())
            selectGoal(editing, entryValue());
        else if (y < 268 && (y - 76) % 48 < 42 && (x - 6) % 77 < 72) {
            int i = (y - 76) / 48 * 3 + (x - 6) / 77;
            if (i == 9)
                page = Page::Menu;
            else if (i == 11)
                digits /= 10;
            else if (digits < 10000)
                digits = digits * 10 + (i == 10 ? 0 : i + 1);
        }
        return true;
    }
    const bool right = x >= 124 && x < 232;
    if (right && y >= topKeys && y < topKeys + 42) {
        page = page == Page::Graph ? Page::Data : Page::Graph;
        return true;
    }
    if (y < bottomKeys || y >= bottomKeys + 42 || (!right && (x < 8 || x >= 116)))
        return false;
    portENTER_CRITICAL(&guard);
    // A finish can occur between drawing Stop and receiving the tap.
    if (workout.finished != displayedFinished) {
        portEXIT_CRITICAL(&guard);
        return true;
    }
    const auto now = millis();
    if (!right)
        workout.startStop(now);
    else if (workout.ride.running)
        workout.ride.togglePause(now);
    else if (workout.finished) {
        workout.reset();
        workout.startStop(now);
    } else
        page = Page::Menu;
    portEXIT_CRITICAL(&guard);
    return true;
}

bool handleTouch() {
    static bool held = false;
    static uint32_t lastContact = 0;
    const uint32_t now = millis();
    if (!touch.touched()) {
        if (now - lastContact >= 100)
            held = false;
        return false;
    }
    lastContact = now;
    if (held)
        return false;
    held = true;
    TS_Point p = touch.getPoint();
    const int x = map(p.x, 295, 3855, 0, 239);
    const int y = map(p.y, 200, 3800, 0, 319);
    return tap(x, y);
}

void setup() {
    pinMode(cadencePin, INPUT_PULLUP);
    pinMode(wheelPin, INPUT_PULLUP);
    lcd.init();
    lcd.setRotation(0);
    lcd.fillScreen(TFT_WHITE);
    pinMode(21, OUTPUT);
    digitalWrite(21, HIGH);
    lcd.setTextDatum(MC_DATUM);
    lcd.setTextColor(TFT_BLACK);
    lcd.drawString("MBC", 120, 160, 4);
#ifdef MBC_DEVKIT
    touchBus.begin(25, 34, 32, 33);
#else
    touchBus.begin(25, 39, 32, 33);
#endif
    touch.begin(touchBus);
    touch.setRotation(0);
    tile.setColorDepth(8);
    tile.createSprite(240, 96);
    tile.setTextDatum(MR_DATUM);
    tile.setTextColor(TFT_BLACK, TFT_WHITE);
    delay(2500);
    lcd.fillScreen(TFT_WHITE);
    lcd.drawString("V7 Software", 120, 142, 4);
#ifdef MBC_DEVKIT
    lcd.drawString("ESP32 DevKit", 120, 176, 2);
#else
    lcd.drawString("ESP32 CYD 2432S028R", 120, 176, 2);
#endif
    delay(2000);
    bluetooth.begin();
    lcd.fillScreen(TFT_WHITE);
    xTaskCreatePinnedToCore(sampleSensors, "reeds", 3072, nullptr, 2, nullptr, 1);
}

void loop() {
    static uint32_t lastFrame = 0;
    const Page previousPage = page;
    const bool changed = handleTouch();
    if (changed || millis() - lastFrame >= 250) {
        portENTER_CRITICAL(&guard);
        const Workout snapshot = workout;
        const Csc radio = csc;
        portEXIT_CRITICAL(&guard);
        static bool previous = false;
        const bool linked = bluetooth.update(radio);

        if (page == Page::Menu || page == Page::Entry) {
            if (changed)
                configuration(page != previousPage);
        } else {
            dashboard(snapshot,
                      changed || !lastFrame || previous != linked ||
                          displayedFinished != snapshot.finished,
                      linked);
        }
        displayedFinished = snapshot.finished;
        previous = linked;
        lastFrame = millis();
    }
    delay(10);
}
