#include <SoftwareSerial.h>
#include <soc/soc_caps.h>

// For EspSoftwareSerial or hardware send/sink, connect D5 (rx) and D6 (tx).
// Hardware Serial2 (or Serial1 on 2-UART chips) defaults to D4 (rx), D3 (tx).
// For local hardware loopback, connect D5 (rx) to D3 (tx), D6 (tx) to D4 (rx).
// Hint: The logger runs at 9600bps so enableIntTx(true) can remain unchanged.

#ifndef D5
#if defined(CONFIG_IDF_TARGET_ESP32C3)
#define D8 5
#define D5 4
#define D7 7
#define D6 6
#define D4 3
#define D3 2
#elif defined(CONFIG_IDF_TARGET_ESP32H2)
#define D8 5
#define D5 4
#define D7 11
#define D6 10
#define D4 3
#define D3 2
#else
#define D8 5
#define D5 18
#define D7 23
#define D6 19
#define D4 17
#define D3 16
#endif
#endif

// Select one mode: HWLOOPBACK, HWSOURCESWSINK, or HWSOURCESINK
#define HALFDUPLEX 1
constexpr int IUTBITRATE = 19200;
constexpr EspSoftwareSerial::Config swSerialConfig = EspSoftwareSerial::SWSERIAL_8E1;
constexpr uint32_t hwSerialConfig = ::SERIAL_8E1;
constexpr bool invert = false;
constexpr int BLOCKSIZE = 16;

unsigned long start;
const char effTxTxt[] PROGMEM = "eff. tx: ";
const char effRxTxt[] PROGMEM = "eff. rx: ";
int txCount, rxCount, expected, rxErrors, rxParityErrors;
constexpr int ReportInterval = IUTBITRATE / 8;

#if (defined(SOC_UART_HP_NUM) && SOC_UART_HP_NUM > 2) || (defined(SOC_UART_NUM) && SOC_UART_NUM > 2)
#define EXTRA_HWSERIAL Serial2
#else
#define EXTRA_HWSERIAL Serial1
#endif

#if defined(HWLOOPBACK) || defined(HWSOURCESWSINK)
HardwareSerial& hwSerial(EXTRA_HWSERIAL);
EspSoftwareSerial::UART serialIUT;
#elif defined(HWSOURCESINK)
HardwareSerial& serialIUT(EXTRA_HWSERIAL);
#else
EspSoftwareSerial::UART serialIUT;
#endif
HardwareSerial& logger(Serial);

void setup() {
#if defined(HWLOOPBACK) || defined(HWSOURCESWSINK)
    hwSerial.begin(IUTBITRATE, hwSerialConfig, D4, D3, invert);
    hwSerial.setRxBufferSize(2 * BLOCKSIZE);
#elif defined(HWSOURCESINK)
    serialIUT.begin(IUTBITRATE, hwSerialConfig, D5, D6, invert);
    serialIUT.setRxBufferSize(2 * BLOCKSIZE);
#endif
#if !defined(HWSOURCESINK)
    serialIUT.begin(IUTBITRATE, swSerialConfig, D5, D6, invert, 2 * BLOCKSIZE);
#ifdef HALFDUPLEX
    serialIUT.enableIntTx(false);
#endif
#endif
    logger.begin(9600);
    logger.println(PSTR("Loopback example for EspSoftwareSerial"));
    start = micros();
    txCount = rxCount = rxErrors = rxParityErrors = 0;
    expected = -1;
}

unsigned char c = 0;

