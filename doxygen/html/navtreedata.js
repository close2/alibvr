/*
 @licstart  The following is the entire license notice for the JavaScript code in this file.

 The MIT License (MIT)

 Copyright (C) 1997-2020 by Dimitri van Heesch

 Permission is hereby granted, free of charge, to any person obtaining a copy of this software
 and associated documentation files (the "Software"), to deal in the Software without restriction,
 including without limitation the rights to use, copy, modify, merge, publish, distribute,
 sublicense, and/or sell copies of the Software, and to permit persons to whom the Software is
 furnished to do so, subject to the following conditions:

 The above copyright notice and this permission notice shall be included in all copies or
 substantial portions of the Software.

 THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR IMPLIED, INCLUDING
 BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY, FITNESS FOR A PARTICULAR PURPOSE AND
 NONINFRINGEMENT. IN NO EVENT SHALL THE AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM,
 DAMAGES OR OTHER LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
 OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE SOFTWARE.

 @licend  The above is the entire license notice for the JavaScript code in this file
*/
var NAVTREE =
[
  [ "alibvr", "index.html", [
    [ "Status", "index.html", "index" ],
    [ "Calculating during compile time", "md_cpp_2compile__time.html", [
      [ "constexpr", "md_cpp_2compile__time.html#constexpr", null ],
      [ "consteval", "md_cpp_2compile__time.html#consteval", null ],
      [ "constinit", "md_cpp_2compile__time.html#constinit", null ],
      [ "if constexpr", "md_cpp_2compile__time.html#if-constexpr", null ],
      [ "static_assert", "md_cpp_2compile__time.html#static_assert", null ],
      [ "Errors without static_assert", "md_cpp_2compile__time.html#errors-without-static_assert", null ]
    ] ],
    [ "Header only libraries", "md_cpp_2headers.html", [
      [ "inline variables", "md_cpp_2headers.html#inline-variables", [
        [ "Inside of classes", "md_cpp_2headers.html#inside-of-classes", null ]
      ] ],
      [ "Nested namespaces", "md_cpp_2headers.html#nested-namespaces", null ],
      [ "Something different in every file", "md_cpp_2headers.html#something-different-in-every-file", null ]
    ] ],
    [ "Modern C++ in alibvr", "md_cpp_2overview.html", [
      [ "Pages", "md_cpp_2overview.html#pages", null ],
      [ "Which feature is used where?", "md_cpp_2overview.html#which-feature-is-used-where", null ],
      [ "What does it cost on the avr?", "md_cpp_2overview.html#what-does-it-cost-on-the-avr", null ]
    ] ],
    [ "How tasks and irqs are registered", "md_cpp_2registration.html", [
      [ "The problem", "md_cpp_2registration.html#the-problem", null ],
      [ "Step 1: numbered slots", "md_cpp_2registration.html#step-1-numbered-slots", null ],
      [ "Step 2: look into all slots", "md_cpp_2registration.html#step-2-look-into-all-slots", null ],
      [ "Step 3: interrupt handlers", "md_cpp_2registration.html#step-3-interrupt-handlers", null ],
      [ "Step 4: don't forget anything", "md_cpp_2registration.html#step-4-dont-forget-anything", null ],
      [ "Rules", "md_cpp_2registration.html#rules", null ]
    ] ],
    [ "The standard library on an avr", "md_cpp_2standard__library.html", [
      [ "What alibvr uses", "md_cpp_2standard__library.html#what-alibvr-uses", null ],
      [ "What you can use in your programs", "md_cpp_2standard__library.html#what-you-can-use-in-your-programs", [
        [ "std::optional", "md_cpp_2standard__library.html#stdoptional", null ],
        [ "std::span", "md_cpp_2standard__library.html#stdspan", null ],
        [ "std::chrono", "md_cpp_2standard__library.html#stdchrono", null ]
      ] ],
      [ "Traps", "md_cpp_2standard__library.html#traps", [
        [ "Registers are volatile", "md_cpp_2standard__library.html#registers-are-volatile", null ],
        [ "Constants are stored in RAM", "md_cpp_2standard__library.html#constants-are-stored-in-ram", null ],
        [ "Undefined references", "md_cpp_2standard__library.html#undefined-references", null ],
        [ "What doesn't work", "md_cpp_2standard__library.html#what-doesnt-work", null ]
      ] ]
    ] ],
    [ "Templates", "md_cpp_2templates.html", [
      [ "Concepts", "md_cpp_2templates.html#concepts", [
        [ "Asking for properties", "md_cpp_2templates.html#asking-for-properties", null ],
        [ "Functions which only exist sometimes", "md_cpp_2templates.html#functions-which-only-exist-sometimes", null ]
      ] ],
      [ "Fold expressions", "md_cpp_2templates.html#fold-expressions", [
        [ "Example: or", "md_cpp_2templates.html#example-or", null ],
        [ "Example: stop early", "md_cpp_2templates.html#example-stop-early", null ]
      ] ],
      [ "index_sequence", "md_cpp_2templates.html#index_sequence", null ],
      [ "Loops with constants", "md_cpp_2templates.html#loops-with-constants", null ],
      [ "auto template arguments", "md_cpp_2templates.html#auto-template-arguments", [
        [ "Function, variable or array?", "md_cpp_2templates.html#function-variable-or-array", null ],
        [ "Is there a function?", "md_cpp_2templates.html#is-there-a-function", null ]
      ] ],
      [ "Structs as template arguments", "md_cpp_2templates.html#structs-as-template-arguments", [
        [ "Pins as members", "md_cpp_2templates.html#pins-as-members", null ],
        [ "Default values from another struct", "md_cpp_2templates.html#default-values-from-another-struct", null ]
      ] ],
      [ "Strings as template arguments", "md_cpp_2templates.html#strings-as-template-arguments", null ],
      [ "Different types in one call", "md_cpp_2templates.html#different-types-in-one-call", [
        [ "Example: find something", "md_cpp_2templates.html#example-find-something", null ]
      ] ],
      [ "Lambdas", "md_cpp_2templates.html#lambdas", null ]
    ] ],
    [ "Types, memory and attributes", "md_cpp_2types.html", [
      [ "Templated conversion operators", "md_cpp_2types.html#templated-conversion-operators", null ],
      [ "Objects which clean up", "md_cpp_2types.html#objects-which-clean-up", null ],
      [ "enum class", "md_cpp_2types.html#enum-class", null ],
      [ "Comparing with <tt><=></tt>", "md_cpp_2types.html#comparing-with-", null ],
      [ "std::bit_cast", "md_cpp_2types.html#stdbit_cast", [
        [ "std::endian", "md_cpp_2types.html#stdendian", null ]
      ] ],
      [ "std::atomic", "md_cpp_2types.html#stdatomic", null ],
      [ "<tt>[[no_unique_address]]</tt>", "md_cpp_2types.html#no_unique_address", null ],
      [ "Other attributes", "md_cpp_2types.html#other-attributes", null ],
      [ "volatile", "md_cpp_2types.html#volatile", [
        [ "volatile isn't atomic", "md_cpp_2types.html#volatile-isnt-atomic", null ]
      ] ]
    ] ],
    [ "Analog to digital conversion", "md_README__ADC.html", [
      [ "Doxygen documentation", "md_README__ADC.html#doxygen-documentation", null ],
      [ "Settings", "md_README__ADC.html#settings-1", null ],
      [ "Input selection", "md_README__ADC.html#input-selection", null ],
      [ "Reference voltages", "md_README__ADC.html#reference-voltages", null ],
      [ "ADC modes", "md_README__ADC.html#adc-modes", null ],
      [ "Synchronous conversions", "md_README__ADC.html#synchronous-conversions", null ],
      [ "Background conversions", "md_README__ADC.html#background-conversions", null ],
      [ "Adc Tasks and Adc Irq handler", "md_README__ADC.html#adc-tasks-and-adc-irq-handler", null ],
      [ "Switching between different inputs or reference voltages", "md_README__ADC.html#switching-between-different-inputs-or-reference-voltages", null ],
      [ "Saving power", "md_README__ADC.html#saving-power", null ],
      [ "What was tested?", "md_README__ADC.html#what-was-tested", null ]
    ] ],
    [ "Analog comparator", "md_README__ANALOG__COMPARATOR.html", [
      [ "Settings", "md_README__ANALOG__COMPARATOR.html#settings-2", null ],
      [ "Input capture", "md_README__ANALOG__COMPARATOR.html#input-capture", null ],
      [ "What was tested?", "md_README__ANALOG__COMPARATOR.html#what-was-tested-1", null ]
    ] ],
    [ "Temperature, pressure and humidity (BME280, BMP280)", "md_README__BME280.html", [
      [ "Measure", "md_README__BME280.html#measure", null ],
      [ "Settings", "md_README__BME280.html#settings-3", null ],
      [ "Rules", "md_README__BME280.html#rules-1", null ],
      [ "What was tested?", "md_README__BME280.html#what-was-tested-2", null ]
    ] ],
    [ "Buttons and keypads", "md_README__BUTTONS.html", [
      [ "Settings", "md_README__BUTTONS.html#settings-4", null ],
      [ "Keypads", "md_README__BUTTONS.html#keypads", null ],
      [ "Registration", "md_README__BUTTONS.html#registration", null ],
      [ "Together with sleeping", "md_README__BUTTONS.html#together-with-sleeping", null ],
      [ "Rotary encoders", "md_README__BUTTONS.html#rotary-encoders", null ],
      [ "What was tested?", "md_README__BUTTONS.html#what-was-tested-3", null ]
    ] ],
    [ "System clock", "md_README__CLOCK.html", [
      [ "Usage", "md_README__CLOCK.html#usage", [
        [ "Conversion to and from ms or µs", "md_README__CLOCK.html#conversion-to-and-from-ms-or-µs", null ],
        [ "Calculate if duration has passed", "md_README__CLOCK.html#calculate-if-duration-has-passed", null ],
        [ "Calculate if a clock value has been reached.", "md_README__CLOCK.html#calculate-if-a-clock-value-has-been-reached", null ]
      ] ],
      [ "Accuracy", "md_README__CLOCK.html#accuracy", null ],
      [ "What was tested", "md_README__CLOCK.html#what-was-tested-4", null ]
    ] ],
    [ "DHT22 and DHT11", "md_README__DHT.html", [
      [ "Settings", "md_README__DHT.html#settings-5", null ],
      [ "Rules", "md_README__DHT.html#rules-2", null ],
      [ "Irqs", "md_README__DHT.html#irqs", null ],
      [ "What was tested?", "md_README__DHT.html#what-was-tested-5", null ]
    ] ],
    [ "DS18B20 and 1-Wire", "md_README__DS18B20.html", [
      [ "Measuring", "md_README__DS18B20.html#measuring", null ],
      [ "More than one sensor", "md_README__DS18B20.html#more-than-one-sensor", null ],
      [ "1-Wire", "md_README__DS18B20.html#autotoc_md1-wire", null ],
      [ "Settings of the bus", "md_README__DS18B20.html#settings-of-the-bus", null ],
      [ "Rules", "md_README__DS18B20.html#rules-3", null ],
      [ "What was tested?", "md_README__DS18B20.html#what-was-tested-6", null ]
    ] ],
    [ "Clock with battery (DS3231)", "md_README__DS3231.html", [
      [ "Time", "md_README__DS3231.html#time", null ],
      [ "Alarms", "md_README__DS3231.html#alarms", null ],
      [ "Temperature", "md_README__DS3231.html#temperature", null ],
      [ "DS1307", "md_README__DS3231.html#ds1307", null ],
      [ "What was tested?", "md_README__DS3231.html#what-was-tested-7", null ]
    ] ],
    [ "Eeprom", "md_README__EEPROM.html", [
      [ "More than one value", "md_README__EEPROM.html#more-than-one-value", null ],
      [ "Rules", "md_README__EEPROM.html#rules-4", null ],
      [ "What was tested?", "md_README__EEPROM.html#what-was-tested-8", null ]
    ] ],
    [ "Rotary encoders", "md_README__ENCODER.html", [
      [ "Settings", "md_README__ENCODER.html#settings-6", null ],
      [ "With push button", "md_README__ENCODER.html#with-push-button", null ],
      [ "Contacts bounce", "md_README__ENCODER.html#contacts-bounce", null ],
      [ "What was tested?", "md_README__ENCODER.html#what-was-tested-9", null ]
    ] ],
    [ "Recipes for I2C chips", "md_README__I2C__RECIPES.html", [
      [ "PCF8574: 8 additional pins", "md_README__I2C__RECIPES.html#pcf8574-8-additional-pins", null ],
      [ "MCP23017: 16 additional pins", "md_README__I2C__RECIPES.html#mcp23017-16-additional-pins", null ],
      [ "LM75: temperature", "md_README__I2C__RECIPES.html#lm75-temperature", null ],
      [ "24C02: eeprom", "md_README__I2C__RECIPES.html#autotoc_md24c02-eeprom", null ],
      [ "BH1750: light", "md_README__I2C__RECIPES.html#bh1750-light", null ],
      [ "ADS1115: analog inputs", "md_README__I2C__RECIPES.html#ads1115-analog-inputs", null ],
      [ "MCP4725: analog output", "md_README__I2C__RECIPES.html#mcp4725-analog-output", null ],
      [ "INA219: current", "md_README__I2C__RECIPES.html#ina219-current", null ],
      [ "MPU6050: acceleration", "md_README__I2C__RECIPES.html#mpu6050-acceleration", null ],
      [ "LCD with backpack", "md_README__I2C__RECIPES.html#lcd-with-backpack", null ],
      [ "What was tested?", "md_README__I2C__RECIPES.html#what-was-tested-10", null ]
    ] ],
    [ "Infrared remote controls", "md_README__INFRARED.html", [
      [ "Receiving", "md_README__INFRARED.html#receiving", null ],
      [ "Addresses", "md_README__INFRARED.html#addresses", null ],
      [ "Sending", "md_README__INFRARED.html#sending", null ],
      [ "What was tested?", "md_README__INFRARED.html#what-was-tested-11", null ]
    ] ],
    [ "Input capture", "md_README__INPUT__CAPTURE.html", [
      [ "Settings", "md_README__INPUT__CAPTURE.html#settings-7", null ],
      [ "Results", "md_README__INPUT__CAPTURE.html#results", null ],
      [ "Every edge", "md_README__INPUT__CAPTURE.html#every-edge", null ],
      [ "Limits", "md_README__INPUT__CAPTURE.html#limits", null ],
      [ "What was tested?", "md_README__INPUT__CAPTURE.html#what-was-tested-12", null ]
    ] ],
    [ "LCD", "md_README__LCD.html", [
      [ "Settings", "md_README__LCD.html#settings-8", null ],
      [ "Functions", "md_README__LCD.html#functions", null ],
      [ "What was tested?", "md_README__LCD.html#what-was-tested-13", null ]
    ] ],
    [ "MAX7219: 7-segment displays and led matrices", "md_README__MAX7219.html", [
      [ "Connection", "md_README__MAX7219.html#connection", null ],
      [ "Digits", "md_README__MAX7219.html#digits", null ],
      [ "Matrix", "md_README__MAX7219.html#matrix", null ],
      [ "Both", "md_README__MAX7219.html#both", null ],
      [ "What was tested?", "md_README__MAX7219.html#what-was-tested-14", null ]
    ] ],
    [ "Modbus", "md_README__MODBUS.html", [
      [ "Settings", "md_README__MODBUS.html#settings-9", null ],
      [ "Data", "md_README__MODBUS.html#data", null ],
      [ "RS485", "md_README__MODBUS.html#rs485", null ],
      [ "How it works", "md_README__MODBUS.html#how-it-works", null ],
      [ "Size", "md_README__MODBUS.html#size", null ],
      [ "What was tested?", "md_README__MODBUS.html#what-was-tested-15", null ]
    ] ],
    [ "nRF24L01+ (2.4 GHz radio)", "md_README__NRF24.html", [
      [ "Wiring", "md_README__NRF24.html#wiring", null ],
      [ "Settings", "md_README__NRF24.html#settings-10", null ],
      [ "Sending", "md_README__NRF24.html#sending-1", null ],
      [ "Receiving", "md_README__NRF24.html#receiving-1", null ],
      [ "Saving power", "md_README__NRF24.html#saving-power-1", null ],
      [ "What was tested?", "md_README__NRF24.html#what-was-tested-16", null ]
    ] ],
    [ "Pin irqs", "md_README__PIN__IRQS.html", [
      [ "External", "md_README__PIN__IRQS.html#external", null ],
      [ "Change", "md_README__PIN__IRQS.html#change", null ],
      [ "Rules", "md_README__PIN__IRQS.html#rules-5", null ],
      [ "What was tested?", "md_README__PIN__IRQS.html#what-was-tested-17", null ]
    ] ],
    [ "Ports", "md_README__PORTS.html", [
      [ "Doxygen documentation", "md_README__PORTS.html#doxygen-documentation-1", null ],
      [ "<tt>typedef</tt>s", "md_README__PORTS.html#typedefs", null ],
      [ "Setting or reading single DDR, PORT or PIN bits:", "md_README__PORTS.html#setting-or-reading-single-ddr-port-or-pin-bits", null ],
      [ "Assigning / Reading multiple DDR, PORT or PIN bits in an optimized way:", "md_README__PORTS.html#assigning--reading-multiple-ddr-port-or-pin-bits-in-an-optimized-way", null ],
      [ "Enums:", "md_README__PORTS.html#enums", null ],
      [ "Complete examples:", "md_README__PORTS.html#complete-examples", null ],
      [ "What was tested?", "md_README__PORTS.html#what-was-tested-18", null ]
    ] ],
    [ "Pulse uart", "md_README__PULSE__UART.html", [
      [ "Settings", "md_README__PULSE__UART.html#settings-11", null ],
      [ "Rules", "md_README__PULSE__UART.html#rules-6", null ],
      [ "What was tested?", "md_README__PULSE__UART.html#what-was-tested-19", null ]
    ] ],
    [ "Servos", "md_README__SERVO.html", [
      [ "How precise is it?", "md_README__SERVO.html#how-precise-is-it", null ],
      [ "What was tested?", "md_README__SERVO.html#what-was-tested-20", null ]
    ] ],
    [ "Shift registers", "md_README__SHIFT__REGISTER.html", [
      [ "Connection", "md_README__SHIFT__REGISTER.html#connection-1", null ],
      [ "Settings", "md_README__SHIFT__REGISTER.html#settings-12", null ],
      [ "Changing outputs", "md_README__SHIFT__REGISTER.html#changing-outputs", null ],
      [ "Rules", "md_README__SHIFT__REGISTER.html#rules-7", null ],
      [ "What was tested?", "md_README__SHIFT__REGISTER.html#what-was-tested-21", null ]
    ] ],
    [ "Distance sensor (HC-SR04)", "md_README__SONAR.html", [
      [ "Settings", "md_README__SONAR.html#settings-13", null ],
      [ "How precise is it?", "md_README__SONAR.html#how-precise-is-it-1", null ],
      [ "Rules", "md_README__SONAR.html#rules-8", null ],
      [ "What was tested?", "md_README__SONAR.html#what-was-tested-22", null ]
    ] ],
    [ "SPI", "md_README__SPI.html", [
      [ "Settings", "md_README__SPI.html#settings-14", null ],
      [ "Transferring bytes", "md_README__SPI.html#transferring-bytes", null ],
      [ "Rules", "md_README__SPI.html#rules-9", null ],
      [ "The avr as slave", "md_README__SPI.html#the-avr-as-slave", null ],
      [ "What was tested?", "md_README__SPI.html#what-was-tested-23", null ]
    ] ],
    [ "Oled displays (SSD1306, SH1106)", "md_README__SSD1306.html", [
      [ "Settings", "md_README__SSD1306.html#settings-15", null ],
      [ "Text", "md_README__SSD1306.html#text", null ],
      [ "Images", "md_README__SSD1306.html#images", null ],
      [ "Other functions", "md_README__SSD1306.html#other-functions", null ],
      [ "Rules", "md_README__SSD1306.html#rules-10", null ],
      [ "What was tested?", "md_README__SSD1306.html#what-was-tested-24", null ]
    ] ],
    [ "Stepper motors", "md_README__STEPPER.html", [
      [ "Which motors?", "md_README__STEPPER.html#which-motors", null ],
      [ "Moving", "md_README__STEPPER.html#moving", null ],
      [ "How fast?", "md_README__STEPPER.html#how-fast", null ],
      [ "Which timer?", "md_README__STEPPER.html#which-timer", null ],
      [ "Rules", "md_README__STEPPER.html#rules-11", null ],
      [ "What was tested?", "md_README__STEPPER.html#what-was-tested-25", null ]
    ] ],
    [ "Tasks", "md_README__TASKS.html", [
      [ "Tasks", "md_README__TASKS.html#tasks-1", null ],
      [ "Sleeping", "md_README__TASKS.html#sleeping", null ],
      [ "Rules", "md_README__TASKS.html#rules-12", null ],
      [ "What was tested", "md_README__TASKS.html#what-was-tested-26", null ]
    ] ],
    [ "Timers and PWM", "md_README__TIMERS.html", [
      [ "Which timer?", "md_README__TIMERS.html#which-timer-1", null ],
      [ "Settings", "md_README__TIMERS.html#settings-16", [
        [ "Frequency", "md_README__TIMERS.html#frequency", null ]
      ] ],
      [ "Pwm", "md_README__TIMERS.html#pwm", null ],
      [ "Regular tasks", "md_README__TIMERS.html#regular-tasks", [
        [ "Without an additional timer", "md_README__TIMERS.html#without-an-additional-timer", null ]
      ] ],
      [ "Other functions", "md_README__TIMERS.html#other-functions-1", null ],
      [ "What was tested?", "md_README__TIMERS.html#what-was-tested-27", null ]
    ] ],
    [ "TWI / I2C", "md_README__TWI.html", [
      [ "Settings", "md_README__TWI.html#settings-17", null ],
      [ "Devices with registers", "md_README__TWI.html#devices-with-registers", null ],
      [ "Everything else", "md_README__TWI.html#everything-else", null ],
      [ "Errors", "md_README__TWI.html#errors", null ],
      [ "The avr as slave", "md_README__TWI.html#the-avr-as-slave-1", null ],
      [ "What was tested?", "md_README__TWI.html#what-was-tested-28", null ]
    ] ],
    [ "Uart (serial interface)", "md_README__UART.html", [
      [ "Settings", "md_README__UART.html#settings-18", null ],
      [ "With or without buffers", "md_README__UART.html#with-or-without-buffers", null ],
      [ "Sending", "md_README__UART.html#sending-2", null ],
      [ "Receiving", "md_README__UART.html#receiving-2", null ],
      [ "RS485", "md_README__UART.html#rs485-1", null ],
      [ "Without a copy", "md_README__UART.html#without-a-copy", null ],
      [ "Together with tasks", "md_README__UART.html#together-with-tasks", null ],
      [ "Rules", "md_README__UART.html#rules-13", null ],
      [ "Size", "md_README__UART.html#size-1", null ],
      [ "What was tested?", "md_README__UART.html#what-was-tested-29", null ]
    ] ],
    [ "Watchdog and power down", "md_README__WATCHDOG.html", [
      [ "Watchdog", "md_README__WATCHDOG.html#watchdog", null ],
      [ "Power down", "md_README__WATCHDOG.html#power-down", null ],
      [ "Rules", "md_README__WATCHDOG.html#rules-14", null ],
      [ "What was tested?", "md_README__WATCHDOG.html#what-was-tested-30", null ]
    ] ],
    [ "WS2812 leds (NeoPixel)", "md_README__WS2812.html", [
      [ "Connection", "md_README__WS2812.html#connection-2", null ],
      [ "Settings", "md_README__WS2812.html#settings-19", null ],
      [ "Colors", "md_README__WS2812.html#colors", null ],
      [ "Irqs", "md_README__WS2812.html#irqs-1", null ],
      [ "What was tested?", "md_README__WS2812.html#what-was-tested-31", null ]
    ] ],
    [ "Deprecated List", "deprecated.html", null ],
    [ "Namespaces", "namespaces.html", [
      [ "Namespace List", "namespaces.html", null ],
      [ "Namespace Members", "namespacemembers.html", [
        [ "All", "namespacemembers.html", null ],
        [ "Functions", "namespacemembers_func.html", null ],
        [ "Variables", "namespacemembers_vars.html", null ],
        [ "Typedefs", "namespacemembers_type.html", null ],
        [ "Enumerations", "namespacemembers_enum.html", null ]
      ] ]
    ] ],
    [ "Concepts", "concepts.html", "concepts" ],
    [ "Classes", "annotated.html", [
      [ "Class List", "annotated.html", "annotated_dup" ],
      [ "Class Index", "classes.html", null ],
      [ "Class Members", "functions.html", [
        [ "All", "functions.html", "functions_dup" ],
        [ "Functions", "functions_func.html", "functions_func" ],
        [ "Variables", "functions_vars.html", null ],
        [ "Typedefs", "functions_type.html", null ]
      ] ]
    ] ],
    [ "Files", "files.html", [
      [ "File List", "files.html", "files_dup" ],
      [ "File Members", "globals.html", [
        [ "All", "globals.html", null ],
        [ "Macros", "globals_defs.html", null ]
      ] ]
    ] ],
    [ "Examples", "examples.html", "examples" ]
  ] ]
];

var NAVTREEINDEX =
[
"adc_2_irqs_8cpp-example.html",
"classalibvr_1_1shift__register_1_1Outputs.html#af89ac4086aaa0194578d4c1d26902924",
"irqs_8h.html#ad0674029438e9d6ce14e0bc7c2bc0a6ca19a078cab8604197fbb5e56308907851",
"md_cpp_2registration.html#step-4-dont-forget-anything",
"structalibvr_1_1nrf24_1_1Config.html#ad3eb85a90b60764a3984305207fd49bf"
];

var SYNCONMSG = 'click to disable panel synchronisation';
var SYNCOFFMSG = 'click to enable panel synchronisation';