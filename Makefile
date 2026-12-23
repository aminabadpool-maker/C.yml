CC ?= gcc
CFLAGS ?= -std=c11 -O2 -Iinclude -Wall -Wextra -Werror -g
ASAN_FLAGS ?= -fsanitize=address,undefined

LIB_OBJ := src/cyaml.o
CLI_BIN := cyaml
TEST_BIN := test_yaml

.PHONY: all test asan clean

all: $(CLI_BIN) libcyaml.a

$(LIB_OBJ): src/cyaml.c include/cyaml.h
	$(CC) $(CFLAGS) -c $< -o $@

libcyaml.a: $(LIB_OBJ)
	ar rcs $@ $^

$(CLI_BIN): src/cli.c libcyaml.a
	$(CC) $(CFLAGS) $< libcyaml.a -o $@

test: all $(TEST_BIN) test_multiline_dup
	./$(TEST_BIN)
	./test_multiline_dup
	bash tests/test_cli.sh

test_multiline_dup: tests/test_multiline_dup.c libcyaml.a
	$(CC) $(CFLAGS) $< libcyaml.a -o $@

$(TEST_BIN): tests/test_yaml.c libcyaml.a
	$(CC) $(CFLAGS) $< libcyaml.a -o $@

asan:
	$(CC) $(CFLAGS) $(ASAN_FLAGS) tests/test_yaml.c src/cyaml.c -o $(TEST_BIN)_asan
	./$(TEST_BIN)_asan
	$(CC) $(CFLAGS) $(ASAN_FLAGS) tests/test_multiline_dup.c src/cyaml.c -o test_multiline_dup_asan
	./test_multiline_dup_asan
	$(CC) $(CFLAGS) $(ASAN_FLAGS) src/cli.c src/cyaml.c -o $(CLI_BIN)_asan
	printf 'a: 1\n' | ./$(CLI_BIN)_asan -
	rm -f $(TEST_BIN)_asan $(CLI_BIN)_asan test_multiline_dup_asan

clean:
	rm -f $(LIB_OBJ) libcyaml.a $(CLI_BIN) $(TEST_BIN) test_multiline_dup $(TEST_BIN)_asan $(CLI_BIN)_asan test_multiline_dup_asan
