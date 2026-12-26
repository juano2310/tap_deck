"""Probe a Sonos system to learn how a music service's items are addressed.

Written for the YouTube Music research in docs/youtube-music.md. Needs `pip install soco`.

  python tools/sonos_probe.py rooms
  python tools/sonos_probe.py capture "<room>" --out <folder>     reads only, changes nothing
  python tools/sonos_probe.py enqueue "<room>" --uri <uri> --meta-file <didl.xml> [--play] [--keep]
  python tools/sonos_probe.py sweep "<room>" --file <candidates.txt>   lines of: <uri> <item id> <class>
  python tools/sonos_probe.py favourite "<room>" --title "<favourite>" [--play] [--keep]
  python tools/sonos_probe.py state "<room>"
  python tools/sonos_probe.py source "<room>"                     the album or playlist the queue came from

<room> is a room name or a speaker's IP address. `enqueue` and `favourite` append to the queue,
play for 12 s with --play, then remove what they added unless --keep is given. They refuse a
room that is playing.

`capture` writes what the speaker returns, unedited. Those files hold the household's room
names, ids and account numbers: keep them out of the repo.
"""

import argparse
import json
import pathlib
import re
import sys
import time

import soco


def speakers():
    found = soco.discover(timeout=5)
    if not found:
        sys.exit("No Sonos speakers answered.")
    return found


def groups():
    any_speaker = next(iter(speakers()))
    return [g for g in any_speaker.all_groups if g.coordinator is not None]


def coordinator(room):
    """`room` is a room name or a speaker's IP address. Returns its group's coordinator."""
    if re.fullmatch(r"[\d.]+", room):
        return soco.SoCo(room).group.coordinator
    for _ in range(3):   # a big system does not always answer the first search in full
        for g in groups():
            names = [m.player_name for m in g.members if m.is_visible]
            if room.lower() in (n.lower() for n in names):
                return g.coordinator
    sys.exit(f'No room called "{room}".')


def cmd_rooms(_):
    for g in sorted(groups(), key=lambda g: g.coordinator.player_name):
        names = sorted(m.player_name for m in g.members if m.is_visible)
        if not names:
            continue
        c = g.coordinator
        state = c.get_current_transport_info()["current_transport_state"]
        print(f"{c.ip_address:<16}{c.player_name:<24}{state:<18}{', '.join(names)}")


def browse(c, object_id, count):
    return c.contentDirectory.Browse([
        ("ObjectID", object_id), ("BrowseFlag", "BrowseDirectChildren"), ("Filter", "*"),
        ("StartingIndex", 0), ("RequestedCount", count), ("SortCriteria", ""),
    ])


def cmd_capture(args):
    c = coordinator(args.room)
    out = pathlib.Path(args.out)
    out.mkdir(parents=True, exist_ok=True)
    tag = args.tag
    got = {
        "GetMediaInfo": c.avTransport.GetMediaInfo([("InstanceID", 0)]),
        "GetPositionInfo": c.avTransport.GetPositionInfo([("InstanceID", 0)]),
        "Browse_Q0": browse(c, "Q:0", 5),
        "Browse_FV2": browse(c, "FV:2", 200),
    }
    services = c.musicServices.ListAvailableServices()
    listing = services["AvailableServiceDescriptorList"]
    got["ListAvailableServices_YouTube"] = re.findall(r"<Service [^>]*Name=\"YouTube[^\"]*\".*?</Service>", listing, re.S)
    got["AvailableServiceTypeList"] = services.get("AvailableServiceTypeList", "")
    path = out / f"capture-{tag}.json"
    path.write_text(json.dumps(got, indent=2, ensure_ascii=False), encoding="utf-8")
    print(f"coordinator {c.player_name} {c.ip_address} {c.uid}")
    print(f"wrote {path}")


def cmd_state(args):
    c = coordinator(args.room)
    info = c.get_current_transport_info()
    track = c.get_current_track_info()
    print(json.dumps({
        "state": info["current_transport_state"], "status": info["current_transport_status"],
        "queue_size": c.queue_size, "position": track.get("position"), "duration": track.get("duration"),
        "playlist_position": track.get("playlist_position"),
        "title": track.get("title"), "artist": track.get("artist"), "album": track.get("album"),
        "uri": track.get("uri"),
    }, indent=2, ensure_ascii=False))


