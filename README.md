# HackCable Firmware

Modular PlatformIO/Arduino firmware for the ESP32-S3-MINI-1-N8. It starts the `Hack Cable` Wi-Fi access point, serves a mobile dashboard, reports device status, and provides an on-device DuckyScript library and editor.

The firmware supports a bounded DuckyScript 3.0 subset. Starter scripts are seeded into NVS; scripts can be created, edited, saved, run, and deleted from the authenticated dashboard. Scripts may use text entry, named keys, and modifier combinations; app launch is not restricted to a fixed list. Use HID only with a computer you own or are authorized to test.

## Hardware and build target

- ESP32-S3-MINI-1-N8, 8 MB flash, no PSRAM
- PlatformIO with the Arduino framework
- Native ESP32-S3 USB OTG connection for HID
- Native USB CDC is enabled for serial diagnostics

`platformio.ini` uses PlatformIO's `esp32-s3-devkitc-1` board definition, which matches the S3 8 MB/no-PSRAM target. The custom PCB must route USB D− through its 22 Ω series resistor to GPIO19 and D+ through its 22 Ω series resistor to GPIO20, as in the hardware notes. The USB host computer connects to the cable's USB connector; the phone connects to the setup AP.

## First setup

1. Install PlatformIO in VS Code and open this folder.
2. Build and upload the `esp32-s3` environment using the board's bootloader/programming path.
3. Open the serial monitor at **115200 baud**. On startup, the firmware prints its AP address and a reminder when the default password is still active.
4. Join the **Hack Cable** network. The initial password is `hc-setup-change-me`.
5. Browse to **http://192.168.4.1/**. Sign in with username `admin` and the same password as the setup network.
6. Change the setup password in the dashboard. The password is saved in NVS, and the device restarts. Rejoin the AP using the new password; HTTP Basic Authentication uses that password too.
7. Connect the USB data port to a Windows computer you control.
8. In the dashboard's **DuckyScript 3.0 library**, select a starter and tap **Run selected**. The run action has no confirmation popup. You can also create, edit, save, and delete scripts there.

## Firmware updates

The dashboard includes an authenticated **Firmware update** section. Select the compiled `.pio/build/esp32-s3/firmware.bin` file and keep the board powered while it uploads. Updates are refused while a payload is queued or running. An interrupted or invalid upload leaves the active firmware untouched. The ESP32-S3 uses two OTA application slots; an image that cannot bring the access point and dashboard up is marked invalid and the bootloader returns to the previous image. Once the new image starts with its AP running, it is marked valid and stays.

This build changes the partition table (32 KB NVS and two 4 MB application slots), so install it over USB once. That also covers the first firmware with a web updater, which earlier builds lack. After that, updates can be done from the dashboard. Use the `firmware.bin` application image for dashboard updates; a full USB flash also writes the bootloader and partition table.

The password can also be changed before flashing by editing `HackCableConfig::kApPassword` in `include/HackCableConfig.h`. If a saved password is forgotten, clear the ESP32 NVS/flash and reflash; this restores the build-time default. The dashboard signs in with HTTP Basic auth using user `admin` and the current AP password, so a password change also changes the sign-in credential; the browser asks for the new one after the restart.

## Dashboard and API

All HTTP routes require authentication. The dashboard and API are served only on the local access point.

| Route | Method | Purpose |
| --- | --- | --- |
| `/` | GET | Mobile dashboard |
| `/api/status` | GET | AP, uptime, free heap, HID initialization, counters and queue status |
| `/api/config/password` | POST | Persist a new 8–63 character AP password and restart |
| `/api/scripts` | GET | List saved scripts |
| `/api/scripts/save` | POST | Validate and save a new or edited script |
| `/api/scripts/run?id=N` | POST | Queue a selected saved script for explicit execution |
| `/api/scripts/delete?id=N` | DELETE | Delete a saved script |
| `/api/update` | POST | Authenticated multipart firmware upload |

## DuckyScript support

The editor uses a bounded DuckyScript 3.0 command set:

- `REM comment`
- `DELAY 0` through `DELAY 5000`
- `STRING printable ASCII text`
- `STRINGLN printable ASCII text` (types the text, then ENTER)
- Named keys on their own line: `ENTER`, `ESC`, `TAB`, `SPACE`, `BACKSPACE`, `DELETE`, `INSERT`, `HOME`, `END`, `PAGEUP`, `PAGEDOWN`, `UP`/`DOWN`/`LEFT`/`RIGHT`, `CAPSLOCK`, `F1`–`F12`
- Modifier combinations pressed together: `CTRL`, `SHIFT`, `ALT`, `GUI`/`WINDOWS`, optionally followed by more keys or a single character — for example `GUI r`, `CTRL c`, `ALT F4`, `CTRL SHIFT ESC`

Payloads are limited to 384 bytes, 40 commands, and 20 seconds of total explicit delay. Keystrokes are sent one at a time with a short gap, and payloads advance from the main loop, so the dashboard stays responsive while a script runs. The device has 32 script slots in NVS; 19 are taken by seeded starters, leaving the rest for your own scripts. The starters are Run-dialog launchers (Calculator, Notepad, CMD, PowerShell, Explorer, and others) plus `CTRL SHIFT ESC` for Task Manager. The seed set is written into the low slots and refreshed whenever the firmware's seed version changes. A starter you edit or delete becomes yours: that slot is recorded as user-owned in NVS and a later seed refresh leaves it alone. New scripts take the lowest free slot, so a deleted starter's slot can be reused by your own payload. Input is parsed before it is saved or run, so malformed scripts and oversized payloads are rejected, but the command set itself is not restricted to a fixed app list. This firmware does not implement loops, functions, variables, or other DuckyScript extensions.

Example for a plain text editor:

```text
REM Open Notepad and type a greeting
DELAY 300
GUI r
DELAY 300
STRING notepad
ENTER
DELAY 900
STRING Hello from HackCable!
ENTER
STRING This is a DuckyScript 3.0 subset.
```

Review each payload before running it and connect only to an authorized Windows host. Most starter payloads act through the Windows Run dialog or a single hotkey; keystrokes have context-dependent effects depending on which window is focused on the host.

The `USB HID stack: Initialized` indicator means the firmware initialized its HID interface. It does not prove that a USB host is attached or focused. A `script_completed` result means the firmware sent every parsed keystroke to the USB HID library; confirm the result on the authorized host. While a payload runs, `Payload running` shows `Yes` and the Run button stays disabled.

## Project layout

```text
include/    Configuration, subsystem interfaces and the dashboard page
src/        Startup, Wi-Fi, HTTP UI, HID executor, parser and command queue
partitions_8MB.csv
platformio.ini
```

## Security and recovery notes

- Change the default setup password before normal use. The build-time default in `include/HackCableConfig.h` is published in this repository, so it is not a secret.
- The setup network has no internet uplink. Keep it private; anyone who knows the AP password can access its local dashboard.
- Dashboard authentication uses HTTP Basic with user `admin` and the current AP password. The credential is only encoded, not encrypted, so do not use this setup AP as a shared or public network.
- HID output occurs only after you select a saved script and tap Run; there is no auto-run on connect. Scripts are parsed against the documented command set before they run, but that set is general-purpose keystroke injection, so only point this at hosts you are authorized to test.
- Hold BOOT while resetting the board to enter the ROM downloader if normal USB flashing is unavailable.
