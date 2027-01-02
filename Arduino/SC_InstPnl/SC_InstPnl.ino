#include <Arduino.h>
#include <SPI.h>
#include "f16common.h"

/*
Variable model
==============
number: number of variable as configured in f16common.h
module: number of the hardware modul to use, also configured in f16common.h
modIndex: if more modules of same hardware are used, they will be configured in an array, this configures the index position in it
valIndex: can be used as single bit value to change in a LED module... let's see, how we're going to use it :-)
Type: one of CHAR, INT, LONG, STRING
*/
struct f16var {
    uint8_t number;
    uint8_t module;
    uint8_t modIndex;
    uint8_t valIndex;

    enum Type {
        CHAR   = 0,
        INT    = 1,
        LONG   = 2,
        STRING = 3
    } type;

    union Value {
        uint8_t  valC;
        uint16_t valI; // Garantiert 2 Bytes (wie beim Mega)
        uint32_t valL; // Garantiert 4 Bytes
        String*  valString;
    } value;

    f16var(uint8_t number, uint8_t module, uint8_t modIndex, uint8_t valIndex, Type type)
        : number(number), module(module), modIndex(modIndex), valIndex(valIndex), type(type) {}

    virtual ~f16var() {} // Wichtig für sauberes Aufräumen von f16varS
};

struct f16varC : public f16var {
    f16varC(uint8_t number, uint8_t module, uint8_t modIndex, uint8_t valIndex, uint8_t value)
        : f16var(number, module, modIndex, valIndex, CHAR) {
        this->value.valC = value;
    }
};

struct f16varI : public f16var {
    f16varI(uint8_t number, uint8_t module, uint8_t modIndex, uint8_t valIndex, uint16_t value)
        : f16var(number, module, modIndex, valIndex, INT) {
        this->value.valI = value;
    }
};

struct f16varL : public f16var {
    f16varL(uint8_t number, uint8_t module, uint8_t modIndex, uint8_t valIndex, uint32_t value)
        : f16var(number, module, modIndex, valIndex, LONG) {
        this->value.valL = value;
    }
};

struct f16varS : public f16var {
    f16varS(uint8_t number, uint8_t module, uint8_t modIndex, uint8_t valIndex, const char* value)
        : f16var(number, module, modIndex, valIndex, STRING) {
        this->value.valString = new String(value);
    }

    ~f16varS() override {
        delete value.valString;
    }
};

//////////////////////////////
// function definitions
//////////////////////////////

bool checkBit(unsigned long var, unsigned long bit);
void setupModules();
void fastUpdate();

unsigned int power(unsigned int base, unsigned int exp) {
	int retVal = 1;
	for (int x=0; x<exp; x++) {
		retVal *= base;
	}
	return retVal;
}

///////////////////////////////
//       global vars
///////////////////////////////

unsigned long lastDEDUpdate = 0;
boolean varsChanged = false;
boolean debugmode = false;

char lastParsedVar;

// only for debugging
unsigned long debugtime =0;
unsigned long gap = 0;


//////////////////////////////
//   Parameter for displays
//////////////////////////////
// Common Reset-Pin for displays
#define COMMON_RST 14

// Bus 2 Pins for U8g2 (Hardware-SPI)
#define OLED_CLK   17
#define OLED_MOSI  18

#define CS_GC9A01   10
#define CS_FFI      6
#define CS_DED      15
//////////////////////////////
//        includes
//////////////////////////////

#include "SC_UserConfig.h"
#include "SCComms.h"

#ifdef MIJOYSTICK
	#include "SC_Joystick.h"
#endif
#ifdef BUPADI
	#include "SC_backupADI.h"
#endif
#ifdef MIMAGSWITCH
	#include "SC_Magswitch.h"
#endif

#ifdef DED_PFL
	#include "SC_DED_PFL.h"
#endif
#ifdef LED_MM5451
	#include "SC_LED_MM5451.h"
#endif
#ifdef SSegMAX7219
	#include "SC_SSegMAX7219.h"
#endif
 #ifdef ServoMotor
  #include "SC_Servo.h"
 #endif
 #ifdef StepperX27
  #include "SC_StepperX27.h"
 #endif
//Steppermotor ControllerBoard settings
#ifdef StepperVID
  //  #include "SC_StepperVID.h"
  #include "SC_StepperAX120.h"
