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
# A card that is put back does not start its album over when the room still has it.
ALBUM="https://music.apple.com/us/album/1440783617"
from() { for u in "$@"; do ./host from "$ALBUM" "$u"; done | tr '\n' ' '; }
check "music of the card" "$(from x-rincon-cpcontainer:1004206calbum%3a1440783617 'x-rincon-cpcontainer:1004206calbum%3A1440783617?sid=204&flags=8300&sn=9')" "yes yes "
check "other music" "$(from x-rincon-cpcontainer:1004206calbum%3a1377813284 x-rincon-cpcontainer:1004206calbum%3a14407836170 x-rincon-stream:RINCON_000E58AAAAAA01400 '')" "no no no no "
check "Spotify album, Spotify playlist" "$(./host from 'https://open.spotify.com/album/6wiUBliPe76YAVpNEdidpY' 'x-rincon-cpcontainer:1004206cspotify%3aalbum%3a6wiUBliPe76YAVpNEdidpY?sid=12'; ./host from 'https://open.spotify.com/album/6wiUBliPe76YAVpNEdidpY' 'x-rincon-cpcontainer:1006206cspotify%3aplaylist%3a37i9dQZF1DXcBWIGoYBM5M' | tr '\n' ' ')" "yes
no "
check "card data round trip" "$(./host ndef 'https://open.spotify.com/album/6wiUBliPe76YAVpNEdidpY' | tail -1)" "https://open.spotify.com/album/6wiUBliPe76YAVpNEdidpY"

