#include "ndef.h"

#include <string.h>

namespace ndef {

static const char* const PREFIX[] = {
    "", "http://www.", "https://www.", "http://", "https://", "tel:", "mailto:", "ftp://anonymous:anonymous@",
    "ftp://ftp.", "ftps://", "sftp://", "smb://", "nfs://", "ftp://", "dav://", "news:", "telnet://", "imap:",
    "rtsp://", "urn:", "pop:", "sip:", "sips:", "tftp:", "btspp://", "btl2cap://", "btgoep://", "tcpobex://",
    "irdaobex://", "file://", "urn:epc:id:", "urn:epc:tag:", "urn:epc:pat:", "urn:epc:raw:", "urn:epc:", "urn:nfc:"};
static const int NPREFIX = sizeof(PREFIX) / sizeof(PREFIX[0]);

std::vector<uint8_t> buildUriTlv(const std::string& uri) {
  int code = 0;
  size_t best = 0;
  for (int i = 1; i < NPREFIX; i++) {
    size_t n = strlen(PREFIX[i]);
    if (n > best && uri.compare(0, n, PREFIX[i]) == 0) { best = n; code = i; }
  }
  std::string rest = uri.substr(best);
  size_t payload = 1 + rest.size();
  std::vector<uint8_t> msg;
  if (payload <= 255) {
    msg.push_back(0xD1);  // MB, ME, short record, well-known type
    msg.push_back(1);
    msg.push_back((uint8_t)payload);
  } else {
    msg.push_back(0xC1);  // MB, ME, long record
    msg.push_back(1);
    msg.push_back(0); msg.push_back(0);
    msg.push_back((uint8_t)(payload >> 8)); msg.push_back((uint8_t)payload);
  }
  msg.push_back('U');
  msg.push_back((uint8_t)code);
  msg.insert(msg.end(), rest.begin(), rest.end());

  std::vector<uint8_t> tlv;
  tlv.push_back(0x03);
  if (msg.size() < 0xFF) tlv.push_back((uint8_t)msg.size());
  else { tlv.push_back(0xFF); tlv.push_back((uint8_t)(msg.size() >> 8)); tlv.push_back((uint8_t)msg.size()); }
  tlv.insert(tlv.end(), msg.begin(), msg.end());
  tlv.push_back(0xFE);
  while (tlv.size() % 4) tlv.push_back(0x00);
  return tlv;
}

int findMessage(const uint8_t* mem, size_t n, size_t& offset, size_t& length) {
  size_t i = 0;
  while (i < n) {
    uint8_t t = mem[i];
    if (t == 0x00) { i++; continue; }      // padding
    if (t == 0xFE) return 0;               // terminator
    if (i + 1 >= n) return 0;
    size_t len = mem[i + 1], hdr = 2;
    if (len == 0xFF) {
      if (i + 3 >= n) return 0;
      len = ((size_t)mem[i + 2] << 8) | mem[i + 3];
      hdr = 4;
    }
    if (t == 0x03) { offset = i + hdr; length = len; return len ? 1 : 0; }
    i += hdr + len;                        // lock control, memory control, proprietary
  }
  return 0;
}

bool firstUri(const uint8_t* m, size_t len, std::string& uri) {
  size_t i = 0;
  while (i < len) {
    uint8_t hdr = m[i++];
    bool sr = hdr & 0x10, il = hdr & 0x08;
    uint8_t tnf = hdr & 0x07;
    if (i >= len) return false;
    size_t typeLen = m[i++];
    size_t payLen;
    if (sr) { if (i >= len) return false; payLen = m[i++]; }
    else {
      if (i + 4 > len) return false;
      payLen = ((size_t)m[i] << 24) | ((size_t)m[i + 1] << 16) | ((size_t)m[i + 2] << 8) | m[i + 3];
      i += 4;
    }
    size_t idLen = 0;
    if (il) { if (i >= len) return false; idLen = m[i++]; }
    if (i + typeLen + idLen + payLen > len) return false;
    const uint8_t* type = m + i;
    const uint8_t* pay = m + i + typeLen + idLen;
    if (tnf == 1 && typeLen == 1 && type[0] == 'U' && payLen >= 1) {
      uri = (pay[0] < NPREFIX) ? PREFIX[pay[0]] : "";
      uri.append((const char*)pay + 1, payLen - 1);
      return true;
    }
    if (tnf == 1 && typeLen == 1 && type[0] == 'T' && payLen >= 1) {
      size_t lang = pay[0] & 0x3F;
      if (1 + lang < payLen) {
        std::string t((const char*)pay + 1 + lang, payLen - 1 - lang);
        if (t.find("://") != std::string::npos || t.compare(0, 8, "spotify:") == 0) { uri = t; return true; }
      }
    }
    if (tnf == 3 && payLen > 0) {  // absolute URI record: the type field is the URI
      uri.assign((const char*)type, typeLen);
      return true;
    }
    i += typeLen + idLen + payLen;
    if (hdr & 0x40) break;  // message end
  }
  return false;
}

}  // namespace ndef
