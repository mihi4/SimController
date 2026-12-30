 #ifdef ESP
   #include <Joystick_ESP32S2.h>
 #else
   #include <Joystick.h>
 #endif


#include <Adafruit_MCP23017.h>
#include "RotaryEncOverMCP.h"
// #include "./rotary.h"

/* function prototypes */
void RotaryEncoderChanged(bool clockwise, int id);
void sendButtonKlick(uint8_t button);

// gobal vars
bool debug = true; // set to false after testing/devoloping
bool pulseMode = false;

/*************************************
*       Joystick config
**************************************/

#define JOYBUTTONS 96  // number of total joystick buttons
#define JOYHATSWITCHES 0
#define JOYHIDID 0x04

#define BUTTONDELAY 5

// #define DIRECT_INPUT  // uncomment, if any pins on the MC are directly connected to an input

Joystick_ Joystick = Joystick_(JOYHIDID, JOYSTICK_TYPE_JOYSTICK, JOYBUTTONS, JOYHATSWITCHES, true, true, true, true, false, false, false, false, false, false, false);
boolean joyButtons[JOYBUTTONS] = { 0 };


/*************************************
*       23017 mcp config
**************************************/

#define MCPNUM      3
#define MCPINPUTS   16
#define NOTUSED     255

#define MCPINSTR    0
#define MCPTWP      1
#define MCPMISC     2

/*
  addr 0 = A2 low , A1 low , A0 low  000
  addr 1 = A2 low , A1 low , A0 high 001
  addr 2 = A2 low , A1 high, A0 low  002
*/

Adafruit_MCP23017 mcp0;
Adafruit_MCP23017 mcp1;
Adafruit_MCP23017 mcp2;
Adafruit_MCP23017 mcps[MCPNUM] = { mcp0, mcp1, mcp2 };
byte mcpAdresses[MCPNUM] = {0, 1, 2 };

// status of mcp registers
uint16_t registerMcpCurrent[MCPNUM] = { 0, 0, 0, 0};
uint16_t registerMcpPrevious[MCPNUM] = { 0, 0, 0, 0};


/*******************************************
 *  Input Mapping Definition and Config
 *******************************************/

/***************************************
 *  define panel input parameters here
 ***************************************/

#define HSISTART 0
#define HSIBTNS 5
#define HSIHDG1 (HSISTART+1)
#define HSIHDG2 (HSISTART+2)
#define HSICRS1 (HSISTART+3)
#define HSICRS2 (HSISTART+4)

#define INSTRSTART (HSISTART+HSIBTNS)
#define INSTRBTNS 7
#define INSTHEADINGBTN1 (INSTRSTART+4) // Joystickbuttons for heading rotary
#define INSTHEADINGBTN2 (INSTRSTART+5)

#define FUELQTYSTART (INSTRSTART+INSTRBTNS)
#define FUELQTYBTNS 8

#define TWPSTART (FUELQTYSTART+FUELQTYBTNS)
#define TWPBTNS 6

#define MISCSTART (TWPSTART+TWPBTNS)
#define MISCBTNS 11

#define RWRSTART (MISCSTART+MISCBTNS)
#define RWRBTNS 3
#define RWRROTBTN1 (RWRSTART+1)  // Joystickbuttons for INT rotary
#define RWRROTBTN2 (RWRSTART+2)




// definitions of input type

#define IM_MULTI    0  // toggle switch (2- or 3-pos) that activates 2 or 3 different joystick buttons depending on position
#define IM_SINGLE   1  // usually a rotary switch, where each input position is one specific joystick button
#define IM_BUTTON   2  // push button, is "on" as long as it's pressed, even when "pulse" is selected

typedef struct InputMapping
{
  byte btnNum;
  uint8_t mode;  // does the input create only one button (rotary switch) or multiple (2/3way switch)
  boolean nextPositive; // if multiple, is the "off" button number +1 or -1 than btnNum
} InputMapping;

