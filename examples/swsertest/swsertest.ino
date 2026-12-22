// Connect D7 (RX) to D8 (TX) for local loopback.
// For verification and as an example for how to use EspSoftwareSerial on the USB-to-PC connection
// while using HardwareSerial on D7 and D8 instead, #define SWAPSERIAL below.

#include <SoftwareSerial.h>

#ifndef D5
#if defined(CONFIG_IDF_TARGET_ESP32C3)
#define D8 (5)
#define D5 (4)
#define D7 (7)
#define D6 (6)
#elif defined(CONFIG_IDF_TARGET_ESP32H2)
#define D8 (5)
#define D5 (4)
#define D7 (11)
#define D6 (10)
#else
#define D8 (5)
#define D5 (18)
#define D7 (23)
#define D6 (19)
#endif
#endif

#define BAUD_RATE 57600

#undef SWAPSERIAL

#ifndef SWAPSERIAL
auto& usbSerial = Serial;
EspSoftwareSerial::UART testSerial;
#else
EspSoftwareSerial::UART usbSerial;
auto& testSerial = Serial;
#endif

void setup() {
#ifndef SWAPSERIAL
    usbSerial.begin(115200);
    // Important: the buffer size optimizations here, in particular the isrBufSize (11) that is only sufficiently
    // large to hold a single word (up to start - 8 data - parity - stop), are on the basis that any char written
    // to the loopback EspSoftwareSerial adapter gets read before another write is performed.
    // Block writes with a size greater than 1 would usually fail. Do not copy this into your own project without
    // reading the documentation.
    testSerial.begin(BAUD_RATE, EspSoftwareSerial::SWSERIAL_8N1, D7, D8, false, 95, 11);
#else
    testSerial.begin(115200, ::SERIAL_8N1, D7, D8);
    usbSerial.begin(BAUD_RATE, EspSoftwareSerial::SWSERIAL_8N1, SOC_RX0, SOC_TX0, false, 95);
#endif

    usbSerial.println(PSTR("\nSoftware serial test started"));

    for (char ch = ' '; ch <= 'z'; ch++) {
        testSerial.write(ch);
    }
    testSerial.println();
}

void loop() {
    while (testSerial.available() > 0) {
        usbSerial.write(testSerial.read());
        yield();
    }
    while (usbSerial.available() > 0) {
        testSerial.write(usbSerial.read());
        yield();
    }
}
