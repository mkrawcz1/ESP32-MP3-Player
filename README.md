# ESP32 MP3 Player – FW v0.1.1

LOLIN32 / ESP32-WROOM, 4 MB Flash. First service-only firmware: Wi-Fi AP + STA, web portal and browser OTA. No MP3 playback, trigger or deep sleep yet. GPIO33 is held low to disable the planned MAX98357A amplifier.

## Build and first flash
Install PlatformIO, connect USB and run `pio run -t upload`, then `pio device monitor` (115200 baud). Build output: `.pio/build/lolin32/firmware.bin`. Default partition table provides two OTA app slots.

## Portal
Connect to `MP3-Player-XXXXXX` using the unique password printed on serial at boot. Open http://192.168.4.1/ and log in as `admin` with the same password. Configure local Wi-Fi if desired; the AP remains available for recovery. Credentials are stored in NVS. Use the STA IP displayed in the portal to connect over LAN.

## OTA
Select the application `firmware.bin` in the portal, not a merged flash image. Do not disconnect power. On successful update the ESP32 restarts. HTTP Basic authentication is not encrypted: use only the trusted local network or direct AP; do not expose to the internet. This is development firmware, not a production security design.

## Verification
Source prepared but not compiled or tested on hardware in the authoring environment. Verify USB boot, AP, STA reconnect, authenticated OTA, invalid upload rejection and settings persistence. Deep sleep deliberately disabled for this stage; battery life will not represent the final product.

## LED outputs
GPIO18 (LED1) and GPIO19 (LED2) are active-high outputs initialized LOW. Connect each GPIO through its own 330–470 ohm resistor to the LED anode; cathode to GND. LED behavior is not yet assigned.