#endif

 //7Segment settings TM1637 tube
#ifdef SSegTM1637
  #include "SC_SSegTM1637.h"
#endif
//PWM Shield for Servos settings
#ifdef ServoPWM
  #include "SC_ServoPWMShield.h"
#endif
//Steppermotor settings
#ifdef StepperBYJ
  #include "SC_Stepper28BYJ48.h"
#endif

//Compass setting
#ifdef CompassX27
  #include "SC_CompassX27.h"
#endif

//Altimeter setting
#ifdef AltimeterX27
  #include "SC_AltimeterX27.h"
  #include "AltimeterInternal.h"
#endif
//motor poti settings
#ifdef MotorPoti
  #include "SC_MotorPoti.h"
#endif
#ifdef OLED
  #include "SC_OLED.h"
#endif
#ifdef SpeedBrake
  #include "SC_SBI.h"
#endif
#ifdef FuelFlowIndicator
  #include "SC_FF.h"
#endif

//rotary encoders
#ifdef RotEncoder
  #include "SC_Encoder.h"
#endif




//////////////////////////////
// function imlementations
//////////////////////////////
bool checkBit(unsigned long var, unsigned long bit) {
  if (var & bit) return true;
  return false;
}

void setupModules() {
  #ifdef BUPADI
    setupBackupADI();
  #endif
  #ifdef MIMAGSWITCH

  #endif

  #ifdef LED_MM5451
    SetupLED_MM5451();
  #endif
  #ifdef SSegMAX7219
    SetupMax7219();
  #endif
  #ifdef ServoMotor
    SetupServo();
  #endif
  #ifdef StepperX27
    SetupStepperX27();
  #endif
  #ifdef DED_PFL
    SetupDED();
  #endif
  #ifdef LCD                            //LCD setup begin
   SetupLCD();
  #endif                                //LCD setup end
  #ifdef SSegTM1637                     //7-segment-display TM1637 setup begin
   SetupTM1637();
  #endif                                //7-segment-display TM1637 setup end
  #ifdef ServoPWM                       //servo PWM shield setup begin
    SetupServoPWM();
  #endif                                //servo PWM shield setup end
  #ifdef StepperBYJ                     //stepper setup begin
   //SetupStepperBYJ();
  #endif                                //stepper setup end
  #ifdef StepperVID                     //stepper on controller board setup begin
   SetupStepperVID();
  #endif                                //stepper setup end
  #ifdef CompassX27                     //Compass setup start
   SetupCompassX27();
  #endif                                //Compass setup end
  #ifdef AltimeterX27                   //Altimeter setup start
   SetupAltimeterX27();
   SetupAltimeterKnob();
  #endif                                //Altimeter setup end
  #ifdef MotorPoti                      //MotorPoti setup begin
    SetupMotorPoti();
  #endif                                //MotorPoti setup end
  #ifdef OLED                           //OLED setup begin
    SetupOLED();
  #endif                                //OLED setup end
  #ifdef SpeedBrake                     //SBI setup begin
    SetupSBI();
  #endif                                //SBI setup end
  #ifdef FuelFlowIndicator              //FFI setup begin
   SetupFFI();
  #endif                                //FFI setup end
  #ifdef RotEncoder                     //Rotary encoder setup begin
   SetupEncoder();
  #endif                                //Rotary encoder setup end

}

///Call for another update of the motors to allow for fast, fluent movement
void fastUpdate()
{
  #ifdef ServoMotor
    Servo_FastUpdate();
  #endif

  #ifdef ServoPWM
    ServoPWM_FastUpdate();
  #endif

  #ifdef StepperVID
    StepperVID_FastUpdate();
  #endif

  #ifdef StepperX27
    StepperX27_FastUpdate();
  #endif

  #ifdef Stepper28BYJ48
    Stepper28BYJ48_FastUpdate();
  #endif

  #ifdef CompassX27
    CompassX27_FastUpdate();
  #endif

  #ifdef AltimeterX27
    AltimeterX27_FastUpdate();
  #endif

  #ifdef MotorPoti
    MotorPoti_FastUpdate();
  #endif
}


