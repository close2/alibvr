# Compiles every src/*.cpp file.  Each one is its own program.
#
#   make                          build/release/*.hex
#   make debug                    build/debug/*.elf
#   make flash EXAMPLE=example_led
#   make listing EXAMPLE=example_led     build/release/example_led.lst: the assembler code
#   make clean
#
# For your own programs use project_template/Makefile.

MCU = atmega328p
# In Hz.  Not all examples are possible with 1 MHz.
F_CPU = 8000000
ALIBVR = ../..
AVRDUDE = avrdude -p m328p -c usbasp

EXAMPLES = $(patsubst src/%.cpp,%,$(wildcard src/*.cpp))
BUILD = build

FLAGS  = -std=c++20 -mmcu=$(MCU) -DF_CPU=$(F_CPU)UL
FLAGS += -I $(ALIBVR)/src -I $(ALIBVR)/third_party/avr-libstdcpp/include
FLAGS += -fno-exceptions -fno-rtti -fno-threadsafe-statics -fwhole-program
FLAGS += -Wall -Wextra -Werror -g

.PHONY: release debug flash listing clean check-example
.DELETE_ON_ERROR:
.SECONDARY:

release: $(EXAMPLES:%=$(BUILD)/release/%.hex)

debug: $(EXAMPLES:%=$(BUILD)/debug/%.elf)

$(BUILD)/release/%.elf: src/%.cpp Makefile
	@mkdir -p $(@D)
	avr-gcc $(FLAGS) -Os -mcall-prologues -MMD -MP $< -o $@

$(BUILD)/debug/%.elf: src/%.cpp Makefile
	@mkdir -p $(@D)
	avr-gcc $(FLAGS) -Og -g3 -MMD -MP $< -o $@

%.hex: %.elf
	avr-objcopy -O ihex -R .eeprom $< $@

%.lst: %.elf
	avr-objdump -dS $< > $@

flash: check-example $(BUILD)/release/$(EXAMPLE).hex
	$(AVRDUDE) -U flash:w:$(BUILD)/release/$(EXAMPLE).hex:i

listing: check-example $(BUILD)/release/$(EXAMPLE).lst

check-example:
	@test -n "$(EXAMPLE)" || { echo "Choose an example: make flash EXAMPLE=example_led"; false; }

clean:
	rm -rf $(BUILD)

-include $(wildcard $(BUILD)/*/*.d)