// Each input mapping is one input pin on a 23017
// if pin is not connected, set to NOTUSED
const InputMapping allMappings[MCPNUM][MCPINPUTS] = {
  {  /// INST + FUEL QTY ///

    // INST PANEL
    {INSTRSTART, IM_SINGLE, 0}, // ILS/TCN
    {INSTRSTART+1, IM_SINGLE, 0}, // TCN
    {INSTRSTART+2, IM_SINGLE, 0}, // NAV
    {INSTRSTART+3, IM_SINGLE, 0}, // ILS/NAV
    // HDG Rotary
    {INSTRSTART+4, IM_BUTTON, 0}, // INST rotary button
    {NOTUSED, 0, 0}, // INSTR rotary, separate function
    {NOTUSED, 0, 0}, // INSTR rotary, separate function

    {NOTUSED, IM_SINGLE, 0}, //

    // FUEL QTY PANEL
    // Rotary inputs (6)
    {INSTRSTART+9,  IM_SINGLE, 0}, // TEST
    {INSTRSTART+10,  IM_SINGLE, 0}, // NORM
    {INSTRSTART+11,  IM_SINGLE, 0}, // RSVR
    {INSTRSTART+12,  IM_SINGLE, 0}, // INT WING
    {INSTRSTART+13,  IM_SINGLE, 0}, // EXT WING
    {INSTRSTART+14,  IM_SINGLE, 0}, // EXT CTR
    {INSTRSTART+15,  IM_SINGLE, 0}, // 8th pin on rotary, not used on panel but available
    // WING FIRST
    {INSTRSTART+16, IM_MULTI , 1} // Toggle switch
  },
  {   ///// TWP + RWR /////
      // TWP
      {TWPSTART, IM_BUTTON, 0}, //
      {TWPSTART+1, IM_BUTTON, 0}, //
      {TWPSTART+2, IM_BUTTON, 0}, //
      {TWPSTART+3, IM_BUTTON, 0}, //
      {TWPSTART+4, IM_BUTTON, 0}, //
      {TWPSTART+5, IM_BUTTON, 0},
      {NOTUSED, 0, 0}, //
      {NOTUSED, IM_SINGLE, 0}, //

      // HSI
      {HSISTART, IM_BUTTON, 0}, // MODE button on HSI
      {NOTUSED, 0, 0}, // hsi hdg rot 1
      {NOTUSED, 0, 0}, // hdg rot 2
      {NOTUSED, 0, 0}, // crs hdg rot 1
      {NOTUSED, 0, 0} //  crs rot 2
      // RWR
      {RWRSTART, IM_BUTTON, 0}, // push button
      {NOTUSED, 0, 0}, // rwr rotary pos 1
      {NOTUSED, 0, 0}, // rwr rotary pos 2
      

  },
  { ///////   LEyebrows  /////////
    {MISCSTART, IM_BUTTON, 0},  // Master Caution
    {MISCSTART+1, IM_BUTTON, 0},  // F-ACKK
    {MISCSTART+2, IM_BUTTON, 0},  // IFF
    {MISCSTART+3, IM_BUTTON, 0},
    {MISCSTART+4, IM_BUTTON, 0},
    /// MISC ///
    {MISCSTART, IM_SINGLE, 0}, //
    {MISCSTART, IM_SINGLE, 0}, //
    {MISCSTART, IM_SINGLE, 0}, //
    {MISCSTART, IM_SINGLE, 0}, //
    {MISCSTART, IM_SINGLE, 0}, //
    {MISCSTART, IM_SINGLE, 0}, //
    {MISCSTART, IM_SINGLE, 0}, //
    {MISCSTART, IM_SINGLE, 0}, //
    {MISCSTART, IM_SINGLE, 0}, //
    {MISCSTART, IM_SINGLE, 0}, //
    {MISCSTART, IM_SINGLE, 0}, //
  }
};

/*************************************
*       Rotaries on MCP config
**************************************/

#define ENCNUM 4 // number of encoders over 23017, 1 on RWR, 1 on INSTR, 1 on HSI

/* Array of all rotary encoder and their pins and halfstep status*/

RotaryEncOverMCP rotaryEncoders[ENCNUM] = {
  RotaryEncOverMCP(&mcp0, 5, 6, &RotaryEncoderChanged, 0, false),
  RotaryEncOverMCP(&mcp1, 10, 11, &RotaryEncoderChanged, 1, false),
  RotaryEncOverMCP(&mcp1, 13, 14, &RotaryEncoderChanged, 2, false),
  RotaryEncOverMCP(&mcp1, 15, 16, &RotaryEncoderChanged, 3, false) 
};

