# MBC v2

PlatformIO Arduino firmware for the ESP32-2432S028R with ILI9341 display and XPT2046 resistive touch. Based on the original `MBC_V7_328P.ino` sketch from version one

## [Install MBC v2 over USB](https://www.zachmalkani.ca/mbcV2/)

Open the installer in desktop Chrome or Edge with a data cable. Choose your display controller, click **Connect via USB**, select the serial port and confirm installation. Back up existing firmware and settings first. Reset the board after flashing if needed.

All builds require a classic ESP32 with 4 MB of flash, a 240 × 320 SPI panel and XPT2046 resistive touch. The installer can check the chip family but cannot identify the LCD. The USB connector layout alone does not identify the controller.

| PlatformIO environment | Hardware |
| --- | --- |
| `cyd` (default) | ESP32-2432S028R with ILI9341 |
| `cyd-st7789` | ESP32-2432S028R with ST7789 and the same touch and backlight wiring |
| `devkit` | ESP32-WROOM-32 DevKit with separate ILI9341 and XPT2046 SPI buses |

DevKit GPIOs for the TFT are SCK 18, MOSI 23, MISO 19, CS 5, DC 16 and RST 17. Touch uses CLK 25, DIN 32, DO 34 and CS 33. GPIO 21 is a logic-level backlight enable. Use a suitable driver for an LED load. Use 3.3 V logic and common ground.

## Wiring

With USB disconnected, wire each normally open reed switch between its GPIO and GND. The inputs use 3.3 V pull-ups. Use dry contacts only. Do not feed 5 V into either input.

| Sensor | GPIO | Magnet placement |
| --- | --- | --- |
| Cadence | 22 | Once per crank revolution |
| Wheel | 27 | Once per wheel revolution |

Check the [CYD pinout](https://github.com/marcelrv/Cheap-Yellow-Display-ESP32-2432S028R/blob/main/pinout.txt) against your board revision. The switches read low when closed. The firmware treats closure as the logical rising edge used by V7.

## Run

Open this folder in PlatformIO IDE and select Upload, or connect by USB and run the following in a PlatformIO terminal.

```sh
pio run
pio run -t upload
```

## Workouts and displays

The portrait dashboard opens in **Just Ride**. Tap **Workout** before starting to choose a target.

| Mode | Entry | Finish |
| --- | --- | --- |
| Just Ride | No target | Tap Stop |
| Single time | Enter minutes and two seconds digits. For 20 minutes enter 2000. | At zero remaining time |
| Single distance | Enter whole meters. For 5 km enter 5000. | First measured wheel revolution reaching or passing the target |

Tap **Set workout**, then **Start**. Time accepts up to 999:59 and distance up to 99999 m. The lower left shows the countdown. Target rides start at zero distance. Just Ride retains V7 trip distance accumulated before Start. Averages use only the active session distance and crank turns divided by unpaused time, including stationary time.

- **Data** shows current and average cadence and speed, total distance and elapsed time.
- **Graph** plots cadence and speed on separate scales. MBC samples every active second on either page. At two minutes it retains the latest 60 seconds on the left, then fills the right half over the next minute. The time labels advance by one minute at each shift.
- **Pause** freezes the local timer, measurements and plots. **Resume** continues. The watch records independently.
- **Stop** ends early. At completion, **Done** holds both views for review. **Repeat** immediately starts the same workout. **Reset** clears results and returns to Ready with the target retained. Use **Workout** to change it. Ride data is held in RAM.

## Check the readings

The first closure on each sensor establishes timing. Subsequent wheel closures add 1.736 m each. With one crank closure per second and two wheel closures per second, expect 60 rpm and 12.5 km/h. Distance changes from whole meters to kilometers with two decimals at 1000 m. Edit circumference in include/Ride.h to recalibrate.

Sampling runs every 10 ms. V7 accepts edges more than 20 ms apart, truncates RPM to whole revolutions per minute, and zeros idle RPM after more than 2500 ms. The dashboard refreshes every 250 ms. If touches land off target, adjust the raw coordinate ranges in handleTouch in src/main.cpp.

Run the ride logic tests on a host with a C++ compiler.

```sh
for test in ride csc workout; do
    g++ -std=c++11 -Iinclude tests/$test.cpp -o /tmp/mbc-$test && /tmp/mbc-$test || exit 1
done
```

## Garmin Forerunner 70

MBC advertises the Bluetooth LE Cycling Speed and Cadence service (0x1816) automatically. No wiring changes are needed. Only one receiver should connect at a time.

1. Wait for **BLE ready**. On the watch, open **Watch Settings → Connectivity → Sensors & Accessories → Add New** and search for sensors. Select **MBC**. See [Garmin's pairing instructions](https://www8.garmin.com/manuals/webhelp/GUID-E3AB50C9-691D-4482-8387-7EEB3961CA87/EN-US/Forerunner_70_OM_EN-US.pdf#page=51).
2. Set the wheel circumference manually to **1736 mm** in the speed sensor settings if available. The watch computes speed and distance from wheel events. Match this setting to Ride.h if you change wheels.
3. Start an indoor cycling activity on the watch. Check for **BLE connected** on MBC and pedal for several revolutions. Verify both speed and cadence on the watch. The indicator shows a Bluetooth connection and cannot confirm recording.
4. Pause, resume and save on the watch itself. The MBC timer controls only the local dashboard. Wheel and crank events continue streaming while the dashboard is paused. The watch and MBC may round speeds differently.

MBC sends cumulative revolution counts and event times once per second while subscribed. Counters restart on power-up. Keep MBC powered throughout a ride. To test packet encoding on a host, run

```sh
g++ -std=c++11 -Iinclude tests/csc.cpp -o /tmp/csc-test && /tmp/csc-test
```


## Building the installer

GitHub Pages serves the root of the `gh-pages` branch. The Web flasher workflow tests and builds all profiles on pushes to main and uploads the complete site as `mbc-web`. Publishing is a separate step so you can check the build before it goes live. To build locally with Python 3.11 in a virtual environment, run

```sh
pip install platformio==6.1.18 esptool==4.8.1
python scripts/build-web.py
python -m http.server 8000 --directory dist
```

Open http://localhost:8000 in a Web Serial browser. Each downloadable binary is a merged image for offset 0x0, including the bootloader, partition table, OTA initialization and firmware. Installing a merged image overwrites the NVS region even without a full chip erase.

### Publish a tested build

From the repository root, use the numeric ID of a successful **Web flasher** run on main. The following commands use GitHub CLI and a temporary worktree. They keep old versioned firmware downloads available for cached manifests.

```sh
(
  set -eu
  : "${RUN_ID:?Set RUN_ID to the successful main workflow run number from the Actions URL}"
  git fetch origin gh-pages
  site=$(mktemp -d)
  git worktree add --detach "$site" origin/gh-pages
  gh run download "$RUN_ID" -n mbc-web -D "$site"
  touch "$site/.nojekyll"
  git -C "$site" add .
  git -C "$site" commit -m "Publish MBC build $RUN_ID"
  git -C "$site" push origin HEAD:gh-pages
  git worktree remove "$site"
)
```