# Game cards. The record is the one Zaparoo writes itself: text, in English, UTF-8.
check "game card, byte for byte" "$(./host ndef '@SNES/Moon Patrol' | head -1)" "0318D101145402656E40534E45532F4D6F6F6E20506174726F6CFE00"
check "game card round trip" "$(./host ndef '@SNES/Moon Patrol (region:us) (lang:en)' | tail -1)" "@SNES/Moon Patrol (region:us) (lang:en)"
check "long game card round trip" "$(./host ndef "@SNES/$(printf 'x%.0s' $(seq 1 300))" | tail -1)" "@SNES/$(printf 'x%.0s' $(seq 1 300))"
check "a game" "$(./host card D1010B5402656E40534E45532F4162)" "game @SNES/Ab"
check "a command for Zaparoo" "$(./host card D101115402656E2A2A73746F703A687474703A2F2F)" "game **stop:http://"
check "a link stored as text" "$(./host card D1010D5402656E73706F746966793A6162)" "link spotify:ab"
check "some text before a link" "$(./host card 9101055402656E486951010855046578616D706C65)" "link https://example"
check "a game's text before a link: the link, as always" "$(./host card 9101065402656E402F4151010855046578616D706C65)" "link https://example"
check "some text before a game" "$(./host card 9101055402656E48695101065402656E402F41)" "game @/A"
check "only text" "$(./host card D101055402656E4869)" "text Hi"
check "cut off on the card" "$(./host card D101205402656E4869)" "nothing "
check "a record that claims to be huge" "$(./host card C101FFFFFFF05402656E4869)" "nothing "
check "game to start" "$(./host game '@Arcade/Moon Patrol (region:us) (rev:g)')" "game Moon Patrol"
check "game with a slash in its name" "$(./host game '@PSX/Cat/Dog 2?launcher=x')" "game Cat/Dog 2"
check "game by its file" "$(./host game '**launch:/games/SNES/Moon Patrol (USA).sfc')" "game Moon Patrol"
check "more than a game" "$(./host game '@SNES/Moon Patrol||**execute:x' | cut -d' ' -f1)" "no"
check "another command" "$(./host game '**execute:x' | cut -d' ' -f1)" "no"
check "a link is no game" "$(./host game 'https://example.com/a' | cut -d' ' -f1)" "no"
check "MiSTer by name" "$(./host mister mister.local)" "mister.local 7497"
check "MiSTer with a port" "$(./host mister 192.168.1.60:8000)" "192.168.1.60 8000"
check "not a MiSTer" "$(./host mister 'http://mister'; ./host mister 'a b'; ./host mister ''; ./host mister 'a:99999')" "NONE
NONE
NONE
NONE"
check "asking for a game" "$(./host zapsend '@X/A "b" \')" '81CD01020304
{"jsonrpc":"2.0","id":"run","method":"run","params":{"text":"@X/A \"b\" \\"}}'
check "asking with a long text" "$(./host zapsend "@X/$(printf 'y%.0s' $(seq 1 100))" | head -1)" "81FE00A701020304"
check "a game started" "$(./host zap '{"jsonrpc":"2.0","method":"media.started","params":{"systemId":"SNES","systemName":"Super Nintendo","mediaPath":"a/b","mediaName":"Cat \u0026 Dog \"2\" \u00e9\ud83d\ude00","slot":"primary"}}')" 'whole media.started|||Cat & Dog "2" é😀|Super Nintendo|||primary|||'
check "a game that runs" "$(./host zap '{"result":{"zapScript":"@SNES/Cat","launcherControls":[{"mediaName":"no"},"stop"],"systemName":"Super Nintendo","mediaName":"Cat","slot":"primary","mediaId":558,"tags":{"mediaName":"no"}},"jsonrpc":"2.0","id":"active"}')" "whole active|||Cat|Super Nintendo|558|@SNES/Cat|primary|||"
check "no game runs" "$(./host zap '{"result":null,"jsonrpc":"2.0","id":"active"}')" "whole active||||||||||"
check "a game that is not there" "$(./host zap '{"error":{"code":1,"message":"media not found","data":{"category":"media_not_found"}},"jsonrpc":"2.0","id":"run"}')" "whole run|failed|media_not_found||||||||"
check "a picture" "$(./host zap '{"result":{"extension":"jpg","contentType":"image/jpeg","data":"SGVsbG8gVGFwIERlY2s=","typeTag":"boxart"},"jsonrpc":"2.0","id":"cover"}')" "whole cover|||||||||image/jpeg|Hello Tap Deck"
check "a message cut off" "$(./host zap '{"result":{"mediaName":"Ca')" "cut |||Ca|||||||"
check "no cover before its place is wiped" "$(./host wipe)" "0 new 0 new "
check "tall cover, whole" "$(./host whole ../../../assets/demo/cover.jpg 2 1)" "rc=0 wrong=0, in hundredths: from 25 0, size 50 100"
check "wide cover, whole" "$(./host whole ../../../assets/demo/cover.jpg 1 2)" "rc=0 wrong=0, in hundredths: from 0 25, size 100 50"
check "small tall cover, whole" "$(./host whole ../../../assets/demo/cover.jpg 8 4)" "rc=0 wrong=0, in hundredths: from 25 0, size 50 100"
check "taps on the game and the music" "$(./host taps | sed 's/ $//' | tr '\n' '/')" "- stop - - | music stop - music/prev toggle next menu | prev toggle next game/- toggle - menu/"
check "taps on seven rooms: back, the first, the last, below them" "$(./host rooms 7 20 20 100 60 100 440 100 470)" "back/pick 0/pick 6/-/"
check "taps on ten rooms: the last of a page, on, the same place, on and nothing there, back a page" "$(./host rooms 10 100 380 260 440 100 60 100 380 260 440 100 60 60 440 100 60 160 440)" "pick 5/-/pick 6/-/-/pick 6/-/pick 0/-/"

check "a menu with all its rows: each can be tapped" "$(./host menu 5)" "back: 56/row 0: 56/row 1: 56/row 9: 56/row 3: 56/row 4: 56/-: 144/"
check "a menu with all six rows" "$(./host menu 6)" "back: 56/row 0: 56/row 1: 56/row 9: 56/row 3: 56/row 4: 56/row 14: 56/-: 88/"

