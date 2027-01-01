// F-16 - Standby Attitude Indicator (SAI) display
// in use: ESP32S3 chipset and round 1.28 inch GC9A01 SPI display

// SAI pitch trim -> potentiometer still tbd during physical design
#include <TFT_eSPI.h>	// Library has to be adjusted for the display driver and resolution in use !!!
#include <SPI.h>
#include "SAI_graphics.h"	// self made bitmaps for the SAI: ColorDepth 16bit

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
  TFT_eSPI tft=TFT_eSPI();
  TFT_eSprite gaugeBack = TFT_eSprite(&tft);
  TFT_eSprite band = TFT_eSprite(&tft);
  TFT_eSprite bank_b = TFT_eSprite(&tft);
  TFT_eSprite bank_t = TFT_eSprite(&tft);
  TFT_eSprite wing = TFT_eSprite(&tft);
  TFT_eSprite flag = TFT_eSprite(&tft);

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

// ---------- FUNCTIONS declaration ----------



// ---------- EINMALIGE INITIALISIERUNG IN SETUP ----------
void initSpritesOnce() {
  // 1. Hintergrund-Canvas (240x240)
  gaugeBack.setColorDepth(16);
  gaugeBack.createSprite(240, 240);
  gaugeBack.setPivot(120, 120);

  // 2. Pitch-Band (240x170)
  band.setColorDepth(16);
  band.createSprite(240, 170);
  band.setPivot(120, 85);
  band.fillSprite(TFT_BLACK);
  band.pushImage(20, -SaiPitch, 200, 1012, BAND);

  // 3. Bank-Streifen Unten (statisch!)
  bank_b.setColorDepth(16);
  bank_b.createSprite(240, 35);
  bank_b.setPivot(120, -85);
  bank_b.pushImage(0, 0, 240, 35, BANK_B);

  // 4. Bank-Streifen Oben (statisch!)
  bank_t.setColorDepth(16);
  bank_t.createSprite(240, 35);
  bank_t.setPivot(120, 120);
  bank_t.pushImage(0, 0, 240, 35, BANK_T);

  // 5. Flugzeug-Symbol / Wing (statisch!)
  wing.setColorDepth(16);
  wing.createSprite(240, 30);
  wing.setPivot(120, SaiPitchAdj - 110);
  wing.fillSprite(TFT_TRANSPARENT);
  wing.pushImage(0, 0, 240, 30, WING);

  // 6. OFF-Flagge (statisch!)
  flag.setColorDepth(16);
  flag.createSprite(62, 80);
  flag.setPivot(0, 80);
  flag.fillSprite(0x0000);
  flag.pushImage(0, 0, 62, 80, FLAG);
}

// ---------- SCHNELLES ZEICHNEN IM LOOP ----------
void plotGauge() {
  gaugeBack.fillSprite(TFT_BLACK);
  gaugeBack.setPivot(120, 120);

  bank_b.pushRotated(&gaugeBack, SaiBank);
  bank_t.pushRotated(&gaugeBack, SaiBank);
  band.pushRotated(&gaugeBack, SaiBank);
  wing.pushRotated(&gaugeBack, 0, 0x0000);

  if (SaiWarningFlag > -20) {
    gaugeBack.setPivot(0, 125);
    flag.pushRotated(&gaugeBack, SaiWarningFlag, 0x0000);
    gaugeBack.setPivot(120, 120);
  }

  tft.startWrite();
  gaugeBack.pushSprite(0, 0);
  tft.endWrite();
}

void updateGauge(bool pitchChanged) {
  // Nur wenn sich der Pitch geändert hat, das Band neu positionieren
  if (pitchChanged) {
    band.fillSprite(TFT_BLACK);
    band.pushImage(20, -SaiPitch, 200, 1012, BAND);
  }
  plotGauge();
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
      updateGauge(true);
    }
  } 
  else if (vars[p]->number == ADIROLL) {
    int16_t newBank = map(vars[p]->value.valI, 0, 65535, 180, -180);
    if (newBank != SaiBank) {
      SaiBank = newBank;
      updateGauge(false);
    }
  } 
  else if (vars[p]->number == INSTRUMENTBITS) {
    bool newFlagBit = (vars[p]->value.valI & INSTBUPADIOFFFLAG);
    if (newFlagBit != lastFlagBit) {
      SaiWarningFlag = map(newFlagBit, 0, 1, -25, 0);
      lastFlagBit = newFlagBit;
      updateGauge(false);
    }
  }
}

