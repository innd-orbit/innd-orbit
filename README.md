# INND Orbit

A minimal orbit game played with a homemade USB knob controller.
Part of the INND family, next to [INND Anchor](https://innd-anchor.github.io/).

**Play:** open `index.html`, or the GitHub Pages link of this repository. In Chrome or Edge the game can be installed as an app (install icon in the address bar) and then works offline.

![icon](icon-192.png)

## The game

You are a dot on an orbit around a glowing core. Rings close in from the edge of the screen, each with a gap. Turn the knob to slide into the gap before the ring reaches you. Rings get faster and gaps get narrower; after a while some rings have two gaps, or come in pairs.

| Control | Knob | Keyboard / mouse |
|---|---|---|
| Move along the orbit | turn | ← → or mouse wheel |
| Slow time (2 s, recharges in 10 s) | press | Space |
| Menus | turn = choose, press = OK | arrows, Space / Enter, Esc = back |

One turn of the knob is one full turn on screen (40 steps per turn: one per half click, set by `STEPS_PER_REV` in `index.html`).

Settings: accent colour (presets or your own colour), English / Polski, sound, and the controller ring.

## The controller

A round board with a rotary encoder in the middle and a ring of 4 RGB LEDs, built on a bare **ATmega328** with no USB chip: USB is done in software with [V-USB](https://github.com/obdev/v-usb). The computer sees it as a keyboard plus media keys, so no driver or program is needed.

- **Volume mode** (ring shows a rainbow colour): turn = volume up / down (turn slowly for fine steps, fast for big jumps), press = mute.
- **Game mode** (ring breathes in Orbit blue, the mode it starts in): every half click = ← / →, press = Space.
- **Hold the knob 3 s** to switch modes: the ring slowly turns white while you hold.
- **Controller ring:** in the game's settings press *Connect* (Chrome / Edge, WebHID). The game then paints the ring: accent colour, gold when a wall is close, ice blue during slow time, red flash on a crash, rainbow on a new record. Without data for 2 s the ring goes back to its own mode.

### Parts

| Part | Value |
|---|---|
| Microcontroller | ATmega328P (DIP-28), crystal 16 MHz + 2 × 22 pF |
| USB | USB-A plug, 2 × 47–68 Ω, 2 × Zener 3.6 V, 1.5 kΩ |
| Encoder | EC11 with push button, RC filter 10 kΩ + 10 nF on A and B |
| LEDs | 4 × RGB common anode, one resistor per colour per LED: R 680 Ω, G 470 Ω, B 470 Ω |
| Other | 10 kΩ on RESET, 100 nF decoupling at VCC/AVCC, 10 µF on the USB 5 V, 6-pin ISP header |

### Wiring (ATmega328 DIP-28 pin numbers)

| Signal | Pin |
|---|---|
| USB +5 V | 7 (VCC), 20 (AVCC) |
| USB GND | 8, 22 |
| D+ | 47 Ω → pin 4 (PD2 / INT0), Zener 3.6 V to GND |
| D− | 47 Ω → pin 6 (PD4), Zener 3.6 V to GND, 1.5 kΩ to +5 V |
| Crystal | pins 9, 10 (22 pF to GND each) |
| RESET | pin 1, 10 kΩ to +5 V |
| Encoder A / B / C | 23 (PC0) / 24 (PC1) / GND |
| Encoder button | 25 (PC2) and GND |
| RGB red (all 4 LEDs) | own resistors → pin 12 (PD6, OC0A) |
| RGB green | own resistors → pin 11 (PD5, OC0B) |
| RGB blue | own resistors → pin 5 (PD3, OC2B) |
| RGB common anodes | +5 V |
| Status LED (optional) | pin 14 (PB0) |
| ISP | MOSI 17, MISO 18, SCK 19, RESET 1, +5 V, GND |

The colours use hardware PWM (timers 0 and 2), so the USB code never makes them flicker.

### Flashing

1. Download V-USB (github.com/obdev/v-usb → Code → Download ZIP).
2. Make a folder `Documents/Arduino/libraries/VUSB` and copy into it **all files from the `usbdrv` folder** of V-USB, plus `usbconfig.h` from this repository.
3. Put `OrbitController.ino` into a folder named `OrbitController` (the Arduino IDE wants the folder and the sketch to share a name), open it in the Arduino IDE, pick an ATmega328P board at 16 MHz with the USBasp programmer and use *Sketch → Upload Using Programmer*. Fuses must be set for the external 16 MHz crystal.
4. Unplug the programmer and plug the controller into USB.

**Never connect the programmer's 5 V and the controller's USB at the same time.**

If you change `usbconfig.h`, delete the Arduino build cache (`%LOCALAPPDATA%\arduino\sketches` on Windows) before compiling, and remove the old device in Windows Device Manager. Otherwise the library is built with the old settings and Windows reports *Code 10*.

## Polski (skrót)

**INND Orbit** to minimalistyczna gra sterowana własnym kontrolerem USB z pokrętłem. Kontroler to płytka z mikrokontrolerem **ATmega328** bez układu USB: USB działa programowo (V-USB), więc komputer widzi urządzenie jak klawiaturę i nie potrzebuje sterowników. Pierścień 4 diod RGB pokazuje tryb, a po połączeniu z grą (Ustawienia → Pierścień kontrolera → Połącz) świeci w rytm gry.

Kręć pokrętłem, aby przejść przez lukę w ścianie; naciśnij, aby spowolnić czas. Przytrzymaj pokrętło 3 s, aby przełączyć tryb gra / głośność.

## License

The firmware uses V-USB by Objective Development, licensed under the GNU GPL v2, so the firmware in this repository is GPL v2 as well. The USB IDs are the shared V-USB IDs (VID 0x16C0, PID 0x27DB) for keyboards.
