#pragma once

#include "alabaster_screen/printer_state.hpp"

#include <ArduinoJson.h>

#include <string>
#include <vector>

namespace alabaster_screen {

/**
 * The fields every screen reads. Field-scoped rather than whole objects:
 * measured against a real printer, whole-object subscription costs about four
 * times the notification traffic, almost all of it a Kalico extruder's
 * `control_stats` block re-sent on every temperature tick.
 *
 * `state` names the printer's own sensors, outputs and mesh, as
 * `apply_objects` found them; they depend on its configuration.
 */
void write_subscription(JsonObject objects, const PrinterState& state, const std::vector<std::string>& sensors);

} // namespace alabaster_screen
