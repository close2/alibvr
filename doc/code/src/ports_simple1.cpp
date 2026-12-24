#include "ports.h"

using namespace alibvr::ports;

int main(void) {
  // [ports_ddr_port_pin]
  typedef PIN_C2 Pin_In;   // Give PIN_C2 a meaningful name.

  // Use your favorite way of setting DDR of pin C2:
  Pin_In::DDR = 0;         // PIN_C2::DDR = 0; would work as well.
  Pin_In::DDR = alibvr::ports::DataDirection::Read;  // Use the (safer) provided enum.
  Pin_In::setDD(alibvr::ports::DataDirection::Read); // Equivalent to the previous line.

  Pin_In::setToInput(alibvr::ports::PullUp::HighZ);  // Sets DDR and then PORT (pullup).

  bool i = Pin_In::PIN;    // Read a value.
  // [ports_ddr_port_pin]
  
  DDRB &= ~(_BV(2));
  
  PIN_B2::DDR = 0;
  
  PIN_C3::DDR = DataDirection::Input;
  
  bool currentDDR = PIN_C3::DDR;
  if (!currentDDR) currentDDR = true;
  
  DataDirection currentDDR2 = PIN_C3::DDR;
  if (currentDDR2 == DataDirection::Input) currentDDR2 = DataDirection::Output;
  
  PIN_ADC4::PORT = 1;
  
  bool currentPort = PIN_ADC4::PORT;
  if (currentPort) currentPort = false;
  
  PullUp currentPullUp = PIN_ADC4::PORT;
  if (currentPullUp == PullUp::HighZ) currentPullUp = PullUp::Off;
  
  PIN_C3::PORT = PullUp::HighZ;
  
  PIN_C3::PIN = 1; // equivalent to: PIN_C3::PORT = ! PIN_C3::PORT;
  
  bool input = PIN_C3::PIN;
  if (!input) input = true;
  
  for (;;);
  return i;
}
