#include "ports.h"

using namespace alibvr::ports;

int main(void) {
  // «PORTS_DDR_PORT_PIN[^ *,]»
  typedef PIN_C2 Pin_In;   // Give PIN_C2 a meaningful name.

  // Use your favorite way of setting DDR of pin C2:
  Pin_In::DDR = 0;         // PIN_C2::DDR = 0; would work as well.
  Pin_In::DDR = alibvr::ports::DataDirection::Read;  // Use the (safer) provided enum.
  Pin_In::setDD(alibvr::ports::DataDirection::Read); // Equivalent to the previous line.

  Pin_In::setToInput(alibvr::ports::PullUp::HighZ);  // Sets DDR and then PORT (pullup).

  bool i = Pin_In::PIN;    // Read a value.
  /*¤*/
  
  // «DDRB[^ *,]»
  DDRB &= ~(_BV(2));
  /*¤*/
  
  // «PIN_B2[^ *,]»
  PIN_B2::DDR = 0;
  /*¤*/
  
  // «PIN_DDR_Ex1[^ *,]»
  PIN_C3::DDR = DataDirection::Input;
  /*¤*/
  
  // «PIN_DDR_Ex2[^ *,]»
  bool currentDDR = PIN_C3::DDR;
  /*¤*/
  if (!currentDDR) currentDDR = true;
  
  // «PIN_DDR_Ex3[^ *,]»
  DataDirection currentDDR2 = PIN_C3::DDR;
  /*¤*/
  if (currentDDR2 == DataDirection::Input) currentDDR2 = DataDirection::Output;
  
  // «PIN_PORT_Ex1[^ *,]»
  PIN_ADC4::PORT = 1;
  /*¤*/
  
  // «PIN_PORT_Ex2[^ *,]»
  bool currentPort = PIN_ADC4::PORT;
  /*¤*/
  if (currentPort) currentPort = false;
  
  // «PIN_PORT_Ex3[^ *,]»
  PullUp currentPullUp = PIN_ADC4::PORT;
  /*¤*/
  if (currentPullUp == PullUp::HighZ) currentPullUp = PullUp::Off;
  
  // «PIN_PORT_Ex4[^ *,]»
  PIN_C3::PORT = PullUp::HighZ;
  /*¤*/
  
  // «PIN_PIN_Ex1[^ *,]»
  PIN_C3::PIN = 1; // equivalent to: PIN_C3::PORT = ! PIN_C3::PORT;
  /*¤*/
  
  // «PIN_PIN_Ex2[^ *,]»
  bool input = PIN_C3::PIN;
  /*¤*/
  if (!input) input = true;
  
  for (;;);
  return i;
}
