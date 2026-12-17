CC = gcc
CPPFLAGS = -Iinclude -I../common/include -D_POSIX_C_SOURCE=200809L
CFLAGS = -std=c17 -pedantic-errors -Wall -Wextra -Werror=vla -g
BUILD = .
OBJ = $(BUILD)/obj

.PHONY: all clear clean
all: $(BUILD)/assembler $(BUILD)/spu

$(BUILD)/assembler: $(OBJ)/assembly.o
$(BUILD)/spu: $(OBJ)/spu.o $(OBJ)/stack.o $(OBJ)/commands.o $(OBJ)/functions.o

$(BUILD)/assembler $(BUILD)/spu:
	$(CC) $(LDFLAGS) $^ $(LDLIBS) -lm -o $@

vpath %.cpp src ../common/src
$(OBJ)/%.o: %.cpp Makefile
	@mkdir -p $(@D)
	$(CC) -x c $(CPPFLAGS) $(CFLAGS) -MMD -MP -c $< -o $@

-include $(wildcard $(OBJ)/*.d)

clean clear:
	rm -f $(BUILD)/assembler $(BUILD)/spu
	rm -rf $(OBJ)
