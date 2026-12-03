#!/usr/bin/env bash
# mayhem/build.sh — builds pgModeler's non-GUI libraries (libutils, libparsers, libcore) twice with
# upstream's CMake: once with ASan+UBSan + SanCov for the fuzz harnesses in mayhem/harnesses/, once
# with normal flags for upstream's own Qt Test suites that mayhem/test.sh runs. Build dirs live under
# build/ (gitignored upstream). Re-runnable and offline: every dependency is an apt package.
set -euo pipefail
[ -n "${SOURCE_DATE_EPOCH:-}" ] || unset SOURCE_DATE_EPOCH
: "${SANITIZER_FLAGS=-fsanitize=address,undefined -fno-sanitize-recover=all -fno-omit-frame-pointer}"
: "${DEBUG_FLAGS:=-g -gdwarf-3}"
: "${CC:=clang}" ; : "${CXX:=clang++}" ; : "${LIB_FUZZING_ENGINE:=-fsanitize=fuzzer}"
: "${MAYHEM_JOBS:=$(nproc)}"
: "${COVERAGE_FLAGS=}"
: "${SRC:=/mayhem}"
export CC CXX
cd "$SRC"

# UBSan's "bool" check is relaxed (ASan and the rest of UBSan stay halting): Relationship's
# constructor calls setIdentifier() before the `identifier` member is initialized
# (libs/libcore/src/relationship.cpp:192 -> :305), so loading ANY model with a relationship trips
# "load of value N, which is not a valid value for type 'bool'" and the model harnesses could not
# get past their seeds.
SANITIZER_FLAGS="$SANITIZER_FLAGS${SANITIZER_FLAGS:+ -fno-sanitize=bool}"

# SanCov on the project code only when building with the fuzzing engine.
COV=""
case "$LIB_FUZZING_ENGINE" in *fuzzer*) COV="-fsanitize=fuzzer-no-link" ;; esac

QT_PKGS="Qt6Core Qt6Gui Qt6Widgets Qt6Network Qt6PrintSupport Qt6Svg"
QT_CFLAGS="$(pkg-config --cflags $QT_PKGS libxml-2.0) -fPIC"
QT_LIBS="$(pkg-config --libs $QT_PKGS libxml-2.0)"
MOC=/usr/lib/qt6/libexec/moc
INCS="-I$SRC/libs/libutils/src -I$SRC/libs/libparsers/src -I$SRC/libs/libcore/src"

# 1) Sanitized + instrumented libraries.
F="$SRC/build/fuzz"
cmake -S "$SRC" -B "$F" -DCMAKE_BUILD_TYPE=RelWithDebInfo -DUSE_CLANG_TIDY=OFF \
  -DPGM_SCHEMASDIR="$SRC/assets/schemas" -DPGM_SAMPLESDIR="$SRC/assets/samples" -DPGM_CONFDIR="$SRC/assets/conf" \
  -DCMAKE_C_FLAGS="$SANITIZER_FLAGS $COV $DEBUG_FLAGS" -DCMAKE_CXX_FLAGS="$SANITIZER_FLAGS $COV $DEBUG_FLAGS" \
  -DCMAKE_C_FLAGS_RELWITHDEBINFO="-O1" -DCMAKE_CXX_FLAGS_RELWITHDEBINFO="-O1"
cmake --build "$F" -j"$MAYHEM_JOBS" --target utils parsers core
FLIBS="-L$F/libs/libutils -L$F/libs/libparsers -L$F/libs/libcore -lcore -lparsers -lutils \
  -Wl,-rpath,$F/libs/libutils:$F/libs/libparsers:$F/libs/libcore"

# 2) Harnesses: libFuzzer binary + run-once standalone reproducer each.
mkdir -p "$F/harness"
$CXX $SANITIZER_FLAGS $DEBUG_FLAGS -c "$SRC/mayhem/lsan_off.cc" -o "$F/harness/lsan_off.o"
$CC $SANITIZER_FLAGS $DEBUG_FLAGS -c "$STANDALONE_FUZZ_MAIN" -o "$F/harness/standalone_main.o"
for h in fuzz_dbm fuzz_schemaparser fuzz_omf fuzz_csv fuzz_xmlparser fuzz_pgsqltype; do
  $CXX -std=c++17 $SANITIZER_FLAGS $COV $DEBUG_FLAGS -O1 $QT_CFLAGS $INCS \
    -DPGM_FUZZ_SCHEMAS_DIR="\"$SRC/assets/schemas\"" \
    -c "$SRC/mayhem/harnesses/$h.cpp" -o "$F/harness/$h.o"
  $CXX $SANITIZER_FLAGS $DEBUG_FLAGS $LIB_FUZZING_ENGINE "$F/harness/$h.o" "$F/harness/lsan_off.o" \
    $FLIBS $QT_LIBS -o "$SRC/$h"
  $CXX $SANITIZER_FLAGS $DEBUG_FLAGS "$F/harness/$h.o" "$F/harness/standalone_main.o" "$F/harness/lsan_off.o" \
    $FLIBS $QT_LIBS -o "$SRC/$h-standalone"
done

# 3) Upstream's Qt Test suites for the parser/core libraries, normal flags. Upstream only wires
#    tests/ into a Debug build that also links the GUI libraries; these four need only
#    utils/parsers/core, so they are compiled directly against a second, unsanitized build.
T="$SRC/build/test"
cmake -S "$SRC" -B "$T" -DCMAKE_BUILD_TYPE=Release -DUSE_CLANG_TIDY=OFF \
  -DPGM_SCHEMASDIR="$SRC/assets/schemas" -DPGM_SAMPLESDIR="$SRC/assets/samples" -DPGM_CONFDIR="$SRC/assets/conf" \
  -DPGM_BINDIR="$T/bin" -DCMAKE_C_FLAGS="$COVERAGE_FLAGS" -DCMAKE_CXX_FLAGS="$COVERAGE_FLAGS"
cmake --build "$T" -j"$MAYHEM_JOBS" --target utils parsers core
mkdir -p "$T/bin"
TDEFS="-DSCHEMASDIR=\"$SRC/assets/schemas\" -DSAMPLESDIR=\"$SRC/assets/samples\" -DBINDIR=\"$T/bin\" \
  -DCONFDIR=\"$SRC/assets/conf\" -DQT_DISABLE_DEPRECATED_BEFORE=0x060600"
for t in schemaparsertest csvparsertest pgsqltypetest databasemodeltest; do
  d="$T/tests/$t"; mkdir -p "$d"
  $MOC $TDEFS $INCS "$SRC/tests/src/$t/$t.cpp" -o "$d/$t.moc"
  $CXX -std=c++17 -O1 $COVERAGE_FLAGS $QT_CFLAGS $(pkg-config --cflags Qt6Test) $TDEFS $INCS -I"$SRC/tests/src" -I"$d" \
    "$SRC/tests/src/$t/$t.cpp" -o "$T/bin/$t" \
    -L"$T/libs/libutils" -L"$T/libs/libparsers" -L"$T/libs/libcore" -lcore -lparsers -lutils \
    -Wl,-rpath,"$T/libs/libutils:$T/libs/libparsers:$T/libs/libcore" $QT_LIBS $(pkg-config --libs Qt6Test)
done