# The knob: pressed it opens the menu, turned it goes from row to row, pressed again it takes one.
check "knob: turning opens nothing, a press the menu" "$(./host knob 7 3 -2 p)" "menu/"
check "knob: another room, two on from the one chosen" "$(./host knob 7 p p 2 p)" "menu/room/pick 4/"
check "knob: the last room" "$(./host knob 7 p p 99 p)" "menu/room/pick 6/"
check "knob: rooms on the next page" "$(./host knob 10 p p 6 p)" "menu/room/pick 8/"
check "knob: back from the rooms, back from the menu" "$(./host knob 7 p p -9 p -9 p)" "menu/room/back/back/"
check "knob: a page of the menu starts on what is chosen" "$(./host knob 7 p 2 p p)" "menu/use/for both/"
check "knob: one brightness after the other" "$(./host knob 7 p 1 p 2 p 1 p -3 p)" "menu/brightness/low/night/high/"
check "knob: after a touch it first shows where it is" "$(./host knob 7 p touch 2 p)" "menu/room/"
check "knob: no speakers" "$(./host knob 0 p p p)" "menu/room/back/"

# Sources other than the queue. An event names a line-in " ", an answer does not describe it at all:
# the two have to come out the same, or the screen goes back and forth between them.
LINE="x-rincon-stream:RINCON_000E58AAAAAA01400:0"
check "line-in, in an event" "$(./host source "$LINE" '<DIDL-Lite><item><dc:title> </dc:title><upnp:class>object.item</upnp:class></item></DIDL-Lite>')" "Line-in|Line-in||||0|amp"
check "line-in, in an answer" "$(./host source "$LINE" 'NOT_IMPLEMENTED')" "Line-in|Line-in||||0|amp"
check "line-in with a name" "$(./host source "$LINE" 'NOT_IMPLEMENTED' Turntable Office)" "Line-in|Turntable|Office|||0|turntable"
check "line-in, its name not known" "$(./host source "$LINE" 'NOT_IMPLEMENTED' '' Office)" "Line-in|Line-in|Office|||0|amp"
check "TV" "$(./host source 'x-sonos-htastream:RINCON_000E58AAAAAA01400:spdif' 'NOT_IMPLEMENTED' '' Den)" "TV|TV|Den|||0|tv"
RADIO="x-rincon-mp3radio://example.com/live.mp3"
radio() { ./host source "$RADIO" "<item><r:streamContent>$1</r:streamContent><upnp:albumArtURI>/a</upnp:albumArtURI><dc:title>live.mp3</dc:title></item>" "$2"; }
check "radio with a song" "$(radio 'Some Band - A Song - Live' 'Station One')" "Radio|A Song - Live|Some Band|Station One|/a|0|radio"
check "radio with a song, in fields" "$(radio 'BR P|TYPE=SNG|TITLE A Song|ARTIST Some Band|ALBUM ' 'Station One')" "Radio|A Song|Some Band|Station One|/a|0|radio"
check "radio that says nothing" "$(radio '' 'Station One')" "Radio|Station One|Radio||/a|0|radio"
check "radio that connects" "$(radio 'ZPSTR_CONNECTING' 'Station One')" "Radio|Station One|Radio||/a|0|radio"
check "radio, its name not known" "$(radio '' '')" "Radio|Radio|||/a|0|radio"
check "a song in a queue is no radio" "$(./host source 'x-sonosapi-hls-static:abc?sid=284' '<dc:title>A Song</dc:title><upnp:albumArtURI>/a</upnp:albumArtURI>')" "|A Song|||/a|1|-"
check "AirPlay without a title" "$(./host source 'x-sonos-vli:RINCON_000E58AAAAAA01400:2,airplay:abc' '<upnp:albumArtURI>/a</upnp:albumArtURI><dc:title></dc:title>')" "|AirPlay|||/a|1|phone"
check "AirPlay without a cover" "$(./host source 'x-sonos-vli:RINCON_000E58AAAAAA01400:2,airplay:abc' '<dc:title>A Song</dc:title>')" "|A Song||||1|phone"
# The icon of a line-in: by its name, else by the icon chosen in the Sonos app.
icon() { ./host source "$LINE" 'NOT_IMPLEMENTED' "$1" Office "$2" | cut -d'|' -f7; }
check "icons by name" "$(for n in 'CD Player' 'Apple TV' AppleTV 'My iMac' iPhone 'Chromecast Audio' 'Old Radio' 'Vinyl'; do icon "$n" AudioComponent; done | tr '\n' ' ')" "disc tv tv computer phone phone radio turntable "
check "icons by the one chosen" "$(for i in Turntable CDPlayer AudioComponent ''; do icon 'Living room set' "$i"; done | tr '\n' ' ')" "turntable disc amp amp "
check "the name comes first" "$(icon 'CD Player' Turntable)" "disc"
check "words inside other words" "$(for n in Microphone Machine 'Audio Component'; do icon "$n" ''; done | tr '\n' ' ')" "amp amp amp "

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
check "event from a speaker" "$(./host event)" '1|7|207|Fast & <Loud>|Some Band|The "Album"|/getaa?s=1&u=a|/getaa?s=1&u=x-sonos-http%3anext.mp4|x-rincon-cpcontainer:1004206calbum%3a12?a&b'
order() { ./host event "$@" | tail -1; }
check "how the queue is played" "$(for m in NORMAL REPEAT_ALL REPEAT_ONE SHUFFLE SHUFFLE_NOREPEAT; do order $m; done | tr '\n' '/')" "1 of 12/2 of 12/3 of 12/4 of 12/4 of 12/"
check "shuffle on and off, whether it repeats or not" "$(./host modes NORMAL REPEAT_ALL REPEAT_ONE SHUFFLE_NOREPEAT SHUFFLE SHUFFLE_REPEAT_ONE)" "SHUFFLE_NOREPEAT NORMAL/SHUFFLE REPEAT_ALL/SHUFFLE_REPEAT_ONE REPEAT_ONE/SHUFFLE_NOREPEAT NORMAL/SHUFFLE REPEAT_ALL/SHUFFLE_REPEAT_ONE REPEAT_ONE/"
check "music that is not from the queue" "$(order NORMAL x-sonos-vli:R:2,airplay:a)" "5 of 0"
# Next and Previous: the screen goes at once, the speaker is sent once, when the taps stop.
check "skip: one song" "$(./host skip 12 3 n 480 40 =3 500 =4)" "4 [4] shows 4"
check "skip: four in a row, one request" "$(./host skip 12 3 n 300 n 300 n 400 n 700 =7)" "4 5 6 7 [7] shows 7"
check "skip: there and back, the music plays on" "$(./host skip 12 3 n 200 n 200 p 200 p 2000)" "4 5 4 3 [-] shows 3"
check "skip: on while the speaker is on its way" "$(./host skip 12 3 n 700 n 200 =4 100 n 700 =6)" "4 [4] 5 6 [6] shows 6"
check "skip: back while the speaker is on its way" "$(./host skip 12 3 n 700 p 700 =3)" "4 [4] 3 [3] shows 3"
check "skip: the first and the last song" "$(./host skip 5 4 n n n p p p p p p 700 =1)" "5 5 5 4 3 2 1 1 1 [1] shows 1"
check "skip: a queue that starts over" "$(./host skip -5 4 n n n p p p 700)" "5 1 2 1 5 4 [-] shows 4"
check "skip: refused" "$(./host skip 12 3 n 700 ! 20)" "4 [4] shows 3"
check "skip: the speaker never says it is there" "$(./host skip 12 3 n 7000; ./host skip 12 3 n 9000)" "4 [4] shows 4
4 [4] shows 3"
check "skip: a song ends meanwhile" "$(./host skip 12 3 n 100 =4 600)" "4 [-] shows 4"
check "the songs around" "$(./host songs)" "wrong: 0, empty: 1"
./host ui "$out" ../../../assets/demo/cover.jpg
echo "screens drawn to $out (PPM files)"
exit $fail
