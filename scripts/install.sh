#!/bin/bash
# Installs AlabasterScreen on the printer's Linux host. Run it as the user
# that runs Klipper, not as root. Running it again is safe.
#
#   scripts/install.sh [--data ~/printer_data] [--replace-klipperscreen]
#   scripts/install.sh --uninstall [--data ~/printer_data]
set -eu

root="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
data="$HOME/printer_data"
replace_klipperscreen=no
uninstall=no
service=AlabasterScreen
unit="/etc/systemd/system/$service.service"
network_rule="/etc/polkit-1/rules.d/50-alabaster-screen.rules"
old_network_rule="/etc/polkit-1/localauthority/50-local.d/50-alabaster-screen.pkla"

step() { printf '\n\033[1m%s\033[0m\n' "$1"; }
fail() {
    printf '\n%s\n' "$1" >&2
    exit 1
}

while [ $# -gt 0 ]; do
    case "$1" in
    --data)
        [ $# -ge 2 ] || fail "--data needs a folder"
        data="${2%/}"
        shift
        ;;
    --replace-klipperscreen) replace_klipperscreen=yes ;;
    --uninstall) uninstall=yes ;;
    *) fail "Unknown option $1" ;;
    esac
    shift
done

moonraker_conf="$data/config/moonraker.conf"
allowed_services="$data/moonraker.asvc"
config="$data/config/.AlabasterScreen.conf"
visible_config="$data/config/AlabasterScreen.conf"

[ "$(id -u)" -ne 0 ] || fail "Run this as the user that runs Klipper, without sudo. It asks for sudo when needed."
[ -f "$moonraker_conf" ] || fail "No moonraker.conf in $data/config. Name the right folder with --data."
command -v systemctl >/dev/null || fail "This needs a system that runs systemd."

port="$(awk '/^\[/ {inside = /^\[server\]/} inside && /^port[ \t]*[:=]/ {gsub(/[^0-9]/, ""); print; exit}' "$moonraker_conf")"
port="${port:-7125}"

printer_is_busy() {
    python3 - "$port" <<'PY'
import json, sys, urllib.request
try:
    url = f"http://127.0.0.1:{sys.argv[1]}/printer/objects/query?print_stats=state"
    with urllib.request.urlopen(url, timeout=5) as response:
        state = json.load(response)["result"]["status"]["print_stats"]["state"]
except Exception:
    sys.exit(1)
sys.exit(0 if state in ("printing", "paused") else 1)
PY
}

restart_moonraker() {
    step "Restarting Moonraker"
    sudo systemctl restart moonraker || echo "Could not restart Moonraker. Restart it yourself to finish."
}

if printer_is_busy; then
    fail "A print is running. Run this again when it is done."
fi

if [ "$uninstall" = yes ]; then
    step "Removing the service"
    sudo systemctl disable --now "$service" 2>/dev/null || true
    sudo rm -f "$unit" "$network_rule" "$old_network_rule"
    sudo systemctl daemon-reload
    [ -f "$allowed_services" ] && sed -i "/^$service\$/d" "$allowed_services"
    if [ "$(python3 "$root/scripts/moonraker_conf.py" remove "$moonraker_conf")" = changed ]; then
        restart_moonraker
    fi
    echo
    echo "AlabasterScreen is removed. Its settings are still in $config, and its files in $root."
    if systemctl cat KlipperScreen >/dev/null 2>&1; then
        echo "To use KlipperScreen again: sudo systemctl enable --now KlipperScreen"
    fi
    exit 0
fi

branch="$(git -C "$root" symbolic-ref --short -q HEAD)" || fail "Check out a branch first; Moonraker cannot update a detached checkout."
origin="$(git -C "$root" remote get-url origin)"

if systemctl is-active --quiet KlipperScreen || systemctl is-enabled --quiet KlipperScreen 2>/dev/null; then
    if [ "$replace_klipperscreen" = no ]; then
        echo "KlipperScreen is using this screen, and only one of them can."
        echo "It stays installed, and you can switch back at any time."
        answer=n
        read -r -p "Turn KlipperScreen off and use AlabasterScreen instead? [y/N] " answer || true
        case "$answer" in
        y | Y | yes) replace_klipperscreen=yes ;;
        *) fail "Nothing was changed." ;;
        esac
    fi
