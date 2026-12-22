#include "SoftwareSerial.h"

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

EspSoftwareSerial::UART swSer;
HardwareSerial& logSer = Serial;
HardwareSerial& hwSer = Serial1;

constexpr uint32_t TESTBPS = 74880;

void setup() {
    delay(2000);
    hwSer.begin(TESTBPS, ::SERIAL_8N1, D6, -1);
    logSer.begin(115200);
    logSer.println(PSTR("\nOne Wire Half Duplex Bitpattern and Datarate Test"));
    swSer.begin(TESTBPS, EspSoftwareSerial::SWSERIAL_8N1, -1, D5);
    swSer.enableIntTx(true);
    logSer.printf(PSTR("Tx from swSer to hwSer at %lu\n"), swSer.baudRate());
}

uint8_t val = 0xff;

void loop() {
    swSer.write((uint8_t)0x00);
    swSer.write(val);
    swSer.write(val);
    auto start = ESP.getCycleCount();
    int rxCnt = 0;
    while (ESP.getCycleCount() - start < ESP.getCpuFreqMHz() * 1000000 / 10) {
        if (hwSer.available()) {
            auto rxVal = hwSer.read();
            if ((!rxCnt && rxVal) || (rxCnt && rxVal != val)) {
                logSer.printf(PSTR("Rx bit error: tx = 0x%02x, rx = 0x%02x\n"), val, rxVal);
            }
            ++rxCnt;
        }
    }
    if (rxCnt != 3) {
        logSer.printf(PSTR("Rx cnt error, tx = 0x%02x\n"), val);
    }
    ++val;
    if (!val) {
        logSer.println("Starting over");
    }
}
