#include "sharelink.h"

#include <ctype.h>
#include <stdio.h>
#include <string.h>

namespace sharelink {

struct Magic { const char* kind; const char* prefix; const char* key; const char* cls; };
static const Magic MAGIC[] = {
    {"album", "x-rincon-cpcontainer:1004206c", "00040000", "object.container.album.musicAlbum"},
    {"episode", "", "00032020", "object.item.audioItem.musicTrack"},
    {"track", "", "00032020", "object.item.audioItem.musicTrack"},
    {"show", "x-rincon-cpcontainer:1006206c", "1006206c", "object.container.playlistContainer"},
    {"song", "", "10032020", "object.item.audioItem.musicTrack"},
    {"playlist", "x-rincon-cpcontainer:1006206c", "1006206c", "object.container.playlistContainer"},
};

static const Magic* magicFor(const std::string& kind) {
  for (const Magic& m : MAGIC)
    if (kind == m.kind) return &m;
  return nullptr;
}

static bool isWord(char c) { return isalnum((unsigned char)c) || c == '_'; }

static std::string replaceAll(std::string s, const char* from, const char* to) {
  size_t p = 0, n = strlen(from), m = strlen(to);
  while ((p = s.find(from, p)) != std::string::npos) { s.replace(p, n, to); p += m; }
  return s;
}

// Last "<sep>kind<sep>id" after `from`, where sep is ':' or '/'. `idChars` adds to [A-Za-z0-9_].
static bool findKind(const std::string& s, size_t from, const char* const* kinds, int nk, const char* idChars,
                     std::string& kind, std::string& id) {
  bool found = false;
  for (int k = 0; k < nk; k++) {
    size_t n = strlen(kinds[k]);
    size_t p = from;
    while ((p = s.find(kinds[k], p)) != std::string::npos) {
      size_t e = p + n;
      bool sepBefore = p > 0 && (s[p - 1] == ':' || s[p - 1] == '/');
      bool sepAfter = e < s.size() && (s[e] == ':' || s[e] == '/');
      if (sepBefore && sepAfter) {
        size_t i = e + 1;
        while (i < s.size() && (isWord(s[i]) || (idChars && strchr(idChars, s[i])))) i++;
        if (i > e + 1) { kind = kinds[k]; id = s.substr(e + 1, i - e - 1); found = true; }
      }
      p = e;
    }
    if (found) return true;
  }
  return false;
}

static bool allDigits(const std::string& s) {
  if (s.empty()) return false;
  for (char c : s) if (!isdigit((unsigned char)c)) return false;
  return true;
}

static bool parseApple(const std::string& link, Item& out) {
  size_t h = link.find("music.apple.com/");
  if (h == std::string::npos) return false;
  size_t q = link.find_first_of("?#", h);
  std::string path = link.substr(h + 16, q == std::string::npos ? std::string::npos : q - h - 16);
  std::string query = (q != std::string::npos && link[q] == '?') ? link.substr(q + 1) : "";
  size_t hash = query.find('#');
  if (hash != std::string::npos) query.erase(hash);
  // path segments
  std::string segs[8]; int n = 0;
  size_t p = 0;
  while (p <= path.size() && n < 8) {
    size_t e = path.find('/', p);
    if (e == std::string::npos) e = path.size();
    if (e > p) segs[n++] = path.substr(p, e - p);
    p = e + 1;
  }
  for (int i = 0; i < n; i++) {
    if (i + 1 >= n) break;
    const std::string& last = segs[n - 1];
    if (segs[i] == "album" && allDigits(last)) {
      // ?i=<song id> points at one song of the album
      size_t ip = 0;
      while ((ip = query.find("i=", ip)) != std::string::npos) {
        if (ip == 0 || query[ip - 1] == '&') {
          size_t e = ip + 2;
          while (e < query.size() && isdigit((unsigned char)query[e])) e++;
          if (e > ip + 2) { out.kind = "song"; out.id = query.substr(ip + 2, e - ip - 2); return true; }
        }
        ip += 2;
      }
      out.kind = "album"; out.id = last; return true;
    }
    if (segs[i] == "song" && allDigits(last)) { out.kind = "song"; out.id = last; return true; }
    if (segs[i] == "playlist" && last.compare(0, 3, "pl.") == 0) { out.kind = "playlist"; out.id = last; return true; }
  }
  return false;
}

bool parse(const std::string& link, Item& out) {
  out = Item();
  std::string kind, id;
  size_t p;
  if (parseApple(link, out)) {
    out.service = APPLE_MUSIC;
    out.encoded = out.kind + "%3a" + out.id;
    return true;
  }
  if ((p = link.find("spotify")) != std::string::npos) {
    static const char* const kinds[] = {"album", "episode", "playlist", "show", "track"};
    if (findKind(link, p, kinds, 5, nullptr, kind, id)) {
      out.service = SPOTIFY; out.kind = kind; out.id = id;
      out.encoded = "spotify%3a" + kind + "%3a" + id;
      return true;
    }
  }
  if ((p = link.find("tidal")) != std::string::npos) {
    static const char* const kinds[] = {"album", "track", "playlist"};
    if (findKind(link, p, kinds, 3, "-", kind, id)) {
      out.service = TIDAL; out.kind = kind; out.id = id;
      out.encoded = kind + "%2f" + id;
      return true;
    }
  }
  if ((p = link.find("deezer")) != std::string::npos) {
    static const char* const kinds[] = {"album", "track", "playlist"};
    if (findKind(link, p, kinds, 3, "-", kind, id)) {
      out.service = DEEZER; out.kind = kind; out.id = id;
      out.encoded = kind + "-" + id;
      return true;
    }
  }
  return false;
}

const char* serviceName(Service s) {
  switch (s) {
    case SPOTIFY: return "Spotify";
    case APPLE_MUSIC: return "Apple Music";
    case TIDAL: return "Tidal";
    case DEEZER: return "Deezer";
    default: return "";
  }
}

int serviceNumbers(Service s, int out[2]) {
  switch (s) {
    case SPOTIFY: out[0] = 3079; out[1] = 2311; return 2;   // US accounts first, then the rest of the world
    case APPLE_MUSIC: out[0] = 52231; return 1;
    case TIDAL: out[0] = 44551; return 1;
    case DEEZER: out[0] = 519; return 1;
    default: return 0;
  }
}

std::string enqueueUri(const Item& it) {
  const Magic* m = magicFor(it.kind);
  return m ? std::string(m->prefix) + it.encoded : std::string();
}

bool isAt(const Item& it, const std::string& uri) {
  if (it.encoded.empty()) return false;
  auto low = [](std::string s) { for (char& c : s) c = (char)tolower((unsigned char)c); return s; };
  const std::string all = low(uri), what = low(it.encoded);
  size_t at = all.find(what);
  return at != std::string::npos && !isalnum((unsigned char)all.c_str()[at + what.size()]);      // no longer number that begins the same
}

std::string metadata(const Item& it, int sn) {
  const Magic* m = magicFor(it.kind);
  if (!m) return std::string();
  char num[12];
  snprintf(num, sizeof(num), "%d", sn);
  std::string s =
      "<DIDL-Lite xmlns:dc=\"http://purl.org/dc/elements/1.1/\" xmlns:upnp=\"urn:schemas-upnp-org:metadata-1-0/upnp/\" "
      "xmlns:r=\"urn:schemas-rinconnetworks-com:metadata-1-0/\" xmlns=\"urn:schemas-upnp-org:metadata-1-0/DIDL-Lite/\">"
      "<item id=\"{id}\" parentID=\"-1\" restricted=\"true\"><dc:title></dc:title><upnp:class>{cls}</upnp:class>"
      "<desc id=\"cdudn\" nameSpace=\"urn:schemas-rinconnetworks-com:metadata-1-0/\">SA_RINCON{sn}_X_#Svc{sn}-0-Token</desc>"
      "</item></DIDL-Lite>";
  s = replaceAll(s, "{id}", (std::string(m->key) + it.encoded).c_str());
  s = replaceAll(s, "{cls}", m->cls);
  s = replaceAll(s, "{sn}", num);
  return s;
}

}  // namespace sharelink