uint8_t mcpRotaryButtons[ENCNUM][2] = {
    {INSTHEADINGBTN1, INSTHEADINGBTN2},
    {RWRROTBTN1, RWRROTBTN2},
    {HSIHDG1, HSIHDG2},
    {HSICRS1, HSICRS2}
};



/**********************
 *  common functions
 **********************/

void pulseJoystickButton(byte btnNum) {
  Joystick.setButton(btnNum, 1);
  Joystick.sendState();
  delay(BUTTONDELAY);
  Joystick.setButton(btnNum, 0);
  Joystick.sendState();
}

void RotaryEncoderChanged(bool ccw, int id) {
    if (ccw) {
      pulseJoystickButton(mcpRotaryButtons[id][0]);
    } else {
      pulseJoystickButton(mcpRotaryButtons[id][1]);
    }
}

/*
 calculate, which button should be updated based on the changed input, and pulse it
*/
void pulseMCPButtonValue(int mcp, int input) {

    boolean inputValue = !(mcps[mcp].digitalRead(input)); // get state of changed input, negate because of pinned to gnd
    InputMapping mapping = allMappings[mcp][input];
    byte baseBtnNum = mapping.btnNum;
    if (baseBtnNum != NOTUSED) {
        if (mapping.mode == IM_BUTTON) {  // if input is a button, don't pulse, keep it held
            joyButtons[baseBtnNum] = inputValue;
            exit;
        }

        byte button = baseBtnNum;
        if (mapping.mode == IM_MULTI) { // 2 or 3way switch connected to input
            button = baseBtnNum-1;  //
            if (mapping.nextPositive) button = baseBtnNum+1;
            // Serial.print("Button ");Serial.print(newBtnNum);Serial.print("-val:");Serial.println(valueToSet);
            if (inputValue) button = baseBtnNum;
            pulseJoystickButton(button);
        } else {  // rotary switch input changed
            if (inputValue) {  // is new value ON?
            pulseJoystickButton(button);
            }
        }
    }
}

/*
  Sets all buttons to the current value of the corresponding switch/button inputs
*/
void updateInputs()  {

    boolean first3pos = true;   // this sets true, if the first of a 3pos switch is ON

    for (byte mcp=0; mcp<MCPNUM; mcp++) { // iterate through all 23017s
        for (byte input=0; input<MCPINPUTS; input++) {
            boolean inputValue = !(mcps[mcp].digitalRead(input)); // get state of input, negate because of pinned to gnd
            InputMapping mapping = allMappings[mcp][input];
            byte baseBtnNum = mapping.btnNum;
            if (baseBtnNum != NOTUSED) {
                joyButtons[baseBtnNum] = inputValue;  // set base button of input to pin value (for buttons), now calculate if 2nd or middle pos must be set
                if (mapping.mode == IM_MULTI) { // 2 or 3way switch connected to input
                    if (mapping.nextPositive) { // is it the first position config? set middle/secondary pos to true temporarily
                        first3pos = inputValue;
                        joyButtons[baseBtnNum+1] = !inputValue;
                    } else {  // 3rd postition in a 3way switch is also OFF
                        if (!first3pos) { // first position is not ON
                            joyButtons[baseBtnNum-1] = !inputValue;
                            first3pos = false;
                        }
                    }
                }
            }
        }
    }
}
/*
  Checks, if any input on the mcps has changed and calls the pulseMCPButtonValue, if needed
*/
boolean checkMCPs() {
  // iterate through io registers from all 23017
  for (int i=0; i<MCPNUM; i++) {
    registerMcpCurrent[i] = mcps[i].readGPIOAB();
    //Serial.print(i);Serial.print(": regCurrent is "); // Serial.println(registerMcpCurrent[i]);
    if (registerMcpCurrent[i] != registerMcpPrevious[i]) {
      if (!pulseMode) {
        registerMcpPrevious[i] = registerMcpCurrent[i];
        return true; // let updateInputs routine do it's job in continuous MODE
      }
      // check, which bits have changed and set button values
      for (int x = 0; x < MCPINPUTS; x++) {
        if ((registerMcpCurrent[i] & (1 << x)) != (registerMcpPrevious[i] & (1 << x))) { // x = position of changed bit, check if it's MSB or LSB
          // call routine to check the input and set the specific button
          // send parameters i (mcp) and x (mcp input)
          pulseMCPButtonValue(i, x);
        }
      }
      registerMcpPrevious[i] = registerMcpCurrent[i];
    }
  }
  return false;
}

