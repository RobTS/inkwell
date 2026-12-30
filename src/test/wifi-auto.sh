#!/bin/sh
# Runs wifi-auto with its device paths moved into a scratch directory and a
# clock that jumps 20 seconds a check, and checks when it turns Wi-Fi off.
set -eu
ROOT=$(CDPATH= cd -- "$(dirname -- "$0")/../.." && pwd)
W=$(mktemp -d)
trap 'rm -rf "$W"' EXIT HUP INT TERM
mkdir -p "$W/bin" "$W/us" "$W/net/wlan0"
sed -e "s|/proc/device-tree/compatible|$W/compatible|g" -e "s|/sys/class/net/wlan0|$W/net/wlan0|" \
    -e "s|/sys/class/power_supply/bd71827_ac/online|$W/usb|" -e "s|/mnt/us/linux|$W/us|" -e "s|/etc/own/pw4-release|$W/edition|" \
    -e "s|/run/|$W/|" -e "s|/proc/uptime|$W/uptime|" -e "s|/proc/net/tcp6|$W/tcp6|" -e "s|/proc/net/tcp |$W/tcp |" \
    "$ROOT/src/rootfs/usr/local/bin/wifi-auto" > "$W/wifi-auto"
printf 'fsl,imx6sll\0' > "$W/compatible"
cat > "$W/bin/sleep" <<EOF
#!/bin/sh
t=\$(cut -d. -f1 "$W/uptime"); t=\$((t + 20)); echo "\$t.00 1.0" > "$W/uptime"
[ "\$t" -lt "\$(cat "$W/end")" ] || kill "\$PPID"
EOF
printf '#!/bin/sh\necho "$(cut -d. -f1 %s/uptime) $1" >> %s/calls\ncase $1 in idle) rmdir %s/net/wlan0 ;; need) mkdir -p %s/net/wlan0 ;; esac\n' "$W" "$W" "$W" "$W" > "$W/bin/wlan"
printf '#!/bin/sh\n[ -f %s/app ]\n' "$W" > "$W/bin/pidof"
printf '#!/bin/sh\n[ -d %s/net/wlan0 ]\n' "$W" > "$W/bin/wait-online"
chmod +x "$W"/bin/*
PATH="$W/bin:$PATH"; export PATH
HEAD='  sl  local_address rem_address   st'
fail() { echo "wifi-auto: $1" >&2; cat "$W/calls" >&2 2>/dev/null; exit 1; }
# Watches 400 seconds from a fresh start and prints what it did to Wi-Fi.
watch() {
    mkdir -p "$W/net/wlan0"; rm -f "$W/calls"
    echo "1000.00 1.0" > "$W/uptime"; echo 1400 > "$W/end"
    sh "$W/wifi-auto" watch 2>/dev/null || :
    cat "$W/calls" 2>/dev/null || :
}
echo 0 > "$W/usb"; echo "$HEAD" > "$W/tcp"; echo "$HEAD" > "$W/tcp6"
[ -z "$(watch)" ] || fail "power saving is on by default"
touch "$W/us/power-save"
[ -z "$(watch)" ] || fail "common edition powers down Wi-Fi"
touch "$W/edition"

[ "$(watch)" = "1140 idle" ] || fail "unused Wi-Fi did not go off after 2 minutes"
printf '%s\n 0: 0100007F:0016 0100007F:C001 01\n 1: F40FA8C0:0016 010FA8C0:C001 01\n 2: 2612A8C0:07E6 0112A8C0:C001 06\n' "$HEAD" > "$W/tcp"
[ "$(watch)" = "1140 idle" ] || fail "local, USB or closed connections kept Wi-Fi on"
printf '%s\n 0: 2612A8C0:07E6 0112A8C0:C001 01\n' "$HEAD" > "$W/tcp"
[ -z "$(watch)" ] || fail "Wi-Fi went off during an SSH session"
echo "$HEAD" > "$W/tcp"
printf '%s\n 0: 0000000000000000FFFF00002612A8C0:07E6 0000000000000000FFFF00000112A8C0:C001 01\n' "$HEAD" > "$W/tcp6"
[ -z "$(watch)" ] || fail "Wi-Fi went off during an SSH session over IPv6 sockets"
echo "$HEAD" > "$W/tcp6"
touch "$W/app"; [ -z "$(watch)" ] || fail "Wi-Fi went off under an app that uses it"; rm "$W/app"
echo $$ > "$W/wifi-auto.hold"; [ -z "$(watch)" ] || fail "Wi-Fi went off under an app that home keeps it on for"
sh -c 'echo $$ > "$1"' app "$W/wifi-auto.hold"; [ "$(watch)" = "1140 idle" ] || fail "an app that has closed kept Wi-Fi on"
: > "$W/wifi-auto.hold"; [ "$(watch)" = "1140 idle" ] || fail "an empty hold file kept Wi-Fi on"; rm "$W/wifi-auto.hold"
echo 1 > "$W/usb"; [ -z "$(watch)" ] || fail "Wi-Fi went off on the cable"; echo 0 > "$W/usb"
touch "$W/us/wifi.always"; [ -z "$(watch)" ] || fail "wifi.always was ignored"; rm "$W/us/wifi.always"
touch "$W/us/ssh-wifi.awake"; [ "$(watch)" = "1140 idle" ] || fail "SSH that is off kept Wi-Fi on"; rm "$W/us/ssh-wifi.awake"
touch "$W/us/ssh-wifi"; [ -z "$(watch)" ] || fail "Wi-Fi went off with SSH turned on"; rm "$W/us/ssh-wifi"

# need: brings Wi-Fi back, does nothing when it is up, and respects Wi-Fi turned off in the app.
rmdir "$W/net/wlan0" 2>/dev/null || :; rm -f "$W/calls"
sh "$W/wifi-auto" need && [ -d "$W/net/wlan0" ] || fail "need did not bring Wi-Fi back"
rm "$W/calls"; sh "$W/wifi-auto" need && grep -q "need" "$W/calls" || fail "online need did not serialize with idle"
rm "$W/calls"
# Up without a network to join: fails at once, but waits while it is still joining.
printf '#!/bin/sh\necho "waited $1" >> %s/calls\n[ "$1" != 0 ]\n' "$W" > "$W/bin/wait-online"
echo "2000.00 1.0" > "$W/uptime"; echo 1000 > "$W/wifi-auto.started"
if sh "$W/wifi-auto" need; then fail "need waited for a network that isn't there"; fi
[ "$(cat "$W/calls")" = "waited 0" ] || fail "need did not fail at once"
echo 1995 > "$W/wifi-auto.started"; sh "$W/wifi-auto" need || fail "need gave up while Wi-Fi was joining"
printf '#!/bin/sh\n[ -d %s/net/wlan0 ]\n' "$W" > "$W/bin/wait-online"; rm "$W/calls"
rmdir "$W/net/wlan0"; touch "$W/us/wifi.off"
if sh "$W/wifi-auto" need; then fail "need ignored wifi.off"; fi
[ ! -f "$W/calls" ] || fail "need turned on Wi-Fi the owner had turned off"
echo "wifi-auto: ok"