void outputVars() {

  int i = lastParsedVar;
  switch (vars[i]->module) {
    #ifdef LED_MM5451
    case MODMM5451:
      UpdateLED_MM5451(i);
      break;
    #endif
    #ifdef ServoMotor
    case MODSERVO:
      UpdateServo(i);
      break;
    #endif
    #ifdef SSegMAX7219
    case MODMAX7219:
      UpdateMAX7219(i);
      break;
    #endif
    #ifdef StepperX27
    case MODX27:
      UpdateStepperX27(i);
      break;
    #endif
    #ifdef DED_PFL
    case MODDED:
      if (millis() > lastDEDUpdate + DEDUPATEINTERVALL) {
          UpdateDED();
          lastDEDUpdate = millis();
      }
      break;
    #endif
    #ifdef SSegTM1637
    case MODTM1637:   //7-Segment display TM1637
      UpdateTM1637(i);
      break;
    #endif
    #ifdef ServoPWM
      case MODSERVOPWM: //Servo on PWM Shield
        UpdateServoPWM(i);
        break;
    #endif
    #ifdef StepperBYJ
      case MODSTEPBYJ: //Stepper Motor
        UpdateStepperBYJ(i);
        break;
    #endif
    #ifdef HDSP253X
      case MODHDSP253X: //Stepper Motor
        UpdateHDSP253X(i);
        break;
    #endif
    #ifdef StepperVID
      case MODX27VID: //one to four Servos on a VID6606 board
        UpdateStepperVID(i);
        break;
    #endif
    #ifdef CompassX27
      case MODCOMPASS: //compass driven by X-class stepper motor
        UpdateCompassX27(i);
        break;
    #endif
	  #ifdef AltimeterX27
      case MODALTIMETER: //altimeter needle driven by X-class stepper motor
        UpdateAltimeterX27(i);
        break;
    #endif
    #ifdef MotorPoti
      case MODMOTORPOTI: //MotorPoti
        UpdateMotorPoti(i);
        break;
    #endif

    #ifdef OLED
      case MODOLED: //generic OLED
        UpdateOLED(i);
        break;
    #endif

    #ifdef SpeedBrake
      case MODSPEEDBRK: //Speedbrake OLED
        UpdateSBI(i);
        break;
    #endif

    #ifdef FuelFlowIndicator
      case MODFFI: //FFI OLED
        UpdateFFI(i);
        break;
    #endif

    #ifdef BUPADI
      case MODBUPADI:
        UpdateBackupADI(i);
        break;
    #endif


  }
  varsChanged = false;

}


//////////////////////////////
// setup and loop
//////////////////////////////

void setup() {
  // put your setup code here, to run once:
	SERIALCOM.begin(BAUDRATE);
	while (!SERIALCOM) {}
	SERIALCOM.println("Simcontroller starting");

	// 1. Alle CS-Pins sofort auf HIGH (alle Displays inaktiv)
  pinMode(10, OUTPUT); digitalWrite(10, HIGH); // GC9A01 CS
  pinMode(6,  OUTPUT); digitalWrite(6,  HIGH); // SH1106 CS
  pinMode(15, OUTPUT); digitalWrite(15, HIGH); // SSD1322 CS

  // 2. Gemeinsamer Hardware-Reset für alle 3 Displays gleichzeitig
  pinMode(COMMON_RST, OUTPUT);
  digitalWrite(COMMON_RST, HIGH);
  delay(10);
  digitalWrite(COMMON_RST, LOW);
  delay(20);
  digitalWrite(COMMON_RST, HIGH);
  delay(50);


    // 2. Gemeinsamer Hardware-Reset für alle 3 Displays gleichzeitig
    pinMode(COMMON_RST, OUTPUT);
    digitalWrite(COMMON_RST, HIGH);
    delay(10);
    digitalWrite(COMMON_RST, LOW);
    delay(20);
    digitalWrite(COMMON_RST, HIGH);
    delay(50);

    // 3. Hardware-SPI Bus 2 (FSPI) auf Pins 17 (CLK) und 18 (MOSI) legen
    SPI.begin(OLED_CLK, -1, OLED_MOSI, -1);

	setupModules();

	sprintf(rbMsg, "InstPanel Setup Done");
	sendReadBackString(rbMsg);

    sendConnectReply();
}

void loop() {

  fastUpdate();
  ReadSerial();
  fastUpdate();
  // showNewData();
  parseSerialCommand();
  fastUpdate();
  if (varsChanged) outputVars();
  fastUpdate();
  #ifdef MIJOYSTICK
    updateJoystick();
  #endif
  delayMicroseconds(150);

}
