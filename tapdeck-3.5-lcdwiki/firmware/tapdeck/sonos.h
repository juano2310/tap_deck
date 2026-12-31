// Talks to Sonos speakers on the local network (UPnP/SOAP on port 1400). No cloud, no account.
#pragma once
#include <string>
#include <vector>

#include "sharelink.h"
#include "topology.h"
#include "track.h"

namespace sonos {

// Finds any speaker. Returns its IP in `ip`.
bool discover(std::string& ip);
// Rooms as the Sonos app shows them, each with the speaker that controls its group.
// False when the speaker did not give the whole list.
bool rooms(const std::string& ip, std::vector<Room>& out);

// The name of the group a speaker is in. It changes when the group does, and costs far less to ask
// than the list of rooms.
bool group(const std::string& ip, std::string& id);

// What the room plays, and what it does. One request while the music goes on, as a position that
// moves says that it plays; a second one when it stands still, or with `ask`.
// Returns 0 stopped, 1 playing, 2 paused, 3 changing; -1 when the speaker did not answer.
int status(const std::string& ip, Track& t, bool ask);

// The speaker says by itself when a track starts, stops or is followed by another one, as long as
// this device is subscribed. One room at a time; only the network task calls these.
// keepEvents() subscribes to the speaker at `ip`, or renews that when it is due; `me` is this
// device's address. It returns at once when there is nothing to do. False: no events come now.
bool keepEvents(const std::string& ip, const std::string& me);
void dropEvents();                        // they do not get through: subscribe anew next time
// Reads an event that came in, if there is one. Does not wait for it.
bool nextEvent(Event& e);
bool eventWaits();                        // one is there to be read

// The tracks in the speaker's queue from place `from` on (1 is the first), `count` at most. `total` is
// how many the queue has, -1 when it did not say. False when it did not answer; an empty list when
// there are none.
bool queue(const std::string& ip, int from, int count, std::vector<Track>& out, int& total);

// Goes to a place in the queue (1 is the first). Music that plays goes on there. While the speaker takes
// its time to answer, `meanwhile` is called every 20 ms; false from it gives up on the answer.
bool toSong(const std::string& ip, int place, bool (*meanwhile)());

// The name of a line-in, as given in the Sonos app, or of the radio station that plays. `ip` is the
// speaker the line-in is on, or the one that plays the station. `icon`: see nameTrack(). False when
// it did not answer.
bool sourceName(const std::string& ip, Source source, std::string& name, std::string& icon);

// Play, Pause, Next, Previous. What the speaker refuses to pause is stopped: a line-in and some
// stations do not have Pause among the actions it lists.
bool command(const std::string& ip, const char* action);

// Plays the queue in mixed order, or in its own. The song that plays goes on. `changed`: it was the other
// way before. False when the speaker did not do it, as with music that is not from the queue.
bool shuffle(const std::string& ip, bool on, bool& changed);

// Turns the volume of the whole group up or down by `change` (it runs from 0 to 100) and gives what
// it is then. `first`: the start of a new turn of the knob. The speaker then notes how loud each
// room is, and keeps those proportions while it goes on. False when it did not do it.
bool turnVolume(const std::string& ip, int change, bool first, int& volume);

// Sets the volume of the whole group, 0 to 100. `first`: as above.
bool setVolume(const std::string& ip, int volume, bool first);

// How loud the whole group is, 0 to 100. False when it did not answer.
bool groupVolume(const std::string& ip, int& volume);

// Replaces the room's queue with the linked album (or playlist, track) and starts it, in mixed order
// or from the first song on.
// `preferred` is the account number that worked last time for this service, 0 if none;
// on success it holds the one that worked.
enum PlayResult { PLAY_OK = 0, PLAY_REFUSED, PLAY_UNREACHABLE };
PlayResult play(const Room& room, const sharelink::Item& item, bool mixed, int& preferred);

}  // namespace sonos