fi
if systemctl is-active --quiet display-manager; then
    echo "Note: this host runs a desktop, which draws on the same screen. Turn it off with:"
    echo "  sudo systemctl set-default multi-user.target    and restart the host"
fi

step "Installing what the build needs"
mapfile -t packages < <(python3 -c 'import json, sys; print("\n".join(json.load(open(sys.argv[1]))["debian"]))' "$root/scripts/system-dependencies.json")
missing=()
for package in "${packages[@]}"; do
    dpkg-query -W -f='${Status}' "$package" 2>/dev/null | grep -q "ok installed" || missing+=("$package")
done
if [ ${#missing[@]} -gt 0 ]; then
    sudo apt-get update
    sudo apt-get install -y --no-install-recommends "${missing[@]}"
fi

step "Building. This takes a few minutes the first time"
"$root/scripts/launch.sh" --build-only </dev/null

if [ ! -e "$config" ] && [ -e "$visible_config" ]; then mv "$visible_config" "$config"; fi
if [ ! -f "$config" ]; then
    step "Writing $config"
    case "${LANG:-}" in
        nb* | nn* | no*) language=nb ;;
        zh_TW* | zh_HK* | zh_MO*) language=zh-Hant ;;
        zh*) language=zh-Hans ;;
        yue* | cs* | de* | es* | fr* | it* | hu* | nl* | pl* | sl* | sv* | tr* | bg* | ru* | uk* | he* | ar* | ja* | ko*)
            language=${LANG%%[_.@]*} ;;
        *) language=en ;;
    esac
    sed -e "s/^language:.*/language: $language/" "$root/config/AlabasterScreen.conf.example" >"$config"
    if [ "$port" != 7125 ]; then
        printf '\n[printer %s]\nmoonraker_port: %s\n' "$(hostname)" "$port" >>"$config"
    fi
fi

step "Installing the service"
sed -e "s|%USER%|$(id -un)|" -e "s|%ROOT%|$root|" -e "s|%CONFIG%|$config|" "$root/scripts/$service.service" |
    sudo tee "$unit" >/dev/null
sudo systemctl daemon-reload

if systemctl is-active --quiet NetworkManager; then
    step "Letting this user choose the Wi-Fi network"
    # polkit before 0.106 knows no rules.d.
    if sudo test -d /etc/polkit-1/rules.d; then
        sudo tee "$network_rule" >/dev/null <<EOF
polkit.addRule(function(action, subject) {
    if (subject.user == "$(id -un)" && [
        "org.freedesktop.NetworkManager.network-control",
        "org.freedesktop.NetworkManager.wifi.scan",
        "org.freedesktop.NetworkManager.settings.modify.system"
    ].indexOf(action.id) >= 0) {
        return polkit.Result.YES;
    }
});
EOF
    elif sudo test -d /etc/polkit-1/localauthority/50-local.d; then
        sudo tee "$old_network_rule" >/dev/null <<EOF
[AlabasterScreen]
Identity=unix-user:$(id -un)
Action=org.freedesktop.NetworkManager.network-control;org.freedesktop.NetworkManager.wifi.scan;org.freedesktop.NetworkManager.settings.modify.system
ResultAny=yes
ResultInactive=yes
ResultActive=yes
EOF
    fi
fi

step "Adding AlabasterScreen to Moonraker's updates"
if ! grep -qx "$service" "$allowed_services" 2>/dev/null; then
    if [ -s "$allowed_services" ] && [ -n "$(tail -c 1 "$allowed_services")" ]; then echo >>"$allowed_services"; fi
    echo "$service" >>"$allowed_services"
fi
python3 "$root/scripts/moonraker_conf.py" add "$moonraker_conf" "$root" "$origin" "$branch"

if [ "$replace_klipperscreen" = yes ]; then
    step "Turning KlipperScreen off"
    sudo systemctl disable --now KlipperScreen
fi

step "Starting AlabasterScreen"
sudo systemctl enable "$service"
sudo systemctl restart "$service"
restart_moonraker

sleep 3
if systemctl is-active --quiet "$service"; then
    echo
    echo "AlabasterScreen is running. Its settings are in $config."
else
    fail "AlabasterScreen did not start. See why with: journalctl -u $service -n 50"
fi
