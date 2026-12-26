# YouTube Music on Sonos: can a share link be played?

Research on one Sonos household, 26 December 2026. Nothing in the firmware or the app was changed.

## Answer

**No. A YouTube Music share link alone cannot be turned into something a speaker will enqueue.**

- Sonos does not address YouTube Music items by the ids in the links (`OLAK5uy_…`, `MPREb_…`,
  `PL…`, a video id). It uses its own ids, which the YouTube Music service issues: 48 to 90
  characters starting `ALkSOi`. They are not a re-encoding of the public id that we can compute.
- For one album, two playlists and one track I had both ids for the same item. The Sonos id was
  accepted every time. The public id of the same item was refused in every shape I tried
  (24 shapes, all UPnP error 800; 10 more refusals for two unrelated public ids).
- So there is no rule to add to `sharelink.cpp` for links.

What does work: an id that Sonos already holds plays through the rows `sharelink.cpp` already has,
with service number 72711 and no `sid`, `flags` or `sn`. That only helps if the card carries the
Sonos id instead of the link. See [Recommendation](#recommendation).

## How this was tested

- Speakers found with SoCo 0.33.3. All reads and tests went to the coordinator of the Office group
  (Office, Pool Table Room, Sonos Roam), the room chosen for tests.
- Probe script: `tools/sonos_probe.py`. Each test appended to the queue and then removed exactly
  what it added. Played tests ran 12 seconds and then put the track and position back.
- "Played" below means the speaker reported `PLAYING` and the position advanced. I cannot hear the
  room.
- Public ids were looked up on public YouTube pages without an account, and matched to the Sonos
  items by title, track count and first tracks.
- Masked in everything below: the account number (`sn=N`) and the speaker id (`RINCON_XXXX…`).
  The service manifest also carries key material; none of it is reproduced here.

## The service

`MusicServices ListAvailableServices`, YouTube Music entry:

```xml
<Service Id="284" Name="YouTube Music" Version="1.1" Uri="https://music.googleapis.com/v1:sendRequest" SecureUri="https://music.googleapis.com/v1:sendRequest" ContainerType="MService" Capabilities="32473609"><Policy Auth="AppLink" PollInterval="60"/><Manifest Version="278" Uri="https://cf.ws.sonos.com/p/m/a3fd2ecc-6039-47fe-8ced-1939e070c432"/></Service>
```

Service id 284, so n = 284 × 256 + 7 = **72711**. Every YouTube Music item on the system carries
`SA_RINCON72711_X_#Svc72711-0-Token`.

## Raw captures

### Favourites (`ContentDirectory Browse FV:2`)

An album ("Nevermind") and a playlist ("Lo Mejor del Rock Argentino"), as returned:

```xml
<item id="FV:2/62" parentID="FV:2" restricted="false"><dc:title>Nevermind</dc:title><upnp:class>object.itemobject.item.sonos-favorite</upnp:class><r:ordinal>13</r:ordinal><res protocolInfo="x-rincon-cpcontainer:*:*:*">x-rincon-cpcontainer:1005004cALkSOiHKlsgjZruPlc6m0ELTzKn2_E22egPhqoFQ-SFDKwq5?sid=284&amp;flags=65612&amp;sn=N</res><upnp:albumArtURI>https://yt3.googleusercontent.com/5zD1MULLvF5bvatvjcyAyBHJZyvql_yrnrPfW2g5Sp6a5kRoMxVUlQp9iK6j8YHoIl03ZGwmN4NFW7M=w544-h544-l90-rj</upnp:albumArtURI><r:type>instantPlay</r:type><r:description>YouTube Music</r:description><r:resMD>&lt;DIDL-Lite xmlns:dc=&quot;http://purl.org/dc/elements/1.1/&quot; xmlns:upnp=&quot;urn:schemas-upnp-org:metadata-1-0/upnp/&quot; xmlns:r=&quot;urn:schemas-rinconnetworks-com:metadata-1-0/&quot; xmlns=&quot;urn:schemas-upnp-org:metadata-1-0/DIDL-Lite/&quot;&gt;&lt;item id=&quot;1005004cALkSOiHKlsgjZruPlc6m0ELTzKn2_E22egPhqoFQ-SFDKwq5&quot; parentID=&quot;1005004cALkSOiHKlsgjZruPlc6m0ELTzKn2_E22egPhqoFQ-SFDKwq5&quot; restricted=&quot;true&quot;&gt;&lt;dc:title&gt;Nevermind&lt;/dc:title&gt;&lt;upnp:class&gt;object.container.album.musicAlbum&lt;/upnp:class&gt;&lt;desc id=&quot;cdudn&quot; nameSpace=&quot;urn:schemas-rinconnetworks-com:metadata-1-0/&quot;&gt;SA_RINCON72711_X_#Svc72711-0-Token&lt;/desc&gt;&lt;/item&gt;&lt;/DIDL-Lite&gt;</r:resMD></item>
```

```xml
<item id="FV:2/57" parentID="FV:2" restricted="false"><dc:title>Lo Mejor del Rock Argentino</dc:title><upnp:class>object.itemobject.item.sonos-favorite</upnp:class><r:ordinal>11</r:ordinal><res protocolInfo="x-rincon-cpcontainer:*:*:*">x-rincon-cpcontainer:1006004cALkSOiHF5hq_h1WAs57e1oBuaRBNVvfexRDzlXcqjH3uG8wVNjFNdXOrOA3WxjRolWXFt4z5VSYH4MDA?sid=284&amp;flags=76&amp;sn=N</res><upnp:albumArtURI>https://yt3.googleusercontent.com/KFyX4ftBZUd53-mJXzO9poGXDleeJETDMs2WCtDDyy34BemhWkwJpo9odymmwsqwostIFIa4CTOn=s576</upnp:albumArtURI><r:type>instantPlay</r:type><r:description>YouTube Music</r:description><r:resMD>&lt;DIDL-Lite xmlns:dc=&quot;http://purl.org/dc/elements/1.1/&quot; xmlns:upnp=&quot;urn:schemas-upnp-org:metadata-1-0/upnp/&quot; xmlns:r=&quot;urn:schemas-rinconnetworks-com:metadata-1-0/&quot; xmlns=&quot;urn:schemas-upnp-org:metadata-1-0/DIDL-Lite/&quot;&gt;&lt;item id=&quot;1006004cALkSOiHF5hq_h1WAs57e1oBuaRBNVvfexRDzlXcqjH3uG8wVNjFNdXOrOA3WxjRolWXFt4z5VSYH4MDA&quot; parentID=&quot;1006004cALkSOiHF5hq_h1WAs57e1oBuaRBNVvfexRDzlXcqjH3uG8wVNjFNdXOrOA3WxjRolWXFt4z5VSYH4MDA&quot; restricted=&quot;true&quot;&gt;&lt;dc:title&gt;Lo Mejor del Rock Argentino&lt;/dc:title&gt;&lt;upnp:class&gt;object.container.playlistContainer&lt;/upnp:class&gt;&lt;desc id=&quot;cdudn&quot; nameSpace=&quot;urn:schemas-rinconnetworks-com:metadata-1-0/&quot;&gt;SA_RINCON72711_X_#Svc72711-0-Token&lt;/desc&gt;&lt;/item&gt;&lt;/DIDL-Lite&gt;</r:resMD></item>
```

Four more YouTube Music playlists were already favourites. They have the same shape as the
playlist above, with ids of 80, 80, 86 and 90 characters.

### A playlist started from the Sonos app

"Death Cab for Cutie: The Essentials | New Album 'I Built You A Tower' Out Now", 42 tracks,
started in Office from the Sonos app and then paused.

`AVTransport GetMediaInfo`:

```
NrTracks: 42
MediaDuration: NOT_IMPLEMENTED
CurrentURI: x-rincon-queue:RINCON_XXXXXXXXXXXX01400#0
CurrentURIMetaData:
NextURI:
NextURIMetaData:
PlayMedium: NETWORK
RecordMedium: NOT_IMPLEMENTED
WriteStatus: NOT_IMPLEMENTED
```

`AVTransport GetPositionInfo`:

```
Track: 2
TrackDuration: 0:03:15
TrackMetaData: <DIDL-Lite xmlns:dc="http://purl.org/dc/elements/1.1/" xmlns:upnp="urn:schemas-upnp-org:metadata-1-0/upnp/" xmlns:r="urn:schemas-rinconnetworks-com:metadata-1-0/" xmlns="urn:schemas-upnp-org:metadata-1-0/DIDL-Lite/"><item id="-1" parentID="-1" restricted="true"><res protocolInfo="sonos.com-http:*:application/x-mpegURL:*" duration="0:03:15">x-sonosapi-hls-static:ALkSOiF1TJh1lnHN2pz5VJqE0u5cM_0Q0-QvNyDcoBVxQ3xp?sid=284&amp;flags=8&amp;sn=N</res><r:streamContent></r:streamContent><upnp:albumArtURI>/getaa?s=1&amp;u=x-sonosapi-hls-static%3aALkSOiF1TJh1lnHN2pz5VJqE0u5cM_0Q0-QvNyDcoBVxQ3xp%3fsid%3d284%26flags%3d8%26sn%3dN</upnp:albumArtURI><dc:title>Stone Over Water</dc:title><upnp:class>object.item.audioItem.musicTrack</upnp:class><dc:creator>Death Cab for Cutie</dc:creator><upnp:album>I Built You A Tower</upnp:album></item></DIDL-Lite>
TrackURI: x-sonosapi-hls-static:ALkSOiF1TJh1lnHN2pz5VJqE0u5cM_0Q0-QvNyDcoBVxQ3xp?sid=284&flags=8&sn=N
RelTime: 0:00:10
AbsTime: NOT_IMPLEMENTED
RelCount: 2147483647
AbsCount: 2147483647
```

`ContentDirectory Browse Q:0`, first 5 of 42:

```xml
<item id="Q:0/1" parentID="Q:0" restricted="true"><res protocolInfo="sonos.com-http:*:application/x-mpegURL:*" duration="0:03:15">x-sonosapi-hls-static:ALkSOiF1TJh1lnHN2pz5VJqE0u5cM_0Q0-QvNyDcoBVxQ3xp?sid=284&amp;flags=8&amp;sn=N</res><upnp:albumArtURI>/getaa?s=1&amp;u=x-sonosapi-hls-static%3aALkSOiF1TJh1lnHN2pz5VJqE0u5cM_0Q0-QvNyDcoBVxQ3xp%3fsid%3d284%26flags%3d8%26sn%3dN</upnp:albumArtURI><dc:title>Stone Over Water</dc:title><upnp:class>object.item.audioItem.musicTrack</upnp:class><dc:creator>Death Cab for Cutie</dc:creator><upnp:album>I Built You A Tower</upnp:album></item>
<item id="Q:0/2" parentID="Q:0" restricted="true"><res protocolInfo="sonos.com-http:*:application/x-mpegURL:*" duration="0:03:15">x-sonosapi-hls-static:ALkSOiF1TJh1lnHN2pz5VJqE0u5cM_0Q0-QvNyDcoBVxQ3xp?sid=284&amp;flags=8&amp;sn=N</res><upnp:albumArtURI>/getaa?s=1&amp;u=x-sonosapi-hls-static%3aALkSOiF1TJh1lnHN2pz5VJqE0u5cM_0Q0-QvNyDcoBVxQ3xp%3fsid%3d284%26flags%3d8%26sn%3dN</upnp:albumArtURI><dc:title>Stone Over Water</dc:title><upnp:class>object.item.audioItem.musicTrack</upnp:class><dc:creator>Death Cab for Cutie</dc:creator><upnp:album>I Built You A Tower</upnp:album></item>
<item id="Q:0/3" parentID="Q:0" restricted="true"><res protocolInfo="sonos.com-http:*:application/x-mpegURL:*" duration="0:02:56">x-sonosapi-hls-static:ALkSOiHUXQ0yNtW5QycoIeb6Za3HaKrYVWTjDepvUncd6kky?sid=284&amp;flags=8&amp;sn=N</res><upnp:albumArtURI>/getaa?s=1&amp;u=x-sonosapi-hls-static%3aALkSOiHUXQ0yNtW5QycoIeb6Za3HaKrYVWTjDepvUncd6kky%3fsid%3d284%26flags%3d8%26sn%3dN</upnp:albumArtURI><dc:title>Full of Stars</dc:title><upnp:class>object.item.audioItem.musicTrack</upnp:class><dc:creator>Death Cab For Cutie</dc:creator></item>
<item id="Q:0/4" parentID="Q:0" restricted="true"><res protocolInfo="sonos.com-http:*:application/x-mpegURL:*" duration="0:03:50">x-sonosapi-hls-static:ALkSOiFrdGs4g7PeB3WPWe81o8CGKm8ScqkgMfxofH21CCpa?sid=284&amp;flags=8&amp;sn=N</res><upnp:albumArtURI>/getaa?s=1&amp;u=x-sonosapi-hls-static%3aALkSOiFrdGs4g7PeB3WPWe81o8CGKm8ScqkgMfxofH21CCpa%3fsid%3d284%26flags%3d8%26sn%3dN</upnp:albumArtURI><dc:title>Trap Door</dc:title><upnp:class>object.item.audioItem.musicTrack</upnp:class><dc:creator>Death Cab For Cutie</dc:creator></item>
<item id="Q:0/5" parentID="Q:0" restricted="true"><res protocolInfo="sonos.com-http:*:application/x-mpegURL:*" duration="0:03:18">x-sonosapi-hls-static:ALkSOiEwILUaXSSxtd7WIurYKrxOgx9tNhoKSmnCrvNTtwFf?sid=284&amp;flags=8&amp;sn=N</res><upnp:albumArtURI>/getaa?s=1&amp;u=x-sonosapi-hls-static%3aALkSOiEwILUaXSSxtd7WIurYKrxOgx9tNhoKSmnCrvNTtwFf%3fsid%3d284%26flags%3d8%26sn%3dN</upnp:albumArtURI><dc:title>Pep Talk</dc:title><upnp:class>object.item.audioItem.musicTrack</upnp:class><dc:creator>Death Cab For Cutie</dc:creator></item>
```

`GetMediaInfo` only says "the queue". The playlist the app enqueued shows up in the AVTransport
event (`EnqueuedTransportURI` and `EnqueuedTransportURIMetaData`, read with
`sonos_probe.py source`; the metadata is shown as SoCo parsed it):

```
transport_state: PAUSED_PLAYBACK
current_play_mode: NORMAL
number_of_tracks: 42
current_track: 2
av_transport_uri: x-rincon-queue:RINCON_XXXXXXXXXXXX01400#0
enqueued_transport_uri: x-rincon-cpcontainer:00060000ALkSOiEpYNjD4dGmDQuevGYUZEbxGiuyOluv7pEgjDKCkz3heSnhM09BV_KZ_zso9srEf2s7K9JKS1Fp?sid=284&flags=0&sn=N
enqueued_transport_uri_meta_data: {"parent_id": "-1", "item_id": "00060000ALkSOiEpYNjD4dGmDQuevGYUZEbxGiuyOluv7pEgjDKCkz3heSnhM09BV_KZ_zso9srEf2s7K9JKS1Fp", "restricted": true, "title": "Death Cab for Cutie: The Essentials | New Album 'I Built You A Tower’ Out Now", "desc": "SA_RINCON72711_X_#Svc72711-0-Token"}
```

### Tracks of an album, once enqueued

"Nevermind" expands to 13 tracks. The first three:

```xml
<item id="Q:0/43" parentID="Q:0" restricted="true"><res protocolInfo="sonos.com-http:*:application/x-mpegURL:*" duration="0:05:02">x-sonosapi-hls-static:ALkSOiGjXytuPQznM_5F5vdAaG92JaeuKPp8ZrLTNOh_rJZl?sid=284&amp;flags=8&amp;sn=N</res><upnp:albumArtURI>/getaa?s=1&amp;u=x-sonosapi-hls-static%3aALkSOiGjXytuPQznM_5F5vdAaG92JaeuKPp8ZrLTNOh_rJZl%3fsid%3d284%26flags%3d8%26sn%3dN</upnp:albumArtURI><dc:title>Smells Like Teen Spirit</dc:title><upnp:class>object.item.audioItem.musicTrack</upnp:class><dc:creator>Nirvana</dc:creator><upnp:album>Nevermind</upnp:album></item>
<item id="Q:0/44" parentID="Q:0" restricted="true"><res protocolInfo="sonos.com-http:*:application/x-mpegURL:*" duration="0:04:16">x-sonosapi-hls-static:ALkSOiGw2tmZzZXGlZtut_la9Hs8-6XrNBepJVUNBMmGLpSe?sid=284&amp;flags=8&amp;sn=N</res><upnp:albumArtURI>/getaa?s=1&amp;u=x-sonosapi-hls-static%3aALkSOiGw2tmZzZXGlZtut_la9Hs8-6XrNBepJVUNBMmGLpSe%3fsid%3d284%26flags%3d8%26sn%3dN</upnp:albumArtURI><dc:title>In Bloom</dc:title><upnp:class>object.item.audioItem.musicTrack</upnp:class><dc:creator>Nirvana</dc:creator><upnp:album>Nevermind</upnp:album></item>
<item id="Q:0/45" parentID="Q:0" restricted="true"><res protocolInfo="sonos.com-http:*:application/x-mpegURL:*" duration="0:03:39">x-sonosapi-hls-static:ALkSOiFg4wlrdL887izimDayV6MKvuyZcY7v9MpUNYK98OQy?sid=284&amp;flags=8&amp;sn=N</res><upnp:albumArtURI>/getaa?s=1&amp;u=x-sonosapi-hls-static%3aALkSOiFg4wlrdL887izimDayV6MKvuyZcY7v9MpUNYK98OQy%3fsid%3d284%26flags%3d8%26sn%3dN</upnp:albumArtURI><dc:title>Come As You Are</dc:title><upnp:class>object.item.audioItem.musicTrack</upnp:class><dc:creator>Nirvana</dc:creator><upnp:album>Nevermind</upnp:album></item>
```

## The ids side by side

| item | id in the share link | id Sonos uses |
|---|---|---|
| Nevermind (album, 13 tracks) | `playlist?list=OLAK5uy_nN3UV5AlNbRP9di-cmgC-ACgL8JLK6jGk` or `browse/MPREb_zuVOMrWTZNc` | `ALkSOiHKlsgjZruPlc6m0ELTzKn2_E22egPhqoFQ-SFDKwq5` |
| Death Cab for Cutie: The Essentials (playlist, 42) | `playlist?list=PLVuKHi9v2Rn7Ac5mKNpQXbehQI5J0JWnW` | `ALkSOiEpYNjD4dGmDQuevGYUZEbxGiuyOluv7pEgjDKCkz3heSnhM09BV_KZ_zso9srEf2s7K9JKS1Fp` |
| Lo Mejor del Rock Argentino (playlist, 130 listed, 128 on Sonos) | `playlist?list=PLu-6KovYENmuiguSOnW0AxC5fISe5zwJV` | `ALkSOiHF5hq_h1WAs57e1oBuaRBNVvfexRDzlXcqjH3uG8wVNjFNdXOrOA3WxjRolWXFt4z5VSYH4MDA` |
| Smells Like Teen Spirit (track 1 of the album) | `watch?v=hTWKbfoikeg` | `ALkSOiGjXytuPQznM_5F5vdAaG92JaeuKPp8ZrLTNOh_rJZl` |

No `list=RDCLAK5uy_…` playlist was among the known pairs.

**Can one be derived from the other? No.**

- The public id does not appear in the Sonos id: not as text, not in the decoded bytes, not as
  base64 (checked for all five public ids above).
- Decoded from base64url, every Sonos id starts with the same 5 bytes (`00 b9 12 3a 21`) and the
  rest has no visible structure.
- The Sonos id is stable: the same track came back with the same id on every enqueue, and the
  favourites that were on the system before this session still play. So it is a fixed id per item,
  but one only the service can produce.
- Tracks are not one-to-one with videos. The first two entries of the Death Cab playlist are two
  different videos of "Stone Over Water"; in the Sonos queue both are the same track id. So the
  track pair in the table is the weakest of the four.
- Length follows the item: 48 characters for a track and for the album, 80 for both 34-character
  `PL…` playlists. That fits a public id wrapped and encrypted by the service. It is a guess, and
  it would not help without the service's key.
- The album's Sonos id is as short as a track's, so it does not stand for the 41-character
  `OLAK5uy_` id.
- The speaker refuses the public id of the very same item (next section).

The ids come from the YouTube Music service behind the `Uri` above. It is `Auth="AppLink"`, so it
works with the household's linked account. Three requests I sent it without Sonos credentials got
HTTP 403, and I went no further. The speaker's `/status/accounts` page is empty on this firmware.

## Prefix, class and flags by kind

The 8 hex characters after `x-rincon-cpcontainer:` and at the start of the item id:

| kind | as a favourite | as the Sonos app enqueued it | accepted from us |
|---|---|---|---|
| album | `1005004c`, `flags=65612`, `object.container.album.musicAlbum` | not captured | `1005004c`; also `1004206c` with key `00040000` |
| playlist | `1006004c`, `flags=76`, `object.container.playlistContainer` | `00060000`, `flags=0` | `1006004c`, `00060000`, `1006206c` |
| track | not captured | in the queue: `x-sonosapi-hls-static:<id>?sid=284&flags=8&sn=N`, `object.item.audioItem.musicTrack` | bare id with key `00032020` or `10032020`; `x-sonosapi-hls-static:<id>` |

- One favourite had the class `object.container.playlistContainer.#PLAYLIST` and a parent id
  starting `10050044`.
- One track in a chart playlist had `flags=65544`.
- `sid`, `flags` and `sn` can be left out of the URI, the way SoCo does. The speaker adds them.

## Tests

All in Office. "Token" means the Sonos id from the table above.

| # | sent to `AddURIToQueue` | result | played? |
|---|---|---|---|
| 1 | Favourite "Top 100 Songs Argentina": its `res` and `r:resMD` unchanged | 100 tracks added | yes, 12 s |
| 2 | Same token, built like `sharelink.cpp`: prefix and key `1006004c`, no `sid`/`flags`/`sn`, empty title | 100 tracks added | yes, 12 s |
| 3 | Same token, the firmware's playlist row (`1006206c`) | 100 tracks added | yes, 12 s |
| 4 | Two unrelated public ids (a `PL…` playlist, an `OLAK5uy_…` album), 10 shapes | all refused, error 800 | no |
| 5 | Album token, favourite's prefix `1005004c` | 13 tracks added | not played |
| 6 | Album token, the firmware's album row (prefix `1004206c`, key `00040000`) | 13 tracks added | yes, 12 s ("Smells Like Teen Spirit") |
| 7 | Playlist token as the app sent it (`00060000`), and with the firmware's playlist row | 42 tracks added each time | not played |
| 8 | Public ids of "Nevermind", 11 shapes | all refused, error 800 | no |
| 9 | Public ids of the two playlists, 8 shapes | all refused, error 800 | no |
| 10 | Track token: bare id with key `00032020`, with key `10032020`, and as `x-sonosapi-hls-static:<id>` | 1 track added each time, title and duration filled in | not played |
| 11 | Public video id `hTWKbfoikeg`, 5 shapes | all refused, error 800 | no |

Shapes tried for public ids, each as both the URI and the item id:

- Album: `OLAK5uy_…`, `VLOLAK5uy_…`, `MPREb_…`, the 11 characters after `MPREb_`, `album%3a` +
  each id, and the full share link percent-encoded. Prefixes `1005004c`, `1004206c` (with keys
  `1004206c` and `00040000`), `1006206c` and `1006004c`.
- Playlist: `PL…`, `VLPL…`, `playlist%3aPL…`, `playlist%2fPL…`, and the full share link
  percent-encoded. Prefixes `00060000`, `1006004c` and `1006206c`.
- Track: the bare video id with keys `00032020` and `10032020`, `x-sonosapi-hls-static:<id>` with
  and without `?sid=284&flags=8&sn=N`, and `x-sonos-http:<id>.mp4?sid=284&flags=8&sn=N`.

The speaker checks an item with the service when it is enqueued, tracks included, so a refusal
needs no playback to confirm.

Step 5 of the plan (build the URI from a new link alone and play it) could not be run as written,
because no rule appeared. Tests 8, 9 and 11 are the closest equivalent: public ids of items whose
Sonos ids are known to work.

## Fallback: playing a favourite

Enqueuing a favourite's `res` with its `r:resMD` unchanged works.

- "Top 100 Songs Argentina": 100 tracks, played (test 1).
- "Nevermind": 13 tracks added, not played.
- "Lo Mejor del Rock Argentino": 128 tracks added, not played.

The same id also works without the favourite's `sid`, `flags` and `sn` (tests 2, 3, 5 and 6).

## Recommendation

**Do not add YouTube Music as a share-link service.** There is nothing to build the URI from.

It may still be worth recognising the link shapes so the app can say "YouTube Music links cannot
be played" instead of "unknown link":

- `music.youtube.com/playlist?list=OLAK5uy_…`, `PL…` or `RDCLAK5uy_…`
- `music.youtube.com/browse/MPREb_…`
- `music.youtube.com/watch?v=…`

**If YouTube Music cards are wanted anyway, the card has to carry the Sonos id.** The id can only
be read from the household's own speakers, after the item has been through the Sonos app once:

- from the AVTransport event of the room it is playing in (`EnqueuedTransportURI`), or
- from a favourite (`FV:2`, the `res`).

In both cases the id is what remains after removing `x-rincon-cpcontainer:`, the 8 hex characters
and the `?sid=…` query. `sharelink.cpp` would then need:

| what | value |
|---|---|
| service | YouTube Music, one service number: **72711** |
| `encoded` | the Sonos id as is (letters, digits, `-`, `_`; nothing to escape) |
| album | existing row: prefix `x-rincon-cpcontainer:1004206c`, key `00040000`, `object.container.album.musicAlbum` (test 6) |
| playlist | existing row: prefix and key `1006206c`, `object.container.playlistContainer` (tests 3 and 7) |
| track | existing row: no prefix, key `00032020`, `object.item.audioItem.musicTrack` (test 10, enqueued but not played) |
| card format | a new one, since this is not a link: it must say the service, the kind and the id (48 to 90 characters) |

Not tested, and to check before building on this:

- whether an id read in one household plays in another household or with another account;
- how long an id stays valid (the oldest favourite here still plays, age unknown);
- a single track played on its own, and an `RDCLAK5uy_…` playlist.

## Tooling

`tools/sonos_probe.py` (needs `pip install soco`) talks only to the speakers on the LAN:

```
python tools/sonos_probe.py rooms
python tools/sonos_probe.py capture "<room or ip>" --out <folder>
python tools/sonos_probe.py source "<room or ip>"
python tools/sonos_probe.py favourite "<room or ip>" --title "<favourite>" [--play]
python tools/sonos_probe.py enqueue "<room or ip>" --uri <uri> --item-id <id> --cls <class> [--play]
python tools/sonos_probe.py sweep "<room or ip>" --file <candidates.txt>
```

On this 17-speaker system discovery by room name sometimes misses rooms; the coordinator's IP
address always works. `capture` writes unmasked speaker replies, so point `--out` outside the repo.
