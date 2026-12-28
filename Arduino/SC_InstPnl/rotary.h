/*
 * Rotary encoder library for Arduino.
 */

#ifndef rotary_h
#define rotary_h

#include <Arduino.h>
#include <Adafruit_MCP23017.h>

// Enable this to emit codes twice per step.
#define HALF_STEP

// Enable weak pullups
#define ENABLE_PULLUPS

// Values returned by 'process'
// No complete step yet.
#define DIR_NONE 0x0
// Clockwise step.
#define DIR_CW 0x10
// Anti-clockwise step.
#define DIR_CCW 0x20

class Rotary
{
  public:
    Rotary(char, char);
    // Process pin(s)
    unsigned char process();
    unsigned char process(unsigned char pin1State, unsigned char pin2State);
    void setHalfstep(boolean _halfstep);

  private:
    unsigned char state;
    unsigned char pin1;
    unsigned char pin2;
    boolean halfstep = false;
};

#endif
