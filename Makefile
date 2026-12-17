CC = gcc
CPPFLAGS = -Icommon/include -Ifrontend/include -Ibackend/include -Imiddlend/include -Iprocessor/include
CFLAGS = -std=c17 -pedantic-errors -Wall -Wextra -Wshadow -Wconversion -Werror=vla -g
BUILD = build
INPUT = input.txt

COMMON = $(wildcard common/src/*.cpp)
FRONTEND = $(wildcard frontend/src/*.cpp)
BACKEND = $(wildcard backend/src/*.cpp middlend/src/*.cpp)
COMMON_OBJ = $(patsubst %.cpp,$(BUILD)/obj/%.o,$(COMMON))
FRONTEND_OBJ = $(patsubst %.cpp,$(BUILD)/obj/%.o,$(FRONTEND))
BACKEND_OBJ = $(patsubst %.cpp,$(BUILD)/obj/%.o,$(BACKEND))

.PHONY: all comp frontend backend processor run asm execute execute-tree tokens graph test sanitize clean clear

all comp: frontend backend
frontend: $(BUILD)/frontend
backend: $(BUILD)/backend
processor:
	$(MAKE) -C processor BUILD=$(abspath $(BUILD))/processor

$(BUILD)/frontend: $(COMMON_OBJ) $(FRONTEND_OBJ)
$(BUILD)/backend: $(COMMON_OBJ) $(BACKEND_OBJ)

$(BUILD)/frontend $(BUILD)/backend:
	$(CC) $(LDFLAGS) $^ $(LDLIBS) -lm -o $@

$(BUILD)/obj/%.o: %.cpp Makefile
	@mkdir -p $(@D)
	$(CC) -x c $(CPPFLAGS) $(CFLAGS) -MMD -MP -c $< -o $@

-include $(COMMON_OBJ:.o=.d) $(FRONTEND_OBJ:.o=.d) $(BACKEND_OBJ:.o=.d)

run: frontend
	$(BUILD)/frontend "$(INPUT)" tree.txt $(BUILD)/tree.dot > $(BUILD)/tokens.txt

asm: backend
	$(BUILD)/backend

execute: run
execute execute-tree: backend processor
	$(BUILD)/backend
	cd $(BUILD) && processor/assembler "$(abspath asm.txt)"
	$(BUILD)/processor/spu $(BUILD)/byte_code.bin

tokens: run
	@cat $(BUILD)/tokens.txt

graph: run
	dot -Tsvg $(BUILD)/tree.dot -o $(BUILD)/tree.svg

sanitize:
	$(MAKE) test BUILD=build/sanitize \
	    CFLAGS="$(CFLAGS) -fsanitize=address,undefined -fno-omit-frame-pointer -fno-pie" \
	    LDFLAGS="$(LDFLAGS) -fsanitize=address,undefined -no-pie"

clean clear:
	rm -rf build
