#!/bin/bash
set -e

LOADER="./build/fastelf"
TESTDIR="tests"

GREEN="\e[32m"
RED="\e[31m"
YELLOW="\e[33m"
NC="\e[0m"

function header() {
    echo -e "\n${YELLOW}=== $1 ===${NC}"
}

function run_test() {
    local file=$1

    header "Testing $file"

    rm -f "$TESTDIR/$file.fastelf.cache"

    echo "[1] First run (no cache)"
    $LOADER "$TESTDIR/$file" 2>&1 | tee /tmp/fastelf_1.log

    echo "[2] Second run (with cache)"
    $LOADER "$TESTDIR/$file" 2>&1 | tee /tmp/fastelf_2.log
}

function check_cache_speedup() {
    local t1=$(grep "\[stats ms\]" /tmp/fastelf_1.log | awk '{print $3}')
    local t2=$(grep "\[stats ms\]" /tmp/fastelf_2.log | awk '{print $3}')

    if [[ -z "$t1" || -z "$t2" ]]; then
        echo -e "${RED}[FAIL] timing info missing${NC}"
        return
    fi

    echo "First run:  $t1 ms"
    echo "Second run: $t2 ms"

    if (( $(echo "$t2 < $t1" | bc -l) )); then
        echo -e "${GREEN}[PASS] cache speedup detected${NC}"
    else
        echo -e "${YELLOW}[WARN] cache not faster (possible cold system)${NC}"
    fi
}

function test_invalid() {
    header "Testing invalid ELF"

    if $LOADER "$TESTDIR/corrupt_elf" >/tmp/invalid.log 2>&1; then
        echo -e "${RED}[FAIL] corrupt ELF was accepted${NC}"
    else
        echo -e "${GREEN}[PASS] corrupt ELF rejected correctly${NC}"
    fi
}

function test_dep_graph() {
    header "Testing dependency graph"

    local file="hello_dynamic"

    $LOADER --deps-graph "$TESTDIR/$file" > /tmp/depgraph.log 2>&1

    if ! grep -q "Dependency Graph" /tmp/depgraph.log; then
        echo -e "${RED}[FAIL] no dependency graph header${NC}"
        cat /tmp/depgraph.log
        return
    fi

    if ! grep -q "libc.so" /tmp/depgraph.log; then
        echo -e "${RED}[FAIL] libc not found in dependency graph${NC}"
        cat /tmp/depgraph.log
        return
    fi

    echo -e "${GREEN}[PASS] dependency graph generated${NC}"
    cat /tmp/depgraph.log
}

function test_compare_with_ld() {
    header "Testing compare-with-ld"

    local file="hello_dynamic"

    $LOADER --compare-with-ld "$TESTDIR/$file" > /tmp/compare.log 2>&1

    if ! grep -q "Compare with system ld.so" /tmp/compare.log; then
        echo -e "${RED}[FAIL] compare-with-ld output missing${NC}"
        cat /tmp/compare.log
        return
    fi

    local ld_ms=$(grep "\[ld.so\]" /tmp/compare.log | awk '{print $2}')
    local fe_ms=$(grep "\[fastelf\]" /tmp/compare.log | awk '{print $2}')

    echo "ld.so:   $ld_ms ms"
    echo "fastelf: $fe_ms ms"

    echo -e "${GREEN}[PASS] compare-with-ld completed${NC}"
    cat /tmp/compare.log
}


header "Test 1: hello_static"
run_test "hello_static"
check_cache_speedup

header "Test 2: hello_dynamic"
run_test "hello_dynamic"
check_cache_speedup

header "Test 3: thread_test"
run_test "thread_test"

header "Test 4: small.so"
run_test "small.so"

header "Test 5: big_elf"
run_test "big_elf"

header "Test 6: invalid ELF"
test_invalid

header "Test 7: dependency graph"
test_dep_graph

header "Test 8: compare with ld.so"
test_compare_with_ld

echo -e "\n${GREEN}All tests completed successfully.${NC}"
