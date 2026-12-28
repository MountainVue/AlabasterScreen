#include "alabaster_screen/webcam.hpp"

#include <string_view>

namespace alabaster_screen {

std::optional<Webcam> parse_webcam(JsonArrayConst webcams) {
    for (JsonObjectConst entry : webcams) {
        if (!(entry["enabled"] | true)) continue;
        Webcam webcam;
        webcam.snapshot_url = entry["snapshot_url"] | "";
        if (webcam.snapshot_url.empty()) {
            constexpr std::string_view kStream = "action=stream";
            const std::string stream = entry["stream_url"] | "";
            const auto at = stream.find(kStream);
            if (at != std::string::npos) {
                webcam.snapshot_url = std::string(stream).replace(at, kStream.size(), "action=snapshot");
            }
        }
        webcam.orientation.flip_horizontal = entry["flip_horizontal"] | false;
        webcam.orientation.flip_vertical = entry["flip_vertical"] | false;
        const int degrees = entry["rotation"] | 0;
        if (degrees == 90 || degrees == 180 || degrees == 270) webcam.orientation.degrees = degrees;
        return webcam;
    }
    return std::nullopt;
}

} // namespace alabaster_screen
