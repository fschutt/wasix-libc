#!/usr/bin/env bash

dir=$(mktemp -d)
wasmer run --volume "$dir:/work" ./main
RESULT=$?
rm -rf "$dir"
if [ "$RESULT" != "0" ]; then
    echo "Test failed: different exit code ($RESULT vs. 0)" > /dev/stderr
    exit 1
fi

echo "c_mman_protect_advise test passed"
