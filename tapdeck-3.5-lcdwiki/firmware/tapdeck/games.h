// The games: starts what a card or the web API asks for, on the MiSTer named in the settings, and
// keeps app::state right about what runs there. A task of its own, so that a slow or missing MiSTer
// holds up neither the music nor the screen nor the card reader. It only runs when it is needed.
#pragma once

namespace games {

void begin();                 // starts the task; call it only when games are on in the settings
unsigned stackLeft();         // of the task's stack at worst, 0 when it does not run

}  // namespace games
