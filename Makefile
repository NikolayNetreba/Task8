CC = gcc
CPPFLAGS = -Icommon/include -Ifrontend/include
CFLAGS = -std=c17 -pedantic-errors -Wall -Wextra -Wshadow -Wconversion -Werror=vla -g

BUILD = build
TARGET = $(BUILD)/frontend
SRC = $(wildcard common/src/*.cpp frontend/src/*.cpp)
OBJ = $(patsubst %.cpp,$(BUILD)/obj/%.o,$(SRC))
TEST_OBJ = $(BUILD)/obj/tests/test_tree.o $(BUILD)/obj/middlend/src/fold_constants.o

.PHONY: all comp frontend run tokens graph test sanitize clean clear

all comp frontend: $(TARGET)

$(TARGET): $(OBJ)
	$(CC) $(LDFLAGS) $^ $(LDLIBS) -o $@

$(BUILD)/obj/%.o: %.cpp Makefile
	@mkdir -p $(@D)
	$(CC) -x c $(CPPFLAGS) $(CFLAGS) -MMD -MP -c $< -o $@

$(TEST_OBJ): CPPFLAGS += -Imiddlend/include

$(BUILD)/test_tree: $(filter-out $(BUILD)/obj/frontend/src/main.o,$(OBJ)) $(TEST_OBJ)
	$(CC) $(LDFLAGS) $^ $(LDLIBS) -lm -o $@

-include $(OBJ:.o=.d) $(TEST_OBJ:.o=.d)

run: $(TARGET)
	$(TARGET) input.txt tree.txt $(BUILD)/tree.dot > $(BUILD)/tokens.txt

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
