# =====================================================================
#  Makefile - Enterprise Telecom NMS (POC)
#
#  Usage:
#      make              build the application      -> build/nms
#      make run          build and run the application
#      make test         build + run the UNIT tests
#      make integration  build + run the INTEGRATION tests
#      make test-all     run both test suites
#      make clean        remove binaries and generated data files
#
#  -pthread is required: the Monitoring, Fault Detection, Alarm,
#  Dashboard and Log modules use POSIX threads.
#  On Windows without make, see the gcc one-liners in README.md
# =====================================================================

CC        = gcc
CFLAGS    = -Wall -Wextra -Iinclude -pthread
LDFLAGS   = -pthread

# every production source file
SRC        = $(wildcard src/*.c) $(wildcard src/*/*.c)

# the same list WITHOUT src/main.c - each test suite supplies its own
# main() and its own copies of the global data / input helpers
SRC_NOMAIN = $(filter-out src/main.c,$(SRC))

TEST_SRC   = tests/test_nms.c
ITEST_SRC  = tests/test_integration.c

TARGET     = build/nms
TEST_BIN   = build/test_nms
ITEST_BIN  = build/test_integration

all: $(TARGET)

$(TARGET): $(SRC)
	$(CC) $(CFLAGS) $(SRC) -o $(TARGET) $(LDFLAGS)
	@echo "Build complete -> $(TARGET)"

run: $(TARGET)
	./$(TARGET)

# ---------------------------------------------------------------
#  Unit tests - one module at a time
# ---------------------------------------------------------------
$(TEST_BIN): $(SRC_NOMAIN) $(TEST_SRC)
	$(CC) $(CFLAGS) $(SRC_NOMAIN) $(TEST_SRC) -o $(TEST_BIN) $(LDFLAGS)
	@echo "Unit test build complete -> $(TEST_BIN)"

test: $(TEST_BIN)
	./$(TEST_BIN)

# ---------------------------------------------------------------
#  Integration tests - modules working together
# ---------------------------------------------------------------
$(ITEST_BIN): $(SRC_NOMAIN) $(ITEST_SRC)
	$(CC) $(CFLAGS) $(SRC_NOMAIN) $(ITEST_SRC) -o $(ITEST_BIN) $(LDFLAGS)
	@echo "Integration test build complete -> $(ITEST_BIN)"

integration: $(ITEST_BIN)
	./$(ITEST_BIN)

test-all: test integration

# =====================================================================
#  STATIC & DYNAMIC ANALYSIS
#
#      make cppcheck   general static analysis
#      make misra      MISRA C:2012 compliance scan
#      make valgrind   memory-leak / invalid-access check (both suites)
#      make analyze    all three, one after another
#
#  Every suppression is justified in docs/misra_suppressions.txt and
#  explained in full in docs/MISRA_Deviations.md.
# =====================================================================

# --library=posix / std : teaches Cppcheck what the standard and POSIX
#                         functions do, so it models them accurately
#                         instead of guessing.
#
# --suppress=missingIncludeSystem : this is an *information* message, not
#   a defect. Cppcheck itself prints "Cppcheck does not need standard
#   library headers to get proper results" alongside it. It means the
#   tool could not find <stdio.h> on ITS OWN search path - a property of
#   how Cppcheck is configured, not of this source code. The wrong fix
#   is to copy system headers into include/ or to add #includes the file
#   does not need; the right fix is to tell Cppcheck to stop reporting
#   a non-issue. Every .c file here already includes exactly the
#   standard headers it uses (verified: include-what-you-use, 0 gaps).
CPPCHECK_FLAGS = --enable=all --inconclusive --std=c11 -Iinclude \
                 --library=std --library=posix \
                 --suppress=missingIncludeSystem \
                 --suppress=checkersReport \
                 --suppress=unmatchedSuppression \
                 --error-exitcode=1

cppcheck:
	@echo "=== Cppcheck : general static analysis ==="
	cppcheck $(CPPCHECK_FLAGS) src/ tests/
	@echo "Cppcheck: no findings."

# The MISRA scan deliberately covers PRODUCTION code only (src/), so it
# cannot see callers that live in tests/ - unusedFunction is therefore
# meaningless here. The `make cppcheck` target scans src/ AND tests/
# together and does report genuinely dead code.
misra:
	@echo "=== Cppcheck : MISRA C:2012 compliance ==="
	cppcheck --addon=misra $(CPPCHECK_FLAGS) \
	         --suppress=unusedFunction \
	         --suppressions-list=docs/misra_suppressions.txt src/
	@echo "MISRA C:2012: no unjustified violations."

valgrind: $(TEST_BIN) $(ITEST_BIN)
	@echo "=== Valgrind : unit test suite ==="
	valgrind --leak-check=full --show-leak-kinds=all --track-origins=yes \
	         --error-exitcode=1 ./$(TEST_BIN)
	@echo "=== Valgrind : integration test suite (threaded) ==="
	valgrind --leak-check=full --show-leak-kinds=all \
	         --error-exitcode=1 ./$(ITEST_BIN)
	@echo "Valgrind: no leaks, no invalid accesses."

analyze: cppcheck misra valgrind
	@echo ""
	@echo "==================================================="
	@echo "  ALL ANALYSIS PASSED"
	@echo "    Cppcheck  : 0 findings"
	@echo "    MISRA     : 0 unjustified violations"
	@echo "    Valgrind  : 0 leaks / 0 errors"
	@echo "==================================================="

clean:
	rm -f $(TARGET) $(TARGET).exe \
	      $(TEST_BIN) $(TEST_BIN).exe \
	      $(ITEST_BIN) $(ITEST_BIN).exe \
	      *.dat *.txt ui/data.js
	@echo "Cleaned."

.PHONY: all run test integration test-all clean \
        cppcheck misra valgrind analyze
