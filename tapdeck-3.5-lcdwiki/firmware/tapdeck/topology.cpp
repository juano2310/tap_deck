#include "topology.h"

#include <algorithm>

#include "text.h"

namespace sonos {

// The zone state is XML escaped inside the SOAP reply. Entities are decoded on the fly, then
// complete <...> tags are picked out of the stream.
void TopologyParser::feed(const char* data, size_t n) {
  for (size_t i = 0; i < n; i++) {
    char c = data[i];
    if (inEntity_) {
      entity_ += c;
      if (c == ';' || entity_.size() > 8) {
        inEntity_ = false;
        std::string d = (c == ';') ? text::xmlUnescape(entity_) : entity_;
        for (char e : d) onChar(e);
      }
    } else if (c == '&') {
      inEntity_ = true;
      entity_ = "&";
    } else {
      onChar(c);
    }
  }
}

void TopologyParser::onChar(char c) {
  if (c == '<') { inTag_ = true; overflow_ = false; tag_.clear(); return; }
  if (!inTag_) return;
  if (c == '>') { inTag_ = false; if (!overflow_) onTag(); return; }
  if (overflow_) return;
  if (c == '\n' || c == '\r' || c == '\t') c = ' ';
  if (tag_.size() < MAX_TAG) tag_ += c; else overflow_ = true;
  // Only the group and member tags are of use. Any other is dropped as soon as its name shows.
  if (tag_.size() == 9 && tag_ != "ZoneGroup") overflow_ = true;
}

void TopologyParser::onTag() {
  std::string v;
  if (tag_.compare(0, 10, "ZoneGroup ") == 0) {
    coordinator_.clear();
    if (text::xmlAttr(tag_, "Coordinator", v)) coordinator_ = v;
  } else if (tag_.compare(0, 16, "ZoneGroupMember ") == 0) {
    Member m;
    m.visible = true;
    if (text::xmlAttr(tag_, "UUID", v)) m.room.uuid = v;
    if (text::xmlAttr(tag_, "ZoneName", v)) m.room.name = text::xmlUnescape(v);
    if (text::xmlAttr(tag_, "Location", v)) m.room.ip = text::urlHost(v);
    if (text::xmlAttr(tag_, "Invisible", v) && v == "1") m.visible = false;
    m.room.coordinatorUuid = coordinator_;
    if (!m.room.uuid.empty()) members_.push_back(m);
  }
}

std::vector<Room> TopologyParser::finish() {
  std::vector<Room> rooms;
  for (Member& m : members_) {
    for (const Member& o : members_)
      if (o.room.uuid == m.room.coordinatorUuid) m.room.coordinatorIp = o.room.ip;
    if (m.room.coordinatorIp.empty()) { m.room.coordinatorIp = m.room.ip; m.room.coordinatorUuid = m.room.uuid; }
    if (m.visible) rooms.push_back(m.room);
  }
  std::sort(rooms.begin(), rooms.end(), [](const Room& a, const Room& b) { return a.name < b.name; });
  return rooms;
}

}  // namespace sonos
