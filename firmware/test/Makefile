CC      ?= gcc
CFLAGS  := -std=gnu99 -Wall -Wextra -O1 -I../src
BUILD   := build
SRCS    := ../src/rf_meas.c ../src/tuner.c

all: $(BUILD)/test_tuner
	./$(BUILD)/test_tuner

$(BUILD)/test_tuner: test_tuner.c $(SRCS) $(wildcard ../src/*.h)
	mkdir -p $(BUILD)
	$(CC) $(CFLAGS) -o $@ test_tuner.c $(SRCS) -lm

clean:
	rm -rf $(BUILD)

.PHONY: all clean
