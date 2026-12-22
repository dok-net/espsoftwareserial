# EspSoftwareSerial

## Implementation of the Arduino software serial library for the ESP32 family

This fork implements ISR best practice by recording only level changes and timestamps in the receive interrupt, deferring phase detection and byte assembly to the main code. It supports full-duplex operation up to 115200 baud (with optional `enableIntTx(false)` to prioritize high-bitrate send timing), multi-instance operation, and flexible constructors (including zero-argument `begin()` setup and custom buffer capacities).

### Supported Targets
Starting with **v9.0.0**, this library targets **Arduino-ESP32 3.x (ESP-IDF 5.x, GCC 12+)** across the ESP32 family:
* **ESP32**
* **ESP32-S2** and **ESP32-S3**
* **ESP32-C2**, **ESP32-C3**, **ESP32-C5**, and **ESP32-C6**
* **ESP32-H2**
* **ESP32-P4**

*(Note: Support for **ESP8266** was dropped in v9.0.0. If you are targeting ESP8266, please use release **v8.2.0**.)*

## Installation & Dependencies

`EspSoftwareSerial` depends on the **`ghostl`** library (`>= 2.0.0`) for lock-free circular queues and ISR-safe delegates:
* **Arduino IDE / Arduino CLI:** Install `EspSoftwareSerial` via the Library Manager; `ghostl` is declared in `library.properties` and installed automatically.
* **PlatformIO:** Add `plerup/EspSoftwareSerial` to `lib_deps`; PlatformIO resolves `dok-net/ghostl` (`^2.0.0`) automatically via `library.json`.
* **Manual ZIP or `git clone`:** You must also install **[dok-net/ghostl](https://github.com)** (`>= 2.0.0`) into your Arduino `libraries/` folder.

## Resource optimization

RAM usage can be tightly tuned via constructor/`begin()` arguments for the octet buffer (`bufCapacity`) and the 32-bit edge-detection ISR buffer (`isrBufCapacity`). 

* **`bufCapacity`**: Holds assembled received octets until read. Size based on maximum unread incoming data.
* **`isrBufCapacity`**: Holds raw signal edge transitions (up to ~10-11 fields per byte depending on bit patterns and traffic frequency). Frequent reading/writing clears these buffers rapidly.

*(For detailed tuning examples like `swsertest.ino` and general sizing formulas, please refer to the complete documentation source files in the repository.)*
## EspSoftwareSerial::Config and parity
The configuration of the data stream is done via a `EspSoftwareSerial::Config`
argument to `begin()`. Word lengths can be set to between 5 and 8 bits, parity
can be N(one), O(dd) or E(ven) and 1 or 2 stop bits can be used. The default is
`SWSERIAL_8N1` using 8 bits, no parity and 1 stop bit but any combination can
be used, e.g. `SWSERIAL_7E2`. If using EVEN or ODD parity, any parity errors
can be detected with the `readParity()` and `parityEven()` or `parityOdd()`
functions respectively. Note that the result of `readParity()` always applies
to the preceding `read()` or `peek()` call, and is undefined if they report
no data or an error.

To allow flexible 9-bit and data/addressing protocols, the additional parity
modes MARK and SPACE are also available. Furthermore, the parity mode can be
individually set in each call to `write()`.

This allows a simple implementation of protocols where the parity bit is used to
distinguish between data and addresses/commands ("9-bit" protocols). First set
up `EspSoftwareSerial::UART` with parity mode SPACE, e.g. `SWSERIAL_8S1`. This will add a
parity bit to every byte sent, setting it to logical zero (SPACE parity).

To detect incoming bytes with the parity bit set (MARK parity), use the
`readParity()` function. To send a byte with the parity bit set, just add
`PARITY_MARK` as the second argument when writing, e.g. `write(ch, PARITY_MARK)`.

## Checking for correct pin selection / configuration
In general, most GPIO pins on ESP32 family devices can be used by `EspSoftwareSerial`,
however each SoC reserves specific pins for SPI flash/PSRAM, input-only operation, or
strapping/boot modes. Pins connected to SPI0/1 flash or PSRAM, as well as nonexistent
pad numbers and input-only TX pins, are rejected by default.

Refer to the official Espressif datasheets for your target chip and the
`isValidPin()`, `isValidInputPin()`, and `isValidOutputPin()` functions in
`EspSoftwareSerial::GpioCapabilities` for the exact GPIO rules enforced by this library.

The easiest and safest method is to test the object at runtime to verify that
initialization succeeded:

```cpp
#include <SoftwareSerial.h>

#define MYPORT_TX 12
#define MYPORT_RX 13

EspSoftwareSerial::UART myPort;

void setup() {
  Serial.begin(115200); // Standard hardware serial port

  myPort.begin(38400, SWSERIAL_8N1, MYPORT_RX, MYPORT_TX, false);
  if (!myPort) { // If the object did not initialize, then its configuration is invalid
    Serial.println("Invalid EspSoftwareSerial pin configuration, check config");
    while (1) { // Don't continue with invalid configuration
      delay(1000);
    }
  }
}
```
