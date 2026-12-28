#pragma once

#include "controller.hpp"

namespace alabaster_screen::app {

/** Without NetworkManager it can only tell the address. */
NetworkAccess computer_network();

} // namespace alabaster_screen::app
