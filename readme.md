# Simple light meter

![Photo of the light meter prototyped on a breadboard](meter-medium.jpeg)

Sick in bed with nothing to do, I built a basic light meter out of an old ESP32 and a lux sensor I happened to have on hand. It works pretty well!

## Parts

* Wemos Lolin32 ESP32 board with a monochrome LED
* APDS 9301 ambient lux sensor (yoinked from my [shiny machine](https://github.com/hypothete/shiny-machine) project from 2019)
* 3 momentary switches, a breadboard, wires

## How to use

The light meter has 3 controls: a Mode button that cycles through which setting you're adjusting, and L/R buttons for adjusting the setting.

The light meter has two priority modes: aperture and exposure. When one mode is selected, the EV-calculated value for the mode is highlighted and cannot be adjusted. For instance, in aperture priority the exposure time will be calculated and highlighted.

## References

[SPIFFS and other ways to save data during low power states](https://www.tastethecode.com/how-i-save-data-on-the-esp32-even-after-powering-it-off#using-spiffs-to-save-data-across-power-resets)

[Lux to EV formulas](https://en.wikipedia.org/wiki/Exposure_value)

[A similar, more polished open source light meter](https://github.com/veebch/photon)