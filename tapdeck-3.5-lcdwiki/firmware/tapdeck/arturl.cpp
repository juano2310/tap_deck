#include "arturl.h"

#include <ctype.h>

#include "text.h"

namespace arturl {

namespace {

bool endsWith(const std::string& s, const char* tail) {
  std::string t = tail;
  return s.size() >= t.size() && s.compare(s.size() - t.size(), t.size(), t) == 0;
}

// "600x600bb.jpg" -> 7, where what follows the two numbers starts. 0 when the name does not
// begin with a size.
size_t sizeEnd(const std::string& file) {
  size_t i = 0;
  while (i < file.size() && isdigit((unsigned char)file[i])) i++;
  if (i == 0 || i >= file.size() || file[i] != 'x') return 0;
  size_t j = i + 1;
  while (j < file.size() && isdigit((unsigned char)file[j])) j++;
  return j == i + 1 ? 0 : j;
}

}  // namespace

bool isWeb(const std::string& where) {
  return where.compare(0, 7, "http://") == 0 || where.compare(0, 8, "https://") == 0;
}

std::string sized(const std::string& url, int size, int attempt) {
  text::Url u;
  if (attempt < 0 || !text::splitUrl(url, u)) return std::string();
  size_t query = u.path.find('?');
  size_t slash = u.path.rfind('/', query);                 // the last one before any "?"
  std::string dir = u.path.substr(0, slash + 1);
  std::string file = u.path.substr(slash + 1, query == std::string::npos ? std::string::npos : query - slash - 1);
  std::string start = std::string(u.secure ? "https://" : "http://") + u.host;
  if (u.port != (u.secure ? 443 : 80)) start += ":" + std::to_string(u.port);
  std::string n = std::to_string(size);

  // Amazon Music: /images/I/<name>.<how>.jpg. Its server sends larger files as progressive
  // JPEGs, which cannot be drawn. Asked for a lower quality it sends a plain one. The server the
  // speaker names refuses a request without https (403), and the board without extra memory has
  // no room for https beside Bluetooth. An older name of the same server sends the same file
  // without it, so that one is asked first.
  size_t dot = file.find('.');
  if ((endsWith(u.host, "media-amazon.com") || endsWith(u.host, "images-amazon.com")) && endsWith(dir, "/images/I/") &&
      dot != std::string::npos && dot > 0) {
    std::string plain = "http://ecx.images-amazon.com" + dir + file.substr(0, dot);
    if (attempt == 0) return plain + "._SL" + n + "_QL65_.jpg";
    if (attempt == 1) return plain + "._SL" + n + "_QL40_.jpg";
    if (attempt == 2) return plain + "._SL" + std::to_string(size * 2 / 3) + "_QL40_.jpg";
    if (attempt == 3) return start + dir + file.substr(0, dot) + "._SL" + n + "_QL65_.jpg";
    return attempt == 4 ? url : std::string();
  }

  size_t rest = sizeEnd(file);
  // Apple Music: .../<width>x<height>bb.jpg. The same server answers without https under a name
  // without "-ssl", which spares the device a secure connection.
  if (endsWith(u.host, ".mzstatic.com") && rest) {
    std::string plain = u.host;
    size_t ssl = plain.find("-ssl.");
    if (ssl != std::string::npos) plain.erase(ssl, 4);
    if (attempt == 0) return "http://" + plain + dir + n + "x" + n + "bb.jpg";
    if (attempt == 1) return "https://" + u.host + dir + n + "x" + n + "bb.jpg";
    return attempt == 2 ? url : std::string();
  }
  // Deezer: .../<width>x<height>-000000-80-0-0.jpg
  if (endsWith(u.host, ".dzcdn.net") && rest) {
    if (attempt == 0) return start + dir + n + "x" + n + file.substr(rest);
    return attempt == 1 ? url : std::string();
  }
  // Tidal: .../<width>x<height>.jpg, in a few sizes only
  if (endsWith(u.host, "resources.tidal.com") && rest) {
    if (attempt == 0) return start + dir + (size <= 320 ? "320x320" : "640x640") + file.substr(rest);
    return attempt == 1 ? url : std::string();
  }
  return attempt == 0 ? url : std::string();
}

}  // namespace arturl
