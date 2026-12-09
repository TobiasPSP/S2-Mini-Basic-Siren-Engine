# S2 Mini "Martinhorn"

This creates an electronic compressor "Martin Horn" as found on European fire engines. You can [play an audio preview here](https://powershell.one/S2-Mini-Basic-Siren-Engine/german-fire-truck-siren.wav).

It uses a cheap but powerful [LOLIN/WEMOS S2 Mini](https://done.land/components/microcontroller/families/esp/esp32/developmentboards/esp32-s2/s2mini/) that is connected to an equally cheap 3 W **MAX98357A** breakout I2S amplifier board. [Visit done.land](https://done.land/components/audio/playback/i2sdigital/sirengenerator/) for detailed infos and instructions on how to build and operate.

## Building the Siren
Connect the **MAX98357A** and a speaker to the **S2 Mini**, connect a push button to `GPIO39` and `3.3`, then flash the **S2 Mini** via your browser:

<a href="https://powershell.one/S2-Mini-Basic-Siren-Engine/"><img src="images/install-firmware.png" alt="Install S2 Mini firmware in Chrome" width="300">

Next, push its reset button (`RST`), or disconnect it temporarily from USB so it exits boot mode.

## Operation
The **S2 Mini** boots silent. To play the Martin Horn, press the push button. To stop the horn, press the push button again. 

Note that playback does not start immediately. According to German regulations, an emergency horn must complete at least two cycles, so the horn stops after a full cycle. Since the recording consists of two cycles, it may take up to two cycles for the horn to stop.

## Audio
The PCM payload contains 111,833 samples at 44.1 kHz and retains their original values. Playback starts at a fixed 1/8 digital level. The audio buffer wraps from the final sample to the first during continuous playback.

## Wiring

Disconnect USB power before assembly. The table identifies pins by **label**. Confirm that the amplifier's label order matches the sandwich orientation before soldering.

| MAX98357A breakout | S2 Mini | Function |
| --- | --- | --- |
| `VIN` | `VBUS` / `5 V` | USB supply for the amplifier |
| `GND` | `GND` | Shared supply and signal ground |
| `SD` | **Not connected** | Uses the breakout's shutdown and channel bias |
| `GAIN` | **Not connected** | Uses the breakout's factory gain setting |
| `DIN` / `DN` | `GPIO 33` | I²S data from the S2 |
| `BCLK` | `GPIO 35` | I²S bit clock |
| `LRC` / `LRCLK` | `GPIO 37` | I²S word select |
| `SPK+` and `SPK−` | Speaker leads | Connect the speaker across these two outputs |
| Momentary switch to `3V3` | `GPIO 39` | Active-high playback toggle |

The `MAX98357A` is directly powered from USB 5 V input using pin `VIN`. The **S2 Mini** runs internally on 3.3 V. This is important for the amplifier to provide maximum output. As long as you do not connect `SD` and `GAIN`, the different voltage domains are no issue for the **S2 Mini**. Once you do connect amplifier control pins to the **S2 Mini**, you nned to adjust schematics to take into account the different voltages.

Use a USB supply that can power both the **S2 Mini** and the amplifier.

Since the amplifier runs directly from `VIN`, **make sure you are powering the S2 Mini from USB**. If you power it from another external source, ensure that the source is **5 V**. There is **no 5 V regulator** on the **S2 Mini**, so if you want to run it from higher voltages, you need to add your own buck converter. 

### Push Button
`GPIO 39` is a debounced toggle input with an internal pulldown. Connect a momentary switch between `GPIO 39` and `3V3`. 

Each rising press toggles once. A stop request finishes the current pass through the embedded clip. The clip already contains two siren cycles. The input must return low before the next press. 

Keep external `JTAG` disconnected because it also uses `GPIO 39`. `GPIO 1` and `GPIO 3` are used for optional momentary buttons to `GND`. `GPIO 1` and `GPIO 3` follow the same playback rule as `GPIO 39`. The onboard BOOT button retains its normal function.

![Wiring schematic for the S2 Mini, MAX98357A and speaker](images/wiring.svg)

![S2 Mini signal and pin label reference](images/s2-mini-pins.svg)

![S2 Mini physical header pinout](https://done.land/assets/img/s2_mini_pinout.png)

![MAX98357A breakout signal and pin label reference](images/max98357a-pins.svg)

### Before soldering the sandwich

Typical `MAX98357A` are ready to work immediately and do not need external configuration. So with these boards, do not connect `SD` and `GAIN`. 

If playback does not work, your `MAX98357A` board may not auto-configure these pins internally. First, confirm in the board documentation that when `SD` is left floating at the breakout header, the board is automatically enabled by internal pulldown. The `MAX98357A` IC has an internal pulldown, so some breakouts need an external enable bias.

If in doubt, check these:

- At 5 V supply voltage to the board, measure the open SD header against `GND` or check the breakout schematic. A reading above the datasheet's maximum shutdown trip point of 0.355 V confirms that the chip is outside shutdown if the header directly exposes `SD_MODE`. If it stays near 0 V, use the breakout manufacturer's enable wiring before assembling.

- Connect the speaker only across the two speaker terminals. Both outputs are driven. An 8 Ω speaker is a suitable first test load.

[WEMOS S2 Mini schematic with physical header numbering](https://www.wemos.cc/en/latest/_static/files/sch_s2_mini_v1.0.0.pdf) · [ESP32-S2 GPIO functions](https://docs.espressif.com/projects/esp-idf/en/release-v5.4/esp32s2/api-reference/peripherals/gpio.html) · [MAX98357A datasheet and application schematics](https://www.analog.com/media/en/technical-documentation/data-sheets/MAX98357A-MAX98357B.pdf)

## Firmware

You can upload a pre-compiled firmware directly from your Chrome browser. This is the easiest way and does not require any tools or knowledge.

**[Install the firmware in Chrome](https://powershell.one/S2-Mini-Basic-Siren-Engine/)**

Connect the S2 Mini with a USB data cable and close any serial monitor. Open the installer in desktop Chrome and click **Install player firmware**.

**IMPORTANT:** Leave the USB selection dialog open. On the board, hold `BOOT`/`0`, tap `RESET`/`RST`, then release `BOOT`/`0` to enter bootloader mode. In the USB selection dialog, the available USB connection now changes to `ESP32-S2`. Select it, then click **Connect**. 

Confirm the installation when prompted. The installer includes the sound and uses the correct flash addresses automatically. Tap RESET after flashing if needed. Note that the player boots silent. To play the sound, you need to press the push button once.

## Build with PlatformIO and test
All source code is provided, so you can open it in **PlatformIO** and compile it yourself, or adjust the firmware to your needs.

1. Open this folder in VS Code with PlatformIO. Upload the **player** environment to the S2 Mini. If USB upload fails to enter download mode, hold `BOOT`/`0`, tap `RESET`/`RST`, then release `BOOT`/`0` and retry upload.
2. Open the USB serial monitor at 115200 baud and send **?**. Join **Standalone Player** using the printed password and open the printed address. The web button also finishes the current clip when stopping.
3. Press Play or a button to start. Request a stop partway through and verify the current 2.536-second clip finishes. The same rule applies to remote and heartbeat-loss stops. A stop close to the boundary can include a partial DMA block already queued. With SD disconnected, this stops I²S and relies on the amplifier's clock-loss response. Check audible stop latency and the loop seam on hardware.
4. For ESP-NOW, the optional **remote** environment targets an ESP32-C3 SuperMini. Its switches connect GPIO 0 and GPIO 1 to GND. Read the player's AP MAC and the remote's STA MAC via **?**, copy `include/pairing.example.h` to `include/pairing.local.h`, and enter both MACs and shared keys before rebuilding both targets. The example leaves pairing disabled until configured.

The original asset is represented by `audio/clip.pcm`. To switch recordings, run `python tools/encode.py path/to/clip.wav` and rebuild. The input must be mono 44.1 kHz PCM16.

## Publish a firmware update

On GitHub, open **Actions → Publish firmware installer → Run workflow** and select the default branch. A successful run publishes the browser installer and refreshes the downloadable ZIP from the same firmware build. Download the ZIP again to refresh a local copy.
