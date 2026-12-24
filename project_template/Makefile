# Compiles all src/*.cpp files to one program.
#
#   make               build/release/$(NAME).hex
#   make debug         the same for a debugger (or simavr): build/debug/$(NAME).elf
#   make flash         writes the program into the avr
#   make flash-eeprom  writes the initial values of EEMEM variables
#   make listing       the assembler code: build/release/$(NAME).lst
#   make fuses-8MHz    a new chip runs with 1 MHz.  Uses the internal oscillator with 8 MHz.
#   make clean

NAME = my_program
# atmega328 for the version without P
MCU = atmega328p
# In Hz.  Arduino: 16000000, internal oscillator: 8000000, or 1000000 (new chips).
F_CPU = 16000000
# The directory of alibvr.  For instance: git submodule add https://github.com/close2/alibvr
ALIBVR = alibvr

# An arduino with its bootloader.  Other examples: -c usbasp, or -c avrisp2 -P usb
PROGRAMMER = -c arduino -P /dev/ttyACM0
# m328 for the version without P
AVRDUDE = avrdude -p m328p $(PROGRAMMER)


SOURCES = $(wildcard src/*.cpp)
BUILD = build

FLAGS  = -std=c++20 -mmcu=$(MCU) -DF_CPU=$(F_CPU)UL
FLAGS += -I $(ALIBVR)/src -I $(ALIBVR)/third_party/avr-libstdcpp/include
FLAGS += -fno-exceptions -fno-rtti -fno-threadsafe-statics
FLAGS += -Wall -Wextra -g

# -flto optimizes all files together.
RELEASE_FLAGS = $(FLAGS) -Os -flto -mcall-prologues
DEBUG_FLAGS   = $(FLAGS) -Og -g3

RELEASE = $(BUILD)/release
DEBUG   = $(BUILD)/debug

.PHONY: release debug listing flash flash-eeprom fuses-8MHz clean
.DELETE_ON_ERROR:

release: $(RELEASE)/$(NAME).hex $(RELEASE)/$(NAME).eep
	avr-size $(RELEASE)/$(NAME).elf

debug: $(DEBUG)/$(NAME).elf

listing: $(RELEASE)/$(NAME).lst

$(RELEASE)/%.o: src/%.cpp Makefile
	@mkdir -p $(@D)
	avr-gcc $(RELEASE_FLAGS) -MMD -MP -c $< -o $@

$(DEBUG)/%.o: src/%.cpp Makefile
	@mkdir -p $(@D)
	avr-gcc $(DEBUG_FLAGS) -MMD -MP -c $< -o $@

$(RELEASE)/$(NAME).elf: $(SOURCES:src/%.cpp=$(RELEASE)/%.o)
	avr-gcc $(RELEASE_FLAGS) $^ -o $@

$(DEBUG)/$(NAME).elf: $(SOURCES:src/%.cpp=$(DEBUG)/%.o)
	avr-gcc $(DEBUG_FLAGS) $^ -o $@

%.hex: %.elf
	avr-objcopy -O ihex -R .eeprom $< $@

%.eep: %.elf
	avr-objcopy -O ihex -j .eeprom --set-section-flags=.eeprom=alloc,load \
	  --change-section-lma .eeprom=0 --no-change-warnings $< $@

%.lst: %.elf
	avr-objdump -dS $< > $@

flash: $(RELEASE)/$(NAME).hex
	$(AVRDUDE) -U flash:w:$<:i

flash-eeprom: $(RELEASE)/$(NAME).eep
	$(AVRDUDE) -U eeprom:w:$<:i

# Not possible with the bootloader of an arduino.
fuses-8MHz:
	$(AVRDUDE) -U lfuse:w:0xe2:m

clean:
	rm -rf $(BUILD)

-include $(SOURCES:src/%.cpp=$(RELEASE)/%.d) $(SOURCES:src/%.cpp=$(DEBUG)/%.d)