def mask(text):
    """Hide the account number a speaker puts in its URIs."""
    return re.sub(r"sn(=|%3d)\d+", r"sn\1N", text or "")


def try_enqueue(c, uri, meta, play, keep):
    """Append to the queue, optionally play the first new track for 12 s, then put things back.

    Returns True when the speaker took the item. Refuses to touch a room that is playing.
    """
    before = c.get_current_transport_info()["current_transport_state"]
    if before in ("PLAYING", "TRANSITIONING"):
        print("Room is playing: not touching it.")
        return False
    was_on_queue = c.avTransport.GetMediaInfo([("InstanceID", 0)])["CurrentURI"].startswith("x-rincon-queue:")
    old = c.get_current_track_info() if was_on_queue else {}
    old_track, old_position = old.get("playlist_position"), old.get("position")
    try:
        reply = c.avTransport.AddURIToQueue([
            ("InstanceID", 0), ("EnqueuedURI", uri), ("EnqueuedURIMetaData", meta),
            ("DesiredFirstTrackNumberEnqueued", 0), ("EnqueueAsNext", 0),
        ])
    except soco.exceptions.SoCoUPnPException as e:
        print(f"AddURIToQueue refused: UPnP error {e.error_code}")
        return False
    print("AddURIToQueue:", json.dumps(reply))
    first, added = int(reply["FirstTrackNumberEnqueued"]), int(reply["NumTracksAdded"])
    new_items = c.contentDirectory.Browse([
        ("ObjectID", "Q:0"), ("BrowseFlag", "BrowseDirectChildren"), ("Filter", "*"),
        ("StartingIndex", first - 1), ("RequestedCount", 3), ("SortCriteria", ""),
    ])["Result"]
    for item in re.findall(r"<item.*?</item>", new_items, re.S):
        print("  queued:", mask(item))
    if play:
        try:
            c.play_from_queue(first - 1)
        except soco.exceptions.SoCoUPnPException as e:
            print(f"Play refused: UPnP error {e.error_code}")
        for _ in range(6):
            time.sleep(2)
            info = c.get_current_transport_info()
            track = c.get_current_track_info()
            print(" ", info["current_transport_state"], info["current_transport_status"], track.get("position"),
                  "|", track.get("title"), "|", track.get("artist"), "|", mask(track.get("uri")))
        c.stop()
    if not keep:
        c.avTransport.RemoveTrackRangeFromQueue([
            ("InstanceID", 0), ("UpdateID", 0), ("StartingIndex", first), ("NumberOfTracks", added),
        ])
        # Only a played test moved the room off its track: put the track and the place in it back.
        if play and old_track and old_track != "NOT_IMPLEMENTED" and c.queue_size:
            c.avTransport.Seek([("InstanceID", 0), ("Unit", "TRACK_NR"), ("Target", old_track)])
            if old_position and re.fullmatch(r"\d+:\d\d:\d\d", old_position) and old_position != "0:00:00":
                c.avTransport.Seek([("InstanceID", 0), ("Unit", "REL_TIME"), ("Target", old_position)])
        print(f"removed the {added} added tracks; queue is back to {c.queue_size}")
    return True


def cmd_source(args):
    """Print the container the room's queue was last loaded from, as the speaker reports it in events.

    GetMediaInfo only says "the queue". The album or playlist a controller enqueued is in the
    AVTransport event, as EnqueuedTransportURI and EnqueuedTransportURIMetaData. Reads only.
    """
    c = coordinator(args.room)
    sub = c.avTransport.subscribe(auto_renew=False)
    try:
        event = sub.events.get(timeout=10)
    finally:
        sub.unsubscribe()
        soco.events.event_listener.stop()
    v = event.variables
    for name in ("transport_state", "current_play_mode", "number_of_tracks", "current_track",
                 "av_transport_uri", "enqueued_transport_uri"):
        print(f"{name}: {mask(str(v.get(name)))}")
    meta = v.get("enqueued_transport_uri_meta_data")
    if hasattr(meta, "to_dict"):
        print("enqueued_transport_uri_meta_data:", mask(json.dumps(meta.to_dict(), ensure_ascii=False, default=str)))
    else:
        print("enqueued_transport_uri_meta_data:", mask(str(meta)))


