CXX = g++
CXXFLAGS = -std=gnu++20 -Wshadow -Winit-self -Wredundant-decls -Wcast-align -Wundef \
           -Wfloat-equal -Winline -Wunreachable-code -Wmissing-declarations \
           -Wmissing-include-dirs -Wswitch-enum -Wswitch-default -Weffc++ -Wmain \
           -Wextra -Wall -g -pipe -fexceptions -Wcast-qual -Wconversion \
           -Wctor-dtor-privacy -Wempty-body -Wformat-security -Wformat=2 \
           -Wignored-qualifiers -Wlogical-op -Wno-missing-field-initializers \
           -Wnon-virtual-dtor -Woverloaded-virtual -Wpointer-arith -Wsign-promo \
           -Wstack-usage=8192 -Wstrict-aliasing -Wstrict-null-sentinel -Wtype-limits \
           -Wwrite-strings -Werror=vla -D_DEBUG -D_EJUDGE_CLIENT_SIDE
CPPFLAGS = -Icommon/include -Ifrontend/include -Ireverse/include -Ibackend/include -Imiddlend/include -Iprocessor/include

BUILD = build
INPUT = input.txt
TREE = tree.txt
OBJ = $(BUILD)/obj
CPU = $(BUILD)/processor

COMMON = $(patsubst %.cpp,$(OBJ)/%.o,$(wildcard common/src/*.cpp))
FRONTEND = $(patsubst %.cpp,$(OBJ)/%.o,$(wildcard frontend/src/*.cpp))
REVERSE = $(OBJ)/reverse/src/main.o $(OBJ)/reverse/src/reverse.o
BACKEND = $(patsubst %.cpp,$(OBJ)/%.o,$(wildcard backend/src/*.cpp middlend/src/*.cpp))
ASSEMBLER = $(OBJ)/processor/src/assembly.o
SPU = $(OBJ)/processor/src/spu.o $(OBJ)/processor/src/commands.o $(OBJ)/processor/src/stack.o
OBJECTS = $(COMMON) $(FRONTEND) $(REVERSE) $(BACKEND) $(ASSEMBLER) $(SPU)

.PHONY: all comp frontend backend processor assembler spu run reverse asm execute execute-tree tokens graph test sanitize clean clear

all: comp processor
comp: frontend backend $(BUILD)/reverse
frontend: $(BUILD)/frontend
backend: $(BUILD)/backend
processor: assembler spu
assembler: $(CPU)/assembler
spu: $(CPU)/spu

$(BUILD)/frontend: $(COMMON) $(FRONTEND)
$(BUILD)/reverse: $(COMMON) $(OBJ)/frontend/src/lexer.o $(REVERSE)
$(BUILD)/backend: $(COMMON) $(BACKEND)
$(CPU)/assembler: $(ASSEMBLER)
$(CPU)/spu: $(SPU)

$(BUILD)/frontend $(BUILD)/reverse $(BUILD)/backend $(CPU)/assembler $(CPU)/spu:
	@mkdir -p $(@D)
	$(CXX) $(LDFLAGS) $^ $(LDLIBS) -o $@

$(OBJ)/%.o: %.cpp Makefile
	@mkdir -p $(@D)
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) -MMD -MP -c $< -o $@

-include $(OBJECTS:.o=.d)

run: frontend
	$(BUILD)/frontend "$(INPUT)" tree.txt $(BUILD)/tree.dot > $(BUILD)/tokens.txt

reverse: $(BUILD)/reverse
	$(BUILD)/reverse "$(TREE)"

asm: backend
	$(BUILD)/backend

execute: run
execute execute-tree: backend processor
	$(BUILD)/backend
	cd $(BUILD) && processor/assembler "$(abspath asm.txt)"
	$(CPU)/spu $(BUILD)/byte_code.bin

tokens: run
	@cat $(BUILD)/tokens.txt

graph: run
	dot -Tsvg $(BUILD)/tree.dot -o $(BUILD)/tree.svg

sanitize:
	$(MAKE) test BUILD=build/sanitize \
	    CXXFLAGS="$(CXXFLAGS) -fsanitize=address,undefined -fno-omit-frame-pointer -fno-pie" \
	    LDFLAGS="$(LDFLAGS) -fsanitize=address,undefined -no-pie"

clean clear:
	rm -rf build
