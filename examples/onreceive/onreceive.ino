// Runs up to 115200bps with nearly zero errors using FreeRTOS task notifications / semaphores.
// Connect local D5 (RX) and D6 (TX) together for loopback, or wire to an external UART.

#include <SoftwareSerial.h>
#include <freertos/FreeRTOS.h>
#include <freertos/semphr.h>

#ifndef D5
#if defined(CONFIG_IDF_TARGET_ESP32C3)
#define D5 (4)
#define D6 (6)
#elif defined(CONFIG_IDF_TARGET_ESP32H2)
#define D5 (4)
#define D6 (10)
#else
#define D5 (18)
#define D6 (19)
#endif
#endif

#define BAUD_RATE 115200
#define MAX_FRAMEBITS (1 + 8 + 1 + 2)

EspSoftwareSerial::UART testSerial;
SemaphoreHandle_t rxSem = nullptr;

void IRAM_ATTR receiveHandler() {
    BaseType_t xHigherPriorityTaskWoken = pdFALSE;
    if (rxSem != nullptr) {
        xSemaphoreGiveFromISR(rxSem, &xHigherPriorityTaskWoken);
        if (xHigherPriorityTaskWoken == pdTRUE) {
            portYIELD_FROM_ISR();
        }
    }
}

void setup() {
    Serial.begin(115200);
    rxSem = xSemaphoreCreateBinary();

    testSerial.begin(BAUD_RATE, EspSoftwareSerial::SWSERIAL_8N1, D5, D6);
    // Only half duplex this way, but reliable TX timings for high bps
    testSerial.enableIntTx(false);
    testSerial.onReceive(receiveHandler);

    Serial.println(PSTR("\nSoftware serial onReceive() FreeRTOS event test started"));

    for (char ch = ' '; ch <= 'z'; ch++) {
        testSerial.write(ch);
    }
    testSerial.println();
}

void loop() {
    bool isRxPending = (rxSem != nullptr) && (xSemaphoreTake(rxSem, pdMS_TO_TICKS(1000)) == pdTRUE);
    auto avail = testSerial.available();
    if (isRxPending && !avail) {
        // event fired on start bit, wait until first stop bit of longest frame
        delayMicroseconds(1 + MAX_FRAMEBITS * 1000000 / BAUD_RATE);
        avail = testSerial.available();
    }
    if (!avail) {
        return;
    }
    // try to force to half-duplex
    decltype(avail) prev_avail;
    do {
        delayMicroseconds(1 + MAX_FRAMEBITS * 1000000 / BAUD_RATE);
        prev_avail = avail;
    } while (prev_avail != (avail = testSerial.available()));
    while (avail > 0) {
        testSerial.write(testSerial.read());
        avail = testSerial.available();
    }
    testSerial.println();
}

