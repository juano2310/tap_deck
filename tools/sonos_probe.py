"""Probe a Sonos system to learn how a music service's items are addressed.

Written for the YouTube Music research in docs/youtube-music.md. Needs `pip install soco`.

  python tools/sonos_probe.py rooms
  python tools/sonos_probe.py capture "<room>" --out <folder>     reads only, changes nothing
  python tools/sonos_probe.py enqueue "<room>" --uri <uri> --meta-file <didl.xml> [--play]
  python tools/sonos_probe.py state "<room>"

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


def cmd_enqueue(args):
    c = coordinator(args.room)
    meta = pathlib.Path(args.meta_file).read_text(encoding="utf-8").strip() if args.meta_file else ""
    if args.clear:
        c.clear_queue()
    try:
        reply = c.avTransport.AddURIToQueue([
            ("InstanceID", 0), ("EnqueuedURI", args.uri), ("EnqueuedURIMetaData", meta),
            ("DesiredFirstTrackNumberEnqueued", 0), ("EnqueueAsNext", 0),
        ])
    except soco.exceptions.SoCoUPnPException as e:
        print(f"AddURIToQueue refused: UPnP error {e.error_code}")
        sys.exit(1)
    print("AddURIToQueue:", json.dumps(reply))
    if not args.play:
        return
    first = int(reply["FirstTrackNumberEnqueued"])
    c.play_from_queue(first - 1)
    for _ in range(6):
        time.sleep(2)
        info = c.get_current_transport_info()
        track = c.get_current_track_info()
        print(info["current_transport_state"], track.get("position"), "|", track.get("title"), "|", track.get("artist"))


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
    s = sub.add_parser("enqueue")
    s.add_argument("room"); s.add_argument("--uri", required=True); s.add_argument("--meta-file")
    s.add_argument("--clear", action="store_true", help="empty the queue first")
    s.add_argument("--play", action="store_true", help="play the first track added and watch it for 12 s")
    s.set_defaults(fn=cmd_enqueue)
    args = p.parse_args()
    args.fn(args)


if __name__ == "__main__":
    main()
