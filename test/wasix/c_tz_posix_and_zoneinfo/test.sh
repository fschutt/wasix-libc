#!/usr/bin/env bash

# The program writes its zoneinfo files into the folder mounted at
# /usr/share/zoneinfo and into /work, then reads them back through TZ.
dir=$(mktemp -d)
mkdir -p "$dir/zoneinfo" "$dir/work"
wasmer run --volume "$dir/zoneinfo:/usr/share/zoneinfo" --volume "$dir/work:/work" ./main
RESULT=$?
rm -rf "$dir"
if [ "$RESULT" != "0" ]; then
    echo "Test failed ($RESULT vs. 0)" > /dev/stderr
    exit 1
fi

echo "c_tz_posix_and_zoneinfo test passed"
