#pragma once

/**
 * @file
 *
 * @brief Included by every header which needs the frequency of the cpu.
 *
 * There is no default value:  with a wrong one all times and baud rates would be
 * wrong, and you would search for the reason in your circuit.
 **/

#ifndef F_CPU
#  error "Please define the frequency of your avr, for all files:  -DF_CPU=16000000UL for an arduino, 8000000UL or 1000000UL (new chips) without a crystal."
#endif
