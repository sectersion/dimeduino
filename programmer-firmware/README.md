# dimeduino-programmer firmware (ESP32-C3 → CH32V003)

USB-CDC programmer: a Raspberry Pi sends text commands + raw binary over USB,
the C3 bit-bangs WCH single-wire SDI (SWIO + NRST) to flash the CH32V003 target.

## Wiring

| Programmer (ESP32-C3) | Target (CH32V003) | Notes |
|---|---|---|
| `PIN_SWIO` (default GPIO4) | PD1 / SWIO | needs external ~1k–4k7 pull-up to 3V3 |
| `PIN_NRST` (default GPIO5) | NRST (PD7) | direct |
| `PIN_TGT_PWR` (default -1/disabled) | target 3V3 | high-side switch if fitted |
| `PIN_LED_PROGRESS` GPIO8 / `PIN_LED_FAIL` GPIO9 | LEDs | set to -1 if unpopulated |

Edit pin numbers in `include/config.h` to match your board. Schematic net
names to check: `SWIO`, `FLASH_PROGRESS`, `FLASH_FAIL`, `USB_DM/DP`.

## Protocol (USB CDC, 115200 8N1, LF lines)

`PING` → `OK PONG`
`INFO` → `OK dimeduino-programmer <ver> swio=<pin> nrst=<pin>` (Pi queries this)
`ID` → `OK id=<hex>`
`ERASE` → `OK`
`WRITE <hexaddr> <hexlen>` → device replies `READY`, Pi sends raw bytes, device replies `OK`
`READ <hexaddr> <hexlen>` → device replies `OK <len>` + raw bytes
`VERIFY <hexaddr> <hexlen>` → `READY`, Pi sends bytes, device replies `OK MATCH` / `OK MISMATCH <off>`
`RESET`, `GO`, `POWER 0|1`

## Build / flash (PlatformIO)

```
cd programmer-firmware
pio run -t upload --environment dimeduino-programmer
pio device monitor
```

## Flash from the Pi

```
pip install pyserial
python3 tools/flash.py --port /dev/ttyACM0 --bin bootloader.bin
```

## Bring-up checklist

1. Scope SWIO: idle HIGH (pull-up), entry wiggle + `5A A5 03` visible after `ID`.
2. If `ERR no-target`: check pull-up value, NRST polarity, shared GND, target powered.
3. Timing in `include/config.h` (`SWIO_T_*`) may need tuning ±1µs with a logic analyzer.
4. SWIO driver models minichlink/ch32v003fun; verify erase/write against a known-good
   WCH-Link on first panels before running the full auto-flash rig.
