#include "touch/screen.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>

namespace alabaster_screen::ui {

namespace {

constexpr int kFileRow = 84;

std::string folder_name(const std::string& path) { return path.substr(path.rfind('/') + 1); }

} // namespace

std::string Screen::filament_amount(const FileMetadata& metadata) {
    std::string text;
    if (metadata.filament_weight_total) {
        text = std::to_string(std::lround(*metadata.filament_weight_total)) + " g";
    } else if (metadata.filament_total) {
        text = std::to_string(std::lround(*metadata.filament_total / 1000)) + " m";
    }
    if (!text.empty() && !metadata.filament_type.empty()) text += " " + metadata.filament_type;
    return text;
}

void Screen::files() {
    const Folder none;
    const Folder& folder = view_.folder ? *view_.folder : none;
    const bool newest = view_.choices.file_order == FileOrder::Newest;

    const ButtonSpec order{t_(newest ? Text::NewestFirst : Text::ByName), {Action::ChangeFileOrder}, &icon_down_24};
    const ButtonSpec browse{t_(Text::Folders), {Action::ShowPage, static_cast<int>(Page::Folders)}, &icon_folder_24,
                            ButtonKind::Neutral, !folder.folders.empty() || !folder.path.empty()};
    const int order_width = natural_width(order), browse_width = natural_width(browse);
    const Rect order_at{body_.right() - order_width, body_.y, order_width, 44};
    const Rect browse_at{order_at.x - kGap - browse_width, body_.y, browse_width, 44};
    const std::string count =
        folder.loaded ? format(t_(Text::FileCount), {{"count", std::to_string(folder.files.size())}}) : "";
    const int count_width = kSmall.width(count);
    const ButtonSpec back{t_(Text::Back), {Action::Back}, &icon_back_24};
    const Rect back_at{body_.x, body_.y, natural_width(back), 44};
    button(back_at, back);
    const int title_x = back_at.right() + 16;
    const std::string title = folder.path.empty() ? t_(Text::PrintFiles) : folder_name(folder.path);
    const int title_width =
        p_.text(title_x, body_.y + 22, title, kTitle, at_most(browse_at.x - title_x - 2 * kGap - count_width));
    p_.text(title_x + title_width + kGap, body_.y + 22, count, kSmall, muted());
    button(browse_at, browse);
    button(order_at, order);

    const Rect area{body_.x, body_.y + 54, body_.w, body_.h - 54};
    if (!folder.loaded || folder.files.empty()) {
        card(area);
        return message(area, t_(folder.loaded ? Text::NoFiles : Text::LoadingFiles));
    }
    const std::vector<const GcodeFile*> sorted = sorted_files(folder, view_.choices.file_order);
    const std::size_t shown = std::min(sorted.size(), static_cast<std::size_t>(view_.choices.file_rows));
    const bool more = shown < sorted.size();
    rows(area, "files " + folder.path + (newest ? " newest" : " name"), shown + more, kFileRow,
         [&](std::size_t i) {
             return i < shown ? Command{Action::OpenFile, static_cast<int>(i)} : Command{Action::ShowMoreFiles};
         },
         [&](const Rect& r, std::size_t i) {
             if (i < shown) {
                 file_row(r, *sorted[i]);
             } else {
                 p_.text(r.x + r.w / 2, r.y + r.h / 2, t_(Text::ShowMore), kControl, {kWhite, LV_OPA_COVER, Align::Center});
             }
         });
}

void Screen::row_picture(const Rect& frame, const GcodeFile& file) {
    p_.box(frame, {kSurfaceCanvas, LV_OPA_COVER, std::nullopt, 0, 0, 4});
    if (const lv_image_dsc_t* picture = pictures_.row(file)) {
        p_.picture(frame.x + (frame.w - static_cast<int>(picture->header.w)) / 2,
                   frame.y + (frame.h - static_cast<int>(picture->header.h)) / 2, *picture);
    } else {
        // Invisible, so the picture can take its place without rebuilding the rows below it.
        p_.icon(frame.x + 20, frame.y + 20, icon_folder_24, kWhite, LV_OPA_TRANSP);
    }
}

void Screen::file_row(const Rect& r, const GcodeFile& file) {
    row_picture({r.x + kInset, r.y + 10, kRowPictureSize, kRowPictureSize}, file);
    const std::string when = view_.describe_time ? view_.describe_time(file.modified) : "";
    const int x = r.x + 91;
    const int room = r.right() - 51 - kSmall.width(when) - kGap - x;
    p_.text(x, r.y + 31, display_name(file.path), kTitle, at_most(room));
    p_.text(x, r.y + 53, file_facts(file.metadata), kSmall, muted(room));
    p_.text(r.right() - 51, r.y + 42, when, kSmall, {kWhite, kMutedText, Align::Right});
    p_.icon(r.right() - 39, r.y + 30, icon_forward_24, kWhite, kMutedText);
}

std::string Screen::file_facts(const FileMetadata& metadata) const {
    std::string facts = metadata.estimated_time ? format_duration(t_, *metadata.estimated_time) : "";
    if (const std::string amount = filament_amount(metadata); !amount.empty()) {
        facts += (facts.empty() ? "" : ", ") + amount;
    }
    return facts;
}

const GcodeFile* Screen::chosen_file() const {
    const GcodeFile* file = view_.folder ? find_file(*view_.folder, view_.choices.file) : nullptr;
    if (file != nullptr || !view_.recent_files) return file;
    return find_file(*view_.recent_files, view_.choices.file);
}

void Screen::file_details() {
    const GcodeFile* file = chosen_file();
    if (file == nullptr) return;
    const int actions_y = body_.bottom() - 60;
    const int height = actions_y - kGap - body_.y;
    const Rect left{body_.x, body_.y, 280 + extra_picture_width(height, 334), height};
    card(left);
    picture({left.x + kInset, left.y + kInset, left.w - 2 * kInset, left.h - 2 * kInset}, std::nullopt);

    const Rect right{left.right() + kGap, body_.y, body_.w - left.w - kGap, height};
    card(right);
    const int x = right.x + kInset;
    const int room = right.w - 2 * kInset;
    const std::string name = display_name(file->path);
    const int lines = std::min(3, Painter::count_lines(name, kHeading, room));
    p_.paragraph(x, right.y + 28, room, 30, lines, name, kHeading, {});

    const FileMetadata& data = file->metadata;
    int middle = right.y + 62 + (lines - 1) * 30;
    const auto fact = [&](Text label, const std::string& value) {
        if (value.empty()) return;
        const int width = p_.text(x + room, middle, value, kTitle, {kWhite, LV_OPA_COVER, Align::Right, room - 120});
        p_.text(x, middle, t_(label), kBody, muted(room - width - kGap));
        middle += 32;
    };
    fact(Text::PrintTime, data.estimated_time ? format_duration(t_, *data.estimated_time) : "");
    fact(Text::Filament, filament_amount(data));
    if (data.extruder_temperature) {
        fact(Text::Temperatures, degrees(*data.extruder_temperature) +
                                     (data.bed_temperature ? " / " + degrees(*data.bed_temperature) : ""));
    }
    if (data.layer_height) {
        char text[32];
        std::snprintf(text, sizeof text, "%g mm", *data.layer_height);
        fact(Text::LayerHeight, text);
    }
    if (s_.spool && s_.spool->remaining_grams && data.filament_weight_total) {
        const bool enough = *s_.spool->remaining_grams >= *data.filament_weight_total;
        p_.icon(x, right.bottom() - 39, enough ? icon_check_24 : icon_warning_24, enough ? kGreen : kCautionText);
        p_.text(x + 34, right.bottom() - 27,
                format(t_(enough ? Text::SpoolEnough : Text::SpoolShort),
                       {{"grams", std::to_string(std::lround(*s_.spool->remaining_grams))}, {"name", s_.spool->name}}),
                kSmall, at_most(room - 34));
    }

    const bool busy = has_active_job(s_);
    const std::vector<Rect> actions = buttons(body_.x, actions_y, body_.w, 60, {1, 1, 2});
    button(actions[0], {t_(Text::Back), {Action::Back}, &icon_back_24});
    button(actions[1], {t_(Text::DeleteFile), {Action::DeleteFile}, &icon_trash_24, ButtonKind::Neutral,
                        live_ && !(busy && s_.filename == file->path)});
    button(actions[2], {t_(Text::StartPrint), {Action::PrintFile}, &icon_play_24, ButtonKind::Primary,
                        live_ && !busy && !moving()});
}

void Screen::folders() {
    const Rect area = subpage(t_(Text::Folders));
    const Folder none;
    const Folder& folder = view_.folder ? *view_.folder : none;
    const std::size_t up = folder.path.empty() ? 0 : 1;
    rows(area, "folders " + folder.path, folder.folders.size() + up, 60,
         [&](std::size_t i) { return Command{Action::OpenFolder, static_cast<int>(i) - static_cast<int>(up)}; },
         [&](const Rect& r, std::size_t i) {
             const int middle = r.y + r.h / 2;
             const bool above = i < up;
             const std::string parent_name = folder_name(parent_folder(folder.path));
             const std::string name = !above                ? folder.folders[i - up]
                                      : parent_name.empty() ? t_(Text::PrintFiles)
                                                            : parent_name;
             p_.icon(r.x + kInset, middle - 12, above ? icon_up_24 : icon_folder_24, kWhite, kMutedText);
             p_.text(r.x + 51, middle, name, kTitle, at_most(r.w - 51 - 60));
             if (!above) p_.icon(r.right() - 39, middle - 12, icon_forward_24, kWhite, kMutedText);
         });
}

} // namespace alabaster_screen::ui
