#pragma once

#include <ArduinoJson.h>

#include <string>
#include <vector>

namespace alabaster_screen {

/**
 * The fields every screen reads. Field-scoped rather than whole objects:
 * measured against a real printer, whole-object subscription costs about four
 * times the notification traffic, almost all of it a Kalico extruder's
 * `control_stats` block re-sent on every temperature tick. It is Alabaster's
 * Farm selection (`src/farm/snapshot.ts`) without homing, plus the file
 * position and filament the remaining-time estimate needs.
 *
 * `sensors` are the printer's own temperature objects, from
 * `printer.objects.list`; their names depend on its configuration.
 */
void write_subscription(JsonObject objects, const std::vector<std::string>& sensors);

} // namespace alabaster_screen