void loop() {
#ifdef HALFDUPLEX
    char block[BLOCKSIZE];
#endif
    char inBuf[BLOCKSIZE];
    for (int i = 0; i < BLOCKSIZE; ++i) {
#ifndef HALFDUPLEX
#ifdef HWSOURCESWSINK
        hwSerial.write(c);
#else
        serialIUT.write(c);
#endif
#ifdef HWLOOPBACK
        int avail = hwSerial.available();
        while ((0 == (i % 8)) && avail > 0) {
            int inCnt = hwSerial.read(inBuf, min(avail, min(BLOCKSIZE, hwSerial.availableForWrite())));
            hwSerial.write(inBuf, inCnt);
            avail -= inCnt;
        }
#endif
#else
        block[i] = c;
#endif
        c = (c + 1) % 256;
        ++txCount;
    }
#ifdef HALFDUPLEX
#ifdef HWSOURCESWSINK
    hwSerial.write(block, BLOCKSIZE);
#else
    serialIUT.write(block, BLOCKSIZE);
#endif
#endif
#ifndef HWSOURCESINK
    if (serialIUT.overflow()) { logger.println(PSTR("serialIUT.overflow")); }
#endif

    int inCnt;
    uint32_t deadlineStart;

#ifdef HWLOOPBACK
    deadlineStart = ESP.getCycleCount();
    inCnt = 0;
    while ((ESP.getCycleCount() - deadlineStart) < (1000000UL * 12 * BLOCKSIZE) / IUTBITRATE * 24 * ESP.getCpuFreqMHz()) {
        int avail = hwSerial.available();
        inCnt += hwSerial.read(&inBuf[inCnt], min(avail, min(BLOCKSIZE - inCnt, hwSerial.availableForWrite())));
        if (inCnt >= BLOCKSIZE) { break; }
        if (avail) deadlineStart = ESP.getCycleCount();
    }
    hwSerial.write(inBuf, inCnt);
#endif

    deadlineStart = ESP.getCycleCount();
    inCnt = 0;
    while ((ESP.getCycleCount() - deadlineStart) < (1000000UL * 12 * BLOCKSIZE) / IUTBITRATE * 8 * ESP.getCpuFreqMHz()) {
        int avail = (0 != (swSerialConfig & 070)) ? serialIUT.available() : serialIUT.read(inBuf, BLOCKSIZE);
        for (int i = 0; i < avail; ++i) {
            unsigned char r = (0 != (swSerialConfig & 070)) ? serialIUT.read() : inBuf[i];
            if (expected == -1) { expected = r; }
            else { expected = (expected + 1) % (1UL << (5 + swSerialConfig % 4)); }
            if (r != expected) { ++rxErrors; expected = -1; }
#ifndef HWSOURCESINK
            bool expectedParity = (swSerialConfig & 010) ? serialIUT.parityOdd(r) : serialIUT.parityEven(r);
            if (serialIUT.readParity() != expectedParity) { ++rxParityErrors; }
#endif
            ++rxCount;
            ++inCnt;
        }
        if (inCnt >= BLOCKSIZE) { break; }
        if (avail) deadlineStart = ESP.getCycleCount();
    }

    const uint32_t interval = micros() - start;
    if (txCount >= ReportInterval && interval) {
        uint8_t wordBits = (5 + swSerialConfig % 4) + static_cast<bool>(swSerialConfig & 070) + 1 + ((swSerialConfig & 0300) ? 1 : 0);
        logger.println(String(PSTR("tx/rx: ")) + txCount + PSTR("/") + rxCount);
        const long txCps = txCount * (1000000.0 / interval);
        const long rxCps = rxCount * (1000000.0 / interval);
        logger.print(String(FPSTR(effTxTxt)) + wordBits * txCps + PSTR("bps, ") + effRxTxt + wordBits * rxCps + PSTR("bps, ") + rxErrors + PSTR(" errors (") + 100.0 * rxErrors / (!rxErrors ? 1 : rxCount) + PSTR("%)"));
        if (0 != (swSerialConfig & 070)) {
            logger.print(PSTR(" (")); logger.print(rxParityErrors); logger.println(PSTR(" parity errors)"));
        } else {
            logger.println();
        }
        txCount = rxCount = rxErrors = rxParityErrors = 0;
        expected = -1;
        delay(1000UL * 12 * BLOCKSIZE / IUTBITRATE * 16);
        serialIUT.flush();
        start = micros();
    }
}
