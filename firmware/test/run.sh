#!/bin/sh
# Host tests for the parts of the firmware that do not touch hardware.
#
# No Pico SDK and no board required — the SDK headers are stubbed in stubs/.
# Run from anywhere: firmware/test/run.sh
set -e

here=$(cd "$(dirname "$0")" && pwd)
src="$here/../src"
out=$(mktemp -d)
trap 'rm -rf "$out"' EXIT

CC=${CC:-cc}
CFLAGS="-std=c11 -Wall -Wextra -Werror -I$src -I$here/stubs"

echo "==> syntax-checking every source file"
for file in "$src"/*.c; do
    $CC $CFLAGS -fsyntax-only "$file"
    echo "    $(basename "$file")"
done

echo "==> protocol round trip"
$CC $CFLAGS -o "$out/test_protocol" "$here/test_protocol.c" "$src/config.c" "$src/crc32.c"
"$out/test_protocol"
