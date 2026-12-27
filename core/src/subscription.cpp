#include "alabaster_screen/subscription.hpp"

#include <initializer_list>

namespace alabaster_screen {

namespace {

void fields(JsonObject objects, const char* object, std::initializer_list<const char*> names) {
    JsonArray list = objects[object].to<JsonArray>();
    for (const char* name : names) {
        list.add(name);
    }
}

} // namespace

void write_subscription(JsonObject objects) {
    fields(objects, "print_stats", {"state", "filename", "print_duration", "filament_used", "info"});
    fields(objects, "virtual_sdcard", {"progress", "file_position", "is_active"});
    fields(objects, "display_status", {"progress", "message"});
    fields(objects, "extruder", {"temperature", "target"});
    fields(objects, "heater_bed", {"temperature", "target"});
    fields(objects, "webhooks", {"state", "state_message"});
}

} // namespace alabaster_screen
