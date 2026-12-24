CC ?= gcc
CFLAGS ?= -std=c11 -O2 -Iinclude -Wall -Wextra -Werror -g
ASAN_FLAGS ?= -fsanitize=address,undefined -fno-omit-frame-pointer
SAN_ENV ?= ASAN_OPTIONS=detect_leaks=0:halt_on_error=1 UBSAN_OPTIONS=halt_on_error=1:print_stacktrace=1

CYAML_SRC := src/cyaml.c
LIB_OBJ := src/cyaml.o
CLI_BIN := cyaml
TEST_BIN := test_yaml
DUP_BIN := test_multiline_dup
STRESS_BIN := test_stress
SAN_DIR := build_san

.PHONY: all test stress asan mega-stress check-all clean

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
	@mkdir -p $(SAN_DIR)
	$(CC) $(CFLAGS) $(ASAN_FLAGS) tests/test_yaml.c $(CYAML_SRC) $(ASAN_FLAGS) -o $(SAN_DIR)/$(TEST_BIN)_asan
	env $(SAN_ENV) ./$(SAN_DIR)/$(TEST_BIN)_asan
	$(CC) $(CFLAGS) $(ASAN_FLAGS) tests/test_multiline_dup.c $(CYAML_SRC) $(ASAN_FLAGS) -o $(SAN_DIR)/$(DUP_BIN)_asan
	env $(SAN_ENV) ./$(SAN_DIR)/$(DUP_BIN)_asan
	$(CC) $(CFLAGS) $(ASAN_FLAGS) tests/test_stress.c $(CYAML_SRC) $(ASAN_FLAGS) -o $(SAN_DIR)/$(STRESS_BIN)_asan
	env $(SAN_ENV) ./$(SAN_DIR)/$(STRESS_BIN)_asan
	$(CC) $(CFLAGS) $(ASAN_FLAGS) src/cli.c $(CYAML_SRC) $(ASAN_FLAGS) -o $(SAN_DIR)/$(CLI_BIN)_asan
	printf 'a: 1\n' | env $(SAN_ENV) ./$(SAN_DIR)/$(CLI_BIN)_asan -

mega-stress:
	@mkdir -p "$${TMPDIR_BIN:-$${PREFIX:-$$HOME}/tmp}"
	$(CC) $(CFLAGS) tests/test_mega_stress.c src/cyaml.c -o "$${TMPDIR_BIN:-$${PREFIX:-$$HOME}/tmp}/test_mega_stress"
	"$${TMPDIR_BIN:-$${PREFIX:-$$HOME}/tmp}/test_mega_stress"
	$(CC) $(CFLAGS) $(ASAN_FLAGS) tests/test_mega_stress.c src/cyaml.c $(ASAN_FLAGS) -o "$${TMPDIR_BIN:-$${PREFIX:-$$HOME}/tmp}/test_mega_stress_asan"
	env $(SAN_ENV) "$${TMPDIR_BIN:-$${PREFIX:-$$HOME}/tmp}/test_mega_stress_asan"
	@rm -f "$${TMPDIR_BIN:-$${PREFIX:-$$HOME}/tmp}/test_mega_stress" "$${TMPDIR_BIN:-$${PREFIX:-$$HOME}/tmp}/test_mega_stress_asan"

check-all: test stress asan clean

clean:
	rm -rf $(SAN_DIR)
	rm -f $(LIB_OBJ) libcyaml.a $(CLI_BIN) $(TEST_BIN) $(DUP_BIN) $(STRESS_BIN) \
		$(TEST_BIN)_asan $(DUP_BIN)_asan $(STRESS_BIN)_asan $(CLI_BIN)_asan
