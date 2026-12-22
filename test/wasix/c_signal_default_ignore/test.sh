#!/usr/bin/env bash

wasmer run ./main
RESULT=$?
if [ "$RESULT" != "0" ]; then
    echo "Test failed: different exit code ($RESULT vs. 0)" > /dev/stderr
    exit 1
fi

# SIGTERM before any sigaction call: the default action terminates.
OUT=$(wasmer run ./main -- term 2>&1)
RESULT=$?
if [ "$RESULT" = "0" ] || [[ "$OUT" == *"survived"* ]]; then
    echo "Test failed: SIGTERM did not terminate (exit $RESULT): $OUT" > /dev/stderr
    exit 1
fi

echo "c_signal_default_ignore test passed"
