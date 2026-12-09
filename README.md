# S2 Mini standalone player

This build plays the supplied 2.536-second mono recording from flash. It targets the LOLIN/WEMOS S2 Mini with an external MAX98357A breakout and boots silent. The PCM payload contains 111,833 samples at 44.1 kHz and retains their original values. Playback starts at a fixed 1/8 digital level. The audio buffer wraps from the final sample to the first during continuous playback.

<a href="https://powershell.one/S2-Mini-Basic-Siren-Engine/"><img src="images/install-firmware.png" alt="Install S2 Mini firmware in Chrome" width="300"></a> &nbsp; <a href="https://powershell.one/S2-Mini-Basic-Siren-Engine/german-fire-truck-siren.wav"><strong>Listen to the siren</strong></a> (2.5 s)

## Wiring

Disconnect USB power before assembly. The table identifies pins by **label**. Confirm that the amplifier's label order matches the sandwich orientation before soldering.

| MAX98357A breakout | S2 Mini | Function |
| --- | --- | --- |
| VIN | VBUS / 5 V | USB supply for the amplifier |
| GND | GND | Shared supply and signal ground |
| SD | No connection | Uses the breakout's shutdown and channel bias |
| GAIN | No connection | Uses the breakout's factory gain setting |
| DIN / DN | GPIO 33 | I²S data from the S2 |
| BCLK | GPIO 35 | I²S bit clock |
| LRC / LRCLK | GPIO 37 | I²S word select |
| SPK+ and SPK− | Speaker leads | Connect the speaker across these two outputs |
| Momentary switch to 3V3 | GPIO 39 | Active-high playback toggle |

**If upgrading from the first S2 build, disconnect power and move the amplifier LRC wire from GPIO 39 to GPIO 37. Flash the updated firmware before connecting the GPIO 39 switch.** GPIO 39 is now a debounced toggle input with an internal pulldown. Connect a momentary switch between GPIO 39 and 3V3. Each rising press toggles once. A stop request finishes the current pass through the embedded clip. The clip already contains two siren cycles. The input must return low before the next press. Keep external JTAG disconnected because it also uses GPIO 39. GPIO 1 and GPIO 3 are used for optional momentary buttons to GND. GPIO 1 and GPIO 3 follow the same playback rule as GPIO 39. The onboard BOOT button retains its normal function.

![Wiring schematic for the S2 Mini, MAX98357A and speaker](images/wiring.svg)

![S2 Mini signal and pin label reference](images/s2-mini-pins.svg)

![S2 Mini physical header pinout](https://done.land/assets/img/s2_mini_pinout.png)

![MAX98357A breakout signal and pin label reference](images/max98357a-pins.svg)

### Before soldering the sandwich

- Skip the header contacts for **SD and GAIN**. If the headers force you to bridge adjacent boards mechanically, omit those two metal contacts.
- Confirm that **SD left open at the breakout header enables your particular module**. The MAX98357A IC has an internal pulldown, so some breakouts need an external enable bias. At 5 V, measure the open SD header against GND or check the breakout schematic. A reading above the datasheet's maximum shutdown trip point of 0.355 V confirms that the chip is outside shutdown if the header directly exposes SD_MODE. If it stays near 0 V, use the breakout manufacturer's enable wiring before assembling.
- Use a USB supply that can power both the S2 Mini and the amplifier. The S2 GPIOs are still **3.3 V logic**. No amplifier control pin is connected to a GPIO in this build.
- Connect the speaker only across the two speaker terminals. Both outputs are driven. An 8 Ω speaker is a suitable first test load.

[WEMOS S2 Mini schematic with physical header numbering](https://www.wemos.cc/en/latest/_static/files/sch_s2_mini_v1.0.0.pdf) · [ESP32-S2 GPIO functions](https://docs.espressif.com/projects/esp-idf/en/release-v5.4/esp32s2/api-reference/peripherals/gpio.html) · [MAX98357A datasheet and application schematics](https://www.analog.com/media/en/technical-documentation/data-sheets/MAX98357A-MAX98357B.pdf)

## Install from Chrome

**[Install the firmware in Chrome](https://powershell.one/S2-Mini-Basic-Siren-Engine/)**

Connect the S2 Mini with a USB data cable and close any serial monitor. Open the installer in desktop Chrome and click **Install player firmware**.

Leave the USB selection dialog open. On the board, hold BOOT, tap RESET, then release BOOT to enter bootloader mode. When the USB list updates, select **ESP32-S2** and click **Connect**. Confirm the installation when prompted. The installer includes the sound and uses the correct flash addresses automatically. Tap RESET after flashing if needed. The player boots silent.

[Download the local installer ZIP](https://powershell.one/S2-Mini-Basic-Siren-Engine/S2-Mini-Chrome-Installer.zip) if you prefer to serve the firmware from your own computer. Unzip it and run **Start installer.cmd** on Windows, or run `python3 start.py` from the extracted folder.

## Build with PlatformIO and test

1. Open this folder in VS Code with PlatformIO. Upload the **player** environment to the S2 Mini. If USB upload fails to enter download mode, hold BOOT, tap RESET, then release BOOT and retry upload.
2. Open the USB serial monitor at 115200 baud and send **?**. Join **Standalone Player** using the printed password and open the printed address. The web button also finishes the current clip when stopping.
3. Press Play or a button to start. Request a stop partway through and verify the current 2.536-second clip finishes. The same rule applies to remote and heartbeat-loss stops. A stop close to the boundary can include a partial DMA block already queued. With SD disconnected, this stops I²S and relies on the amplifier's clock-loss response. Check audible stop latency and the loop seam on hardware.
4. For ESP-NOW, the optional **remote** environment targets an ESP32-C3 SuperMini. Its switches connect GPIO 0 and GPIO 1 to GND. Read the player's AP MAC and the remote's STA MAC via **?**, copy `include/pairing.example.h` to `include/pairing.local.h`, and enter both MACs and shared keys before rebuilding both targets. The example leaves pairing disabled until configured.

The original asset is represented by `audio/clip.pcm`. To switch recordings, run `python tools/encode.py path/to/clip.wav` and rebuild. The input must be mono 44.1 kHz PCM16.

## Publish a firmware update

On GitHub, open **Actions → Publish firmware installer → Run workflow** and select the default branch. A successful run publishes the browser installer and refreshes the downloadable ZIP from the same firmware build. Download the ZIP again to refresh a local copy.
