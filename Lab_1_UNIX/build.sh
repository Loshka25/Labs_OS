#!/bin/sh

ERR_USAGE=1
ERR_MISSING=2
ERR_NO_OUTPUT=3
ERR_TYPE=4
ERR_NO_COMP=5
ERR_BUILD=6
ERR_TMP=7
ERR_MOVE=8

TMP_DIR=""
BUILD_PID=""

fail() {
    code=$1
    shift
    printf 'builder: %s\n' "$*" >&2
    exit "$code"
}

cleanup() {
    rc=$?
    trap - EXIT
    if [ -n "$BUILD_PID" ]; then
        kill "$BUILD_PID" 2>/dev/null
        wait "$BUILD_PID" 2>/dev/null
        BUILD_PID=""
    fi
    if [ -n "$TMP_DIR" ] && [ -d "$TMP_DIR" ]; then
        rm -rf -- "$TMP_DIR"
    fi
    exit "$rc"
}

trap cleanup EXIT HUP INT QUIT PIPE TERM

spawn() {
    "$@" &
    BUILD_PID=$!
    wait "$BUILD_PID"
    rc=$?
    BUILD_PID=""
    return "$rc"
}

[ $# -eq 1 ] || fail "$ERR_USAGE" "usage: $0 <source_file>"

INPUT_FILE=$1
[ -f "$INPUT_FILE" ] || fail "$ERR_MISSING" "source file not found: $INPUT_FILE"
[ -r "$INPUT_FILE" ] || fail "$ERR_MISSING" "source file not readable: $INPUT_FILE"

INPUT_DIR=$(cd -- "$(dirname -- "$INPUT_FILE")" && pwd) || fail "$ERR_MISSING" "failed to resolve directory for $INPUT_FILE"
INPUT_BASE=${INPUT_FILE##*/}
INPUT_ABS=$INPUT_DIR/$INPUT_BASE

case $INPUT_BASE in
    *.c)                             FILE_TYPE=c ;;
    *.cpp | *.cc | *.cxx | *.C)      FILE_TYPE=cxx ;;
    *.tex)                           FILE_TYPE=tex ;;
    *) fail "$ERR_TYPE" "unsupported file type: $INPUT_BASE (expected .c, .cpp, .cc, .cxx, or .tex)" ;;
esac

case $FILE_TYPE in
    c | cxx)
        TARGET_NAME=$(sed -n '
            s|^[[:space:]]*//[[:space:]]*Output:[[:space:]]*\(.*\)$|\1|p
            t
            s|^[[:space:]]*/\*[[:space:]]*Output:[[:space:]]*\([^*]*\)\*/[[:space:]]*$|\1|p
        ' "$INPUT_ABS" | head -n 1)
        ;;
    tex)
        TARGET_NAME=$(sed -n 's|^[[:space:]]*%[[:space:]]*Output:[[:space:]]*\(.*\)$|\1|p' "$INPUT_ABS" | head -n 1)
        ;;
esac

TARGET_NAME=$(printf '%s\n' "$TARGET_NAME" | sed 's/[[:space:]]*$//')

[ -n "$TARGET_NAME" ] || fail "$ERR_NO_OUTPUT" "missing 'Output: <filename>' comment in $INPUT_FILE"

case $TARGET_NAME in
    */* | . | .. | "$INPUT_BASE") 
        fail "$ERR_NO_OUTPUT" "invalid target filename: '$TARGET_NAME'" 
        ;;
esac

TARGET_PATH=$INPUT_DIR/$TARGET_NAME
[ ! -d "$TARGET_PATH" ] || fail "$ERR_MOVE" "target path is a directory: $TARGET_PATH"

case $FILE_TYPE in
    c)   BUILD_CMD=${CC:-cc} ;;
    cxx) BUILD_CMD=${CXX:-c++} ;;
    tex) BUILD_CMD=${TEX:-pdflatex} ;;
esac

command -v "$BUILD_CMD" >/dev/null 2>&1 || fail "$ERR_NO_COMP" "compiler not found: $BUILD_CMD"

TMP_BASE=${TMPDIR:-/tmp}
case $TMP_BASE in
    /*) ;;
    *) TMP_BASE=$PWD/$TMP_BASE ;;
esac

TMP_DIR=$(mktemp -d "$TMP_BASE/build.XXXXXX") || fail "$ERR_TMP" "failed to create temporary directory"

cd -- "$TMP_DIR" || fail "$ERR_TMP" "failed to enter temporary directory"
TMPDIR=$TMP_DIR
export TMPDIR

case $FILE_TYPE in
    c | cxx)
        spawn "$BUILD_CMD" -Wall -Wextra -O2 -o "$TMP_DIR/result" "$INPUT_ABS" \
            || fail "$ERR_BUILD" "compilation failed for $INPUT_FILE"
        ;;
    tex)
        TEXINPUTS=$INPUT_DIR:${TEXINPUTS:-}
        export TEXINPUTS
        for pass in 1 2; do
            if ! spawn "$BUILD_CMD" -interaction=nonstopmode -halt-on-error \
                -jobname=result -output-directory="$TMP_DIR" "$INPUT_ABS" >/dev/null; then
                [ -f "$TMP_DIR/result.log" ] && grep -A 2 '^!' "$TMP_DIR/result.log" >&2
                fail "$ERR_BUILD" "TeX compilation failed for $INPUT_FILE (pass $pass)"
            fi
        done
        mv -- "$TMP_DIR/result.pdf" "$TMP_DIR/result" \
            || fail "$ERR_BUILD" "TeX failed to produce PDF"
        ;;
esac

[ -f "$TMP_DIR/result" ] || fail "$ERR_BUILD" "compiler did not produce output file"

mv -f -- "$TMP_DIR/result" "$TARGET_PATH" \
    || fail "$ERR_MOVE" "failed to write target: $TARGET_PATH"

printf 'builder: built %s\n' "$TARGET_PATH"
exit 0
