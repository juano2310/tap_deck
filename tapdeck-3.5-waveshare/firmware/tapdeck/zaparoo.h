// Talks to Zaparoo Core on a MiSTer on the local network: starts and stops games, hears what runs.
// One WebSocket stays open, as Zaparoo takes plain HTTP requests only from addresses in its settings.
// The device is not paired, which Zaparoo allows on a MiSTer. Only the game task calls these.
#pragma once
#include <stddef.h>
#include <stdint.h>
#include <string>

#include "zapmsg.h"

namespace zaparoo {

// Takes up to a few seconds when nobody is there. 101 when connected, -1 when nobody answered, or the
// HTTP status Zaparoo refused it with.
int connect(const std::string& host, uint16_t port);
bool connected();                                        // also notices when the MiSTer went silent
void close();
uint32_t heard();                                        // when the last sign of life came, in millis()

// These ask. The answer comes later as a message with the id "run", "stop", "active" or "cover".
bool run(const std::string& script);                     // the text of a card
bool stop();                                             // the MiSTer goes back to its menu
bool askActive();                                        // what runs? A message without a title: nothing
bool askCover(const std::string& mediaId, int size);

// The next message, if one came in. False: none. When it is a cover, `picture` is true and the
// picture itself is still to be read with readPicture(); finishPicture() then skips what is left.
bool next(zapmsg::Message& m, bool& picture);
size_t readPicture(void*, uint8_t* buf, size_t n);       // an art::ReadFn
void finishPicture();

}  // namespace zaparoo
