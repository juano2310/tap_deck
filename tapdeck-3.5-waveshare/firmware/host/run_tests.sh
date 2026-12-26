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
check "address taken apart" "$(./host url 'https://Example.com:8443/a/B.jpg?x=1#top')" "https Example.com 8443 /a/B.jpg?x=1"
check "address without a path" "$(./host url 'http://example.com')" "http example.com 80 /"
check "not an address" "$(./host url '/getaa?s=1&u=x')" "NONE"
check "Amazon cover, small and plain" "$(./host cover 'https://m.media-amazon.com/images/I/71abcDEF._UL600_.jpg' 192 | tr '\n' ' ')" "http://ecx.images-amazon.com/images/I/71abcDEF._SL192_QL65_.jpg http://ecx.images-amazon.com/images/I/71abcDEF._SL192_QL40_.jpg http://ecx.images-amazon.com/images/I/71abcDEF._SL128_QL40_.jpg https://m.media-amazon.com/images/I/71abcDEF._SL192_QL65_.jpg https://m.media-amazon.com/images/I/71abcDEF._UL600_.jpg "
check "Apple cover, without https" "$(./host cover 'https://is1-ssl.mzstatic.com/image/thumb/Music/7f/9f/d6/mzi.abc.jpg/600x600bb.jpg' 288 | tr '\n' ' ')" "http://is1.mzstatic.com/image/thumb/Music/7f/9f/d6/mzi.abc.jpg/288x288bb.jpg https://is1-ssl.mzstatic.com/image/thumb/Music/7f/9f/d6/mzi.abc.jpg/288x288bb.jpg https://is1-ssl.mzstatic.com/image/thumb/Music/7f/9f/d6/mzi.abc.jpg/600x600bb.jpg "
check "Deezer cover" "$(./host cover 'https://cdn-images.dzcdn.net/images/cover/abc/1000x1000-000000-80-0-0.jpg' 192 | head -1)" "https://cdn-images.dzcdn.net/images/cover/abc/192x192-000000-80-0-0.jpg"
check "any other cover, as it is" "$(./host cover 'https://i.scdn.co/image/ab67616d0000b273abc' 192 | tr '\n' ' ')" "https://i.scdn.co/image/ab67616d0000b273abc "
./host art ../../../assets/demo/cover.jpg "$out/whole.ppm" > /dev/null
check "cover that arrives in pieces" "$(./host art ../../../assets/demo/cover.jpg "$out/pieces.ppm" pieces)" "rc=0"
check "and looks the same" "$(cmp "$out/whole.ppm" "$out/pieces.ppm" 2>&1)" ""
check "cover kept in a quarter of the memory" "$(./host keep ../../../assets/demo/cover.jpg)" "rc=0 drawn=1 close=yes"
check "three covers before, three after" "$(./host store)" "room for 7: yes, wrong: 0"
check "event from a speaker" "$(./host event)" '1|7|207|Fast & <Loud>|Some Band|The "Album"|/getaa?s=1&u=a|/getaa?s=1&u=x-sonos-http%3anext.mp4'
./host ui "$out" ../../../assets/demo/cover.jpg
echo "screens drawn to $out (PPM files)"
exit $fail