SOCO_TEMPLATE = (   # the metadata SoCo's ShareLinkPlugin and sharelink.cpp send
    '<DIDL-Lite xmlns:dc="http://purl.org/dc/elements/1.1/" xmlns:upnp="urn:schemas-upnp-org:metadata-1-0/upnp/" '
    'xmlns:r="urn:schemas-rinconnetworks-com:metadata-1-0/" xmlns="urn:schemas-upnp-org:metadata-1-0/DIDL-Lite/">'
    '<item id="{item_id}" parentID="-1" restricted="true"><dc:title></dc:title><upnp:class>{cls}</upnp:class>'
    '<desc id="cdudn" nameSpace="urn:schemas-rinconnetworks-com:metadata-1-0/">SA_RINCON{sn}_X_#Svc{sn}-0-Token</desc>'
    "</item></DIDL-Lite>"
)


def cmd_enqueue(args):
    c = coordinator(args.room)
    if args.item_id:
        meta = SOCO_TEMPLATE.format(item_id=args.item_id, cls=args.cls, sn=args.sn)
    else:
        meta = pathlib.Path(args.meta_file).read_text(encoding="utf-8").strip() if args.meta_file else ""
    sys.exit(0 if try_enqueue(c, args.uri, meta, args.play, args.keep) else 1)


def cmd_sweep(args):
    """Try many candidates without playing. One per line: <uri> <item id> <upnp class>."""
    c = coordinator(args.room)
    for line in pathlib.Path(args.file).read_text(encoding="utf-8").splitlines():
        if not line.strip() or line.startswith("#"):
            print(line)
            continue
        uri, item_id, cls = line.split()
        print(f"--- {mask(uri)}\n    id {item_id}  [{cls.rsplit('.', 1)[-1]}]")
        try_enqueue(c, uri, SOCO_TEMPLATE.format(item_id=item_id, cls=cls, sn=args.sn), False, False)


def cmd_favourite(args):
    """Enqueue a Sonos favourite exactly as stored: its res as the URI, its r:resMD as the metadata."""
    import html
    c = coordinator(args.room)
    for item in re.findall(r"<item.*?</item>", browse(c, "FV:2", 200)["Result"], re.S):
        title = html.unescape(re.search(r"<dc:title>(.*?)</dc:title>", item, re.S).group(1))
        if title != args.title:
            continue
        uri = html.unescape(re.search(r"<res[^>]*>(.*?)</res>", item, re.S).group(1))
        meta = html.unescape(re.search(r"<r:resMD>(.*?)</r:resMD>", item, re.S).group(1))
        print("uri: ", mask(uri))
        print("meta:", meta)
        sys.exit(0 if try_enqueue(c, uri, meta, args.play, args.keep) else 1)
    sys.exit(f'No favourite called "{args.title}".')


def main():
    p = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    sub = p.add_subparsers(dest="cmd", required=True)
    sub.add_parser("rooms").set_defaults(fn=cmd_rooms)
    s = sub.add_parser("capture")
    s.add_argument("room"); s.add_argument("--out", required=True); s.add_argument("--tag", default="1")
    s.set_defaults(fn=cmd_capture)
    s = sub.add_parser("state")
    s.add_argument("room")
    s.set_defaults(fn=cmd_state)
    s = sub.add_parser("source")
    s.add_argument("room")
    s.set_defaults(fn=cmd_source)
    s = sub.add_parser("enqueue")
    s.add_argument("room"); s.add_argument("--uri", required=True); s.add_argument("--meta-file")
    s.add_argument("--item-id", help="build the metadata the way sharelink.cpp does, with this item id")
    s.add_argument("--cls", default="object.container.playlistContainer")
    s.add_argument("--sn", type=int, default=72711, help="service id * 256 + 7; 72711 is YouTube Music")
    s.add_argument("--play", action="store_true", help="play the first track added and watch it for 12 s")
    s.add_argument("--keep", action="store_true", help="leave the added tracks in the queue")
    s.set_defaults(fn=cmd_enqueue)
    s = sub.add_parser("sweep")
    s.add_argument("room"); s.add_argument("--file", required=True)
    s.add_argument("--sn", type=int, default=72711)
    s.set_defaults(fn=cmd_sweep)
    s = sub.add_parser("favourite")
    s.add_argument("room"); s.add_argument("--title", required=True)
    s.add_argument("--play", action="store_true"); s.add_argument("--keep", action="store_true")
    s.set_defaults(fn=cmd_favourite)
    args = p.parse_args()
    args.fn(args)


if __name__ == "__main__":
    main()
