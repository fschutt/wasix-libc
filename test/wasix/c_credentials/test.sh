#!/usr/bin/env bash

# Once as the default user, once as root (the drop of privileges).
for ids in "" "--uid 0 --gid 0"; do
    # shellcheck disable=SC2086
    wasmer run $ids ./main
    RESULT=$?
    if [ "$RESULT" != "0" ]; then
        echo "Test failed ($ids): different exit code ($RESULT vs. 0)" > /dev/stderr
        exit 1
    fi
done

echo "c_credentials test passed"
