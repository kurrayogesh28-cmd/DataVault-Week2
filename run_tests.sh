#!/usr/bin/env bash
# Regression checks for DataVault (Weeks 1-2). Run: bash run_tests.sh
set -u
cd "$(dirname "$0")"
g++ -std=c++17 -Wall -Wextra -o /tmp/datavault_test main.cpp || { echo "FAIL: compile"; exit 1; }
DB=/tmp/datavault_test.db
pass=0; fail=0

# check "name" "commands (printf format)" "expected substring"   (fresh db each time)
check() {
  rm -f "$DB"
  local out
  out=$(printf "$2" | /tmp/datavault_test "$DB" 2>&1)
  if grep -qF -- "$3" <<< "$out"; then echo "PASS: $1"; pass=$((pass+1))
  else echo "FAIL: $1 (expected: $3)"; fail=$((fail+1)); fi
}
# like check, but expects the substring NOT to appear
check_absent() {
  rm -f "$DB"
  local out
  out=$(printf "$2" | /tmp/datavault_test "$DB" 2>&1)
  if grep -qF -- "$3" <<< "$out"; then echo "FAIL: $1 (should not contain: $3)"; fail=$((fail+1))
  else echo "PASS: $1"; pass=$((pass+1)); fi
}

# ---- Week 1 ----
check "insert + select all"        'insert name=Asha age=21\nselect all\nquit\n' '| Asha | 21  |'
check "arbitrary fields"           'insert a=1 b=2 c=3\nselect all\nquit\n' '| a | b | c |'
check "quoted value with space"    'insert name="Ravi Kumar"\nselect all\nquit\n' '| Ravi Kumar |'
check "missing = is an error"      'insert name\nquit\n' "'name' is missing '='"
check "empty select"               'select all\nquit\n' '(table is empty)'
check "help lists INSERT"          'help\nquit\n' 'INSERT'
check "help lists UPDATE"          'help\nquit\n' 'UPDATE'
check "help lists DELETE"          'help\nquit\n' 'DELETE'
check "unknown command"            'foo\nquit\n' "unknown command 'foo'"
check "quit exits cleanly"         'quit\n' 'Bye!'

# ---- Week 2 ----
check "select where"               'insert name=A age=1\ninsert name=B age=2\nselect where age=2\nquit\n' '1 record(s)'
check "select where AND"           'insert name=A age=1\ninsert name=B age=1\nselect where age=1 and name=B\nquit\n' '1 record(s)'
check "select where no match"      'insert name=A\nselect where name=Z\nquit\n' '(no matching records)'
check "update changes match"       'insert name=A age=1\nupdate where name=A set age=9\nselect where age=9\nquit\n' '| A    | 9   |'
check "update count"               'insert n=A\ninsert n=A\ninsert n=B\nupdate where n=A set x=1\nquit\n' 'updated 2 record(s)'
check "delete count"               'insert n=A\ninsert n=B\ninsert n=A\ndelete where n=A\nquit\n' 'deleted 2 record(s) (1 remaining)'
check_absent "delete keeps others" 'insert n=A\ninsert n=B\ndelete where n=A\nselect all\nquit\n' '| A |'
check "delete needs WHERE"         'delete\nquit\n' 'DELETE must start with WHERE'
check "update needs SET"           'insert a=1\nupdate where a=1\nquit\n' 'UPDATE needs a SET clause'

# ---- Persistence: restart must show the same data ----
rm -f "$DB"
printf 'insert name=Asha age=21\ninsert note="a;b=c"\nquit\n' | /tmp/datavault_test "$DB" > /dev/null
out=$(printf 'select all\nquit\n' | /tmp/datavault_test "$DB" 2>&1)
if grep -qF 'Loaded 2 record(s)' <<< "$out" && grep -qF 'a;b=c' <<< "$out" && grep -qF '| Asha' <<< "$out"
then echo "PASS: save and reload after restart"; pass=$((pass+1))
else echo "FAIL: save and reload after restart"; fail=$((fail+1)); fi

rm -f "$DB"
echo; echo "Passed: $pass  Failed: $fail"
[ "$fail" -eq 0 ]