void updateJoystick() {

  // set Joystickbuttons according to array
  for (int i=0; i<JOYBUTTONS; i++) {
    Joystick.setButton(i, joyButtons[i]);
  }
  Joystick.setXAxis(0);
  Joystick.setYAxis(0);
  Joystick.setZAxis(0);
  Joystick.setRxAxis(0);
  Joystick.sendState();

}

/*************************************
 *   need a configuration mode?
 ************************************/

#define CONFIG   // comment, if not needed

#ifdef CONFIG

    //#define CFGMCP 0  // if config input is on an 23017, use this ID, otherwise comment out and use direct pin
    #define CFGPIN 0
    #define LEDPIN 17
    #define CONFIGHOLDTIME 2000

    bool configMode = false;
    bool oldTestPos = false;
    bool testPosState;

    unsigned long lastConfigCheckTime = 0;
    unsigned long ledBlinkPrevious = 0;
    bool ledState = LOW;

#endif



#ifdef CONFIG
void checkConfigSwitch() {
  unsigned long time = millis();

  #ifdef CFGMCP
    bool testPos = mcps[CFGMCP].digitalRead(CFGPIN);
  #else
    bool testPos = digitalRead(CFGPIN);
  #endif

  /*
  this part of the routine uses the already given millis() to let the internal LED blink for debug reasons
  long if pulseMode is ON, fast if OFF
  but only, if configMode is enabled
  */
  if (configMode) {
      unsigned long interval = 300 + 1000*pulseMode;
        if(time - ledBlinkPrevious > interval) {
            // save the last time you blinked the LED
            ledBlinkPrevious = time;
            if (ledState == LOW)
             	  ledState = HIGH;
            else
             	  ledState = LOW;
        }
  } else {
      ledState = LOW;
  }
  digitalWrite(LEDPIN, ledState);

  if (testPos != oldTestPos) {
    lastConfigCheckTime = millis();
  }
  if((millis() - lastConfigCheckTime) > CONFIGHOLDTIME)
  {
    if (testPos != testPosState) {
      testPosState = testPos;
      if (!testPosState) configMode = !configMode;
    }

  }
  //lastConfigCheckTime = time;
  oldTestPos = testPos;
}
#endif


/*************************************
*     config for direct input buttons/rotaries 
**************************************/
#ifdef DIRECT_INPUT

  #define HSIPINNUM 5
  #define HSIMODEPIN 4
  byte hsiPins[HSIPINNUM]={HSIMODEPIN,5,6,7,8};

  Rotary rotHead = Rotary(5,6);
  Rotary rotCrs = Rotary(7,8);

  void checkHSI() {
      boolean inputValue = (!digitalRead(HSIMODEPIN));
      joyButtons[HSISTART] = inputValue;

      unsigned char result = rotHead.process();
      if (result) {
          if (result == DIR_CW) {
              pulseJoystickButton(HSISTART+1);
              if (debug) Serial.println("one");
          } else {
              pulseJoystickButton(HSISTART+2);
              if (debug) Serial.println("two");
          }
      }
      result = rotCrs.process();
      if (result) {
          if (result == DIR_CW) {
              pulseJoystickButton(HSISTART+3);
              if (debug) Serial.println("three");
          } else {
              pulseJoystickButton(HSISTART+4);
              if (debug) Serial.println("four");
          }
      }
  }

#endif

void setup_Joystick() {

// routine for direct input pins
#ifdef DIRECT_INPUT
  for (int i=0; i<5; i++) {
    pinMode(hsiPins[i], INPUT_PULLUP);
  }
#endif

  // inititalize 23017s
  for (int i = 0; i<MCPNUM; i++) {
    mcps[i].begin(mcpAdresses[i]);
    for (int x = 0; x<MCPINPUTS; x++) {
      mcps[i].pinMode(x, INPUT);
      mcps[i].pullUp(x, HIGH);
    }
  }

  #ifdef CONFIG // config mode needed?
    #ifndef CFGMCP
      pinMode(CFGPIN, INPUT_PULLUP);
    #endif
  #endif

  Joystick.begin(false);
}

void update_Joystick() {
  // put your main code here, to run repeatedly:
  if (checkMCPs()) updateInputs(); //checkMCPs();
  updateJoystick();

  //delay(10); // only input reading does not need high performance, let chip rest
}
