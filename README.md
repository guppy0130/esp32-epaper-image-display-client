# esp32-epaper-image-display-client

## hardware

* [xiao esp32s3](https://wiki.seeedstudio.com/xiao_esp32s3_getting_started/)
* [waveshare epaper display 13.3in E6](https://www.waveshare.com/13.3inch-e-paper-hat-plus-e.htm)

### connections

| xiao esp32s3 | epaper display |
| ------------ | -------------- |
| 3V3          | VCC            |
| GND          | GND            |
| MOSI         | DIN            |
| SCLK         | SCLK           |
| GPIO 1       | CSM            |
| GPIO 2       | CSS            |
| GPIO 3       | DC             |
| GPIO 4       | RST            |
| GPIO 5       | BUSY           |
| GPIO 6       | PWR            |

## software

the following are from/modified from the
[waveshare wiki](https://www.waveshare.com/wiki/13.3inch_e-Paper_HAT+_(E)_Manual#ESP32):

```plain
Debug.h
DEV_Config.h
DEV_Config.cpp
EPD_13in3e.h
EPD_13in3e.cpp
fonts.h
GUI_Paint.h
GUI_Paint.cpp
```

`ESP32.ino` is probably different enough!

### extra libraries

* <https://github.com/espressif/arduino-esp32>
* <https://github.com/guppy0130/arduino-syslog-lib>
  * logs to victorialogs' syslog endpoint
  * need `build_opt.h` to make this work

### epaper image display server

source:

* <https://github.com/guppy0130/epaper_image_display_server>

running environment:

* <https://github.com/guppy0130/kubernetes/tree/main/epaper-image-display-server>
