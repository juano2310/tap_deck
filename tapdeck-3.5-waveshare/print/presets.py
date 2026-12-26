"""Resolve Bambu Studio system presets the way Bambu Studio does when it starts:
the parent's resolved values, then what each included template changes, then the preset's own."""
import json, os

META = ("type", "name", "from", "inherits", "include", "instantiation", "setting_id", "description")


class Presets:
    def __init__(self, profiles, defaults=None):
        self.root = profiles
        self.defaults = defaults or {}
        self.index = {}
        for kind in ("machine", "process", "filament"):
            for fn in os.listdir(os.path.join(profiles, kind)):
                if fn.endswith(".json"):
                    self.index.setdefault((kind, fn[:-5]), os.path.join(profiles, kind, fn))

    def raw(self, kind, name):
        path = self.index.get((kind, name))
        if path is None:
            for (k, n), p in self.index.items():          # a few files are not named after their preset
                if k == kind and json.load(open(p)).get("name") == name:
                    path = p
                    break
        if path is None:
            raise KeyError("no %s preset named %s" % (kind, name))
        return json.load(open(path))

    def resolve(self, kind, name, seen=()):
        assert name not in seen, "circular: %s" % name
        d = self.raw(kind, name)
        own = {k: v for k, v in d.items() if k not in META}
        if "gcode" in name and d.get("instantiation") != "true":
            return own                                     # G-code templates stand alone
        cfg = self.resolve(kind, d["inherits"], seen + (name,)) if d.get("inherits") else {}
        inc = d.get("include") or []
        for inc_name in ([inc] if isinstance(inc, str) else inc):
            for k, v in self.resolve(kind, inc_name, seen + (name,)).items():
                if k in self.defaults and self.defaults[k] == v:
                    continue                               # only what differs from the built-in default is applied
                cfg[k] = v
        cfg.update(own)
        return cfg

    def full(self, kind, name):
        """a complete preset file for Bambu Studio's command line"""
        d = self.raw(kind, name)
        out = {"type": d["type"], "name": d["name"], "from": "system", "setting_id": d.get("setting_id", "")}
        out.update(self.resolve(kind, name))
        if kind == "filament" and "filament_id" not in out:
            cur = d
            while cur.get("inherits") and "filament_id" not in cur:
                cur = self.raw(kind, cur["inherits"])
            if "filament_id" in cur:
                out["filament_id"] = cur["filament_id"]
        return out
