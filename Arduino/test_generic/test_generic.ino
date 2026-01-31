#include <Wire.h>
#include "Adafruit_MAX1704X.h"

HardwareSerial SerialLog(PA10, PA9);
Adafruit_MAX17048 maxlipo;

void setup() {
  // 1. Cấu hình SerialLog trên chân PA9 (TX) và PA10 (RX)
  // SerialLog.setTx(PA9);
  // SerialLog.setRx(PA10);
  SerialLog.begin(115200);
  pinMode(PA1, OUTPUT);
  // Chờ Serial ổn định
  delay(2000);
  
  // 2. Kiểm tra lại thông số xung nhịp (Lúc này phải hiện 25MHz / 100MHz)
  SerialLog.println(F("--- KIỂM TRA HỆ THỐNG ---"));
  SerialLog.print(F("HSE Khai bao: ")); SerialLog.print(HSE_VALUE / 1000000); SerialLog.println(F(" MHz"));
  SerialLog.print(F("CPU Clock: ")); SerialLog.print(HAL_RCC_GetSysClockFreq() / 1000000); SerialLog.println(F(" MHz"));

  pinMode(PB6, INPUT_PULLUP);
  pinMode(PB7, INPUT_PULLUP);
  // 3. Cấu hình I2C trên PB6 (SCL) và PB7 (SDA)
  
  Wire.setSCL(PB6);
  Wire.setSDA(PB7);
  Wire.begin();

  // 4. Khởi tạo cảm biến (BẮT BUỘC PHẢI CẮM PIN VÀO MODULE)
  if (!maxlipo.begin(&Wire)) {
    SerialLog.println(F("Khong tim thay MAX17048! Kiem tra Pin va Tro keo len (Pull-up)."));
  } else {
    SerialLog.print(F("Tim thay MAX17048! ID: 0x"));
    SerialLog.println(maxlipo.getChipID(), HEX);
  }
}

void loop() {
  digitalWrite(LED_BUILTIN, HIGH);  // turn the LED on (HIGH is the voltage level)
  delay(1000);                      // wait for a second
  digitalWrite(LED_BUILTIN, LOW);   // turn the LED off by making the voltage LOW
  delay(1000);  
  if (maxlipo.begin(&Wire)) {
    SerialLog.print(F("Dien ap Pin: ")); SerialLog.print(maxlipo.cellVoltage(), 3); SerialLog.println(F(" V"));
    SerialLog.print(F("Phan tram Pin: ")); SerialLog.print(maxlipo.cellPercent(), 1); SerialLog.println(F(" %"));
  }
  
  // Nháy LED PA1 để biết MCU đang sống
  digitalWrite(PA1, !digitalRead(PA1));
  delay(2000);
}
