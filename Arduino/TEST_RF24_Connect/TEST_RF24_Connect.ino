// BLACKPILL GENERIC

#include <SPI.h>
#include <nRF24L01.h>
#include <RF24.h>
#include <string.h>

SPIClass spi2(PB15, PB14, PB13); // MOSI, MISO, SCK
// SPIClass spi2(PB15, PB14, PB10); // MOSI, MISO, SCK
RF24 pRadio(PB2, PB10); // CE, CSN
// RF24 pRadio(PA12, PA11); // CE, CSN

const byte BASE_ADDR[6] = "12345";
const byte ROVER_ADDR[6] = "54321";

volatile uint8_t flags = 0;

void setup() {
  // put your setup code here, to run once:
  Serial.begin(115200);
  if (!pRadio.begin(&spi2)) {
      Serial.println("Init RF24 Failed");
  }

  pRadio.openWritingPipe(ROVER_ADDR);
  pRadio.openReadingPipe(1, BASE_ADDR);
  pRadio.setPALevel(RF24_PA_MAX);
  pRadio.setChannel(80);
  pRadio.setDataRate(RF24_250KBPS);
  pRadio.startListening();

  if (!pRadio.available())
  {
    Serial.println("Don't connect to RX...!!");
    Serial.println("Waiting.......");
  }

  delay(1000);
  pRadio.printDetails();
  pRadio.printStatus(flags);
}

void loop() {
  // put your main code here, to run repeatedly:

}
