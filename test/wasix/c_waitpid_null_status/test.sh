#!/usr/bin/env bash

wasmer run ./main
RESULT=$?
if [ "$RESULT" != "0" ]; then
    echo "Test failed: different exit code ($RESULT vs. 0)" > /dev/stderr
    exit 1
fi

echo "c_waitpid_null_status test passed"
