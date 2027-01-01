// F-16 - Standby Attitude Indicator (SAI) display
// in use: ESP32S3 chipset and round 1.28 inch GC9A01 SPI display

// SAI pitch trim -> potentiometer still tbd during physical design
#include <TFT_eSPI.h>	// Library has to be adjusted for the display driver and resolution in use !!!
#include <SPI.h>
#include "SAI_graphics_8bit.h"	// self made bitmaps for the SAI: ColorDepth 16bit

// Easily to remember names for the bitmaps in use
  #define BAND SAI_band		// whole SAI scale
  #define BANK_B SAI_bank_b	// bank indication (black stripe bottom of the scale)
  #define BANK_T SAI_bank_t	// bank indication (blue stripe top of the scale)
  #define WING SAI_wing		// indication of the horizontal bar (aircraft symbol)
  #define FLAG SAI_flag		// OFF flag

/*/ Easily to remember names for the encoder
#define pitchTrimA 37
#define pitchTrimB 36
#define sadiCage 35
*/

// Definition of the instrument Layers (Sprites)
/*  TFT_eSPI tft=TFT_eSPI();
  TFT_eSprite gaugeBack = TFT_eSprite(&tft);
  TFT_eSprite band = TFT_eSprite(&tft);
  TFT_eSprite bank_b = TFT_eSprite(&tft);
  TFT_eSprite bank_t = TFT_eSprite(&tft);
  TFT_eSprite wing = TFT_eSprite(&tft);
  TFT_eSprite flag = TFT_eSprite(&tft);
*/ 

  TFT_eSPI tft=TFT_eSPI();
    TFT_eSprite gaugeBack = TFT_eSprite(&tft); // 240x240 Finales Bild
    TFT_eSprite horizon   = TFT_eSprite(&tft); // 240x240 Kombiniert: Band + Bank_B + Bank_T
    TFT_eSprite wing      = TFT_eSprite(&tft); // 240x30  Flugzeugsymbol
    TFT_eSprite flag      = TFT_eSprite(&tft); // 62x80   OFF-Flagge


bool adiDirty = true;
bool pitchDirty = true;
unsigned long lastAdiDraw = 0;

// Startup values to center the SAI display
  int16_t  SaiPitch = 421;  // set SAI band to center: 1012(bitmap height) - 170(Sprite height) = 842 -> 842 / 2 = 421 px (y-direction)
  int16_t  SaiBank = 0;  // level: 0°
  int16_t  SaiPitchAdj = 115;  // set adjustment to center: 115 px
  int16_t  SaiWarningFlag = 0; // set warning flag: ON (65535 = rotation 0°); OFF (0 = rotation -25°)

// setup PWM for the Backlighting
  const int pwmFreq = 12000;		// works best with 12000 Hz
  const int pwmResolution = 8;  	// 8bit PWM signal from 0 to 255
  const int pwmLedChannelTFT = 0;	// PWM Channel 1
  int brightness = 100;			// startup brightness value

  bool lastFlagBit = 0;

void updateHorizonSprite() {
  horizon.fillSprite(TFT_BLACK);
  // 1. Pitch-Band in die Mitte (y = 35 bis 205)
  horizon.pushImage(20, 35 - SaiPitch, 200, 1012, (uint16_t*)BAND, 8);
  // 2. Oberen und unteren Bank-Streifen direkt darüber/darunter starr mit einzeichnen
  horizon.pushImage(0, 0,   240, 35, (uint16_t*)BANK_T, 8);
  horizon.pushImage(0, 205, 240, 35, (uint16_t*)BANK_B, 8);
}

void initSpritesOnce() {
  // Sprites zwingend im schnellen internen DRAM halten (nicht im langsamen PSRAM!)
  gaugeBack.setAttribute(PSRAM_ENABLE, false);
  horizon.setAttribute(PSRAM_ENABLE, false);
  wing.setAttribute(PSRAM_ENABLE, false);
  flag.setAttribute(PSRAM_ENABLE, false);

  gaugeBack.setColorDepth(8);
  gaugeBack.createSprite(240, 240);
  gaugeBack.setPivot(120, 120);

  horizon.setColorDepth(8);
  horizon.createSprite(240, 240);
  horizon.setPivot(120, 120);
  updateHorizonSprite();

  wing.setColorDepth(8);
  wing.createSprite(240, 30);
  wing.pushImage(0, 0, 240, 30, (uint16_t*)WING, 8);

  flag.setColorDepth(8);
  flag.createSprite(62, 80);
  flag.setPivot(0, 80);
  flag.pushImage(0, 0, 62, 80, (uint16_t*)FLAG, 8);
}

void plotGauge() {
  gaugeBack.fillSprite(TFT_BLACK);

  // NUR NOCH EINE einzige Rotation für den gesamten Horizont!
  horizon.pushRotated(&gaugeBack, SaiBank);

  // Wing ohne teure 0°-Rotation direkt kopieren (Y-Position angepasst an SaiPitchAdj)
  wing.pushToSprite(&gaugeBack, 0, 110 - (SaiPitchAdj - 110), 0x00);

  if (SaiWarningFlag > -20) {
    gaugeBack.setPivot(0, 125);
    flag.pushRotated(&gaugeBack, SaiWarningFlag, 0x00);
    gaugeBack.setPivot(120, 120);
  }

  tft.startWrite();
  gaugeBack.pushSprite(0, 0);
  tft.endWrite();
}

void updateGauge(bool pitchChanged) {
  if (pitchChanged) {
    updateHorizonSprite();
  }
  plotGauge();
}


void ServiceBackupADI() {
  if (adiDirty && (millis() - lastAdiDraw >= 30)) { // max. ~33 FPS
    lastAdiDraw = millis();
    adiDirty = false;
    if (pitchDirty) {
      pitchDirty = false;
      updateHorizonSprite();
    }
    plotGauge();
  }
}


void setupBackupADI() {
  tft.init();
  tft.setRotation(0);
  tft.fillScreen(0x0000);
  tft.setPivot(120, 120);

  initSpritesOnce();
  plotGauge();
}

void UpdateBackupADI(byte p) {
  if (vars[p]->number == ADIPITCH) {
    int16_t newPitch = map(vars[p]->value.valI, 0, 65535, 850, 4);
    if (newPitch != SaiPitch) {
      SaiPitch = newPitch;
      pitchDirty = true;
      adiDirty = true;
    }
  } 
  else if (vars[p]->number == ADIROLL) {
    int16_t newBank = map(vars[p]->value.valI, 0, 65535, 180, -180);
    if (newBank != SaiBank) {
      SaiBank = newBank;
      adiDirty = true;
    }
  } 
  else if (vars[p]->number == INSTRUMENTBITS) {
    bool newFlagBit = (vars[p]->value.valI & INSTBUPADIOFFFLAG);
    if (newFlagBit != lastFlagBit) {
      SaiWarningFlag = map(newFlagBit, 0, 1, -25, 0);
      lastFlagBit = newFlagBit;
      adiDirty = true;
    }
  }

   ServiceBackupADI();
}

