#!/usr/bin/env bash

# Without a /proc/loadavg the load average is unknown (-1); with one mounted,
# getloadavg reads it.
wasmer run ./main
RESULT=$?
if [ "$RESULT" != "0" ]; then
    echo "Test failed without /proc/loadavg ($RESULT vs. 0)" > /dev/stderr
    exit 1
fi

dir=$(mktemp -d)
echo "0.50 1.25 2.00 1/100 1234" > "$dir/loadavg"
wasmer run --volume "$dir:/proc" ./main
RESULT=$?
rm -rf "$dir"
if [ "$RESULT" != "0" ]; then
    echo "Test failed with /proc/loadavg ($RESULT vs. 0)" > /dev/stderr
    exit 1
fi

echo "c_getloadavg test passed"
