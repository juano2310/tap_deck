#!/bin/sh
# Builds the hardware-free parts of the firmware on this computer and checks them.
# Needs make, a C++17 compiler and Python 3 with Pillow.   sh firmware/host/run_tests.sh
set -e
cd "$(dirname "$0")"
make -s
fail=0
check() { if [ "$2" = "$3" ]; then echo "ok    $1"; else echo "FAIL  $1"; echo "  got:  $2"; echo "  want: $3"; fail=1; fi; }

check "Spotify album link" "$(./host share 'https://open.spotify.com/album/6wiUBliPe76YAVpNEdidpY?si=x' | head -1)" "x-rincon-cpcontainer:1004206cspotify%3aalbum%3a6wiUBliPe76YAVpNEdidpY"
check "Apple Music album link" "$(./host share 'https://music.apple.com/dk/album/amused-to-death/975952384' | head -1)" "x-rincon-cpcontainer:1004206calbum%3a975952384"
check "Apple Music link without a name" "$(./host share 'https://music.apple.com/us/album/1440857781' | head -1)" "x-rincon-cpcontainer:1004206calbum%3a1440857781"
check "not a music link" "$(./host share 'https://example.com/album/1')" "NONE"
check "card data round trip" "$(./host ndef 'https://open.spotify.com/album/6wiUBliPe76YAVpNEdidpY' | tail -1)" "https://open.spotify.com/album/6wiUBliPe76YAVpNEdidpY"

out="${TMPDIR:-/tmp}/tapdeck35ws-screens"
mkdir -p "$out"
./host art ../../../assets/demo/cover.jpg "$out/whole.ppm" > /dev/null
check "cover that arrives in pieces" "$(./host art ../../../assets/demo/cover.jpg "$out/pieces.ppm" pieces)" "rc=0"
check "and looks the same" "$(cmp "$out/whole.ppm" "$out/pieces.ppm" 2>&1)" ""
./host ui "$out" ../../../assets/demo/cover.jpg
echo "screens drawn to $out (PPM files)"
exit $fail
