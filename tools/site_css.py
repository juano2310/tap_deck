"""Joins the parts in site/src into site/site.css, and adds the shape of each picture from site/shots.json.

    python3 tools/site_css.py

site/src holds: site-head.css (fonts), fox-tokens.css and fox-bundle.css (copied from the Fox One design
system, not edited here), and site-layer.css (this site's own rules).
"""
import json, os

site = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "site")
parts = [open(os.path.join(site, "src", n)).read().rstrip("\n") for n in ("site-head.css", "fox-tokens.css", "fox-bundle.css", "site-layer.css")]
shots = json.load(open(os.path.join(site, "shots.json")))
parts.append("/* The shape of each device picture, so the page keeps its place before the picture arrives (from shots.json) */\n" +
             "\n".join('[data-shot="%s"] { --w: %d; --h: %d; }' % (name, s["ratio"][0], s["ratio"][1]) for name, s in shots.items()))
text = "\n".join(parts) + "\n"
open(os.path.join(site, "site.css"), "w", newline="\n").write(text)
print("site.css", len(text), "bytes")
