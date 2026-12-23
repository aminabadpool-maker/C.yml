CC ?= gcc
CFLAGS ?= -std=c11 -O2 -Iinclude -Wall -Wextra -Werror -g
ASAN_FLAGS ?= -fsanitize=address,undefined -fno-omit-frame-pointer

CYAML_SRC := src/cyaml.c
LIB_OBJ := src/cyaml.o
CLI_BIN := cyaml
TEST_BIN := test_yaml
DUP_BIN := test_multiline_dup
STRESS_BIN := test_stress

.PHONY: mega-stress all test stress asan clean

all: $(CLI_BIN) libcyaml.a

$(LIB_OBJ): $(CYAML_SRC) include/cyaml.h
	$(CC) $(CFLAGS) -c $< -o $@

libcyaml.a: $(LIB_OBJ)
	ar rcs $@ $^

$(CLI_BIN): src/cli.c libcyaml.a
	$(CC) $(CFLAGS) $< libcyaml.a -o $@

$(TEST_BIN): tests/test_yaml.c libcyaml.a
	$(CC) $(CFLAGS) $< libcyaml.a -o $@

$(DUP_BIN): tests/test_multiline_dup.c libcyaml.a
	$(CC) $(CFLAGS) $< libcyaml.a -o $@

$(STRESS_BIN): tests/test_stress.c libcyaml.a
	$(CC) $(CFLAGS) $< libcyaml.a -o $@

test: all $(TEST_BIN) $(DUP_BIN)
	./$(TEST_BIN)
	./$(DUP_BIN)
	bash tests/test_cli.sh

stress: all $(STRESS_BIN)
	./$(STRESS_BIN)

asan:
	$(CC) $(CFLAGS) $(ASAN_FLAGS) tests/test_yaml.c $(CYAML_SRC) -o $(TEST_BIN)_asan
	./$(TEST_BIN)_asan
	$(CC) $(CFLAGS) $(ASAN_FLAGS) tests/test_multiline_dup.c $(CYAML_SRC) -o $(DUP_BIN)_asan
	./$(DUP_BIN)_asan
	$(CC) $(CFLAGS) $(ASAN_FLAGS) tests/test_stress.c $(CYAML_SRC) -o $(STRESS_BIN)_asan
	./$(STRESS_BIN)_asan
	$(CC) $(CFLAGS) $(ASAN_FLAGS) src/cli.c $(CYAML_SRC) -o $(CLI_BIN)_asan
	printf 'a: 1\n' | ./$(CLI_BIN)_asan -
	rm -f $(TEST_BIN)_asan $(DUP_BIN)_asan $(STRESS_BIN)_asan $(CLI_BIN)_asan

clean:
	rm -f $(LIB_OBJ) libcyaml.a $(CLI_BIN) $(TEST_BIN) $(DUP_BIN) $(STRESS_BIN) \
		$(TEST_BIN)_asan $(DUP_BIN)_asan $(STRESS_BIN)_asan $(CLI_BIN)_asan

mega-stress:
	@mkdir -p "$${TMPDIR_BIN:-$${PREFIX:-$$HOME}/tmp}"
	$(CC) $(CFLAGS) tests/test_mega_stress.c src/cyaml.c -o "$${TMPDIR_BIN:-$${PREFIX:-$$HOME}/tmp}/test_mega_stress"
	"$${TMPDIR_BIN:-$${PREFIX:-$$HOME}/tmp}/test_mega_stress"
	$(CC) $(CFLAGS) -fsanitize=address,undefined -fno-omit-frame-pointer tests/test_mega_stress.c src/cyaml.c -o "$${TMPDIR_BIN:-$${PREFIX:-$$HOME}/tmp}/test_mega_stress_asan"
	ASAN_OPTIONS=detect_leaks=0 "$${TMPDIR_BIN:-$${PREFIX:-$$HOME}/tmp}/test_mega_stress_asan"
	@rm -f "$${TMPDIR_BIN:-$${PREFIX:-$$HOME}/tmp}/test_mega_stress" "$${TMPDIR_BIN:-$${PREFIX:-$$HOME}/tmp}/test_mega_stress_asan"
