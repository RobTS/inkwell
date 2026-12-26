# Touchpad USB

Turns a Kindle Paperwhite 4 into a USB touchpad and macropad for the computer it is plugged into. The Kindle shows up as a USB mouse and keyboard (HID over FunctionFS). The Pad page moves the pointer, taps click, and two fingers scroll. The Keys page sends shortcuts, with a Mac layout. Back closes it.

## Source

- Commit: [jellydn/inkwell@b543c15](https://github.com/jellydn/inkwell/tree/b543c15e03f79979bafbbaa933b75dfe3205d1dc), the head of [#40](https://github.com/pragyaangaur/inkwell/pull/40). #40 stays a draft as the source of this app; nothing in it is in the image.
- Files: `src/ui/touchpad.c` (the app) and `src/rootfs/usr/local/bin/usb-hid` (sets up and removes the USB gadget). No upstream patches.
- Licence: MIT, the same as Inkwell.

## Build

From a checkout of b543c15, on any computer with Docker:

```sh
tools/in-alpine.sh 'QUICK_ONLY=1 tools/fetch.sh && mkdir -p out && tools/kcc -Ithird_party/stb -Wno-unused-function -s -fstack-protector-strong -o out/touchpad src/ui/touchpad.c'
sha256sum out/touchpad
```

These are `build-ui.sh`'s flags for `touchpad`. The container is alpine:3.24 with Alpine clang 22.1.3. `tools/fetch.sh` makes the sysroot from Alpine v3.24 armv7 packages: musl 1.2.6-r3, compiler-rt 22.1.3-r0 and linux-headers 7.0.0-r1. Three builds gave the same file. A newer Alpine package can change the hash.

`usb-hid` is a shell script and is not built: it is `src/rootfs/usr/local/bin/usb-hid` at b543c15.

| File | SHA-256 |
|---|---|
| `touchpad` | `fab4a4c7f18ad2336b899bca83d7f0542a7d1095856eebf44fe00b74a02fbbfa` |
| `usb-hid` | `ed26bb18c400b23756ca7d300d6e828ba281b1420c46fdb5f26432a494c660fb` |

Assets: [release touchpad-usb-3](https://github.com/jellydn/inkwell/releases/tag/touchpad-usb-3).

## What it installs and uses

- Writes only `/usr/local/apps/touchpad-usb/touchpad` and `/usr/local/apps/touchpad-usb/usb-hid`. Nothing on the drive.
- Home entry: `Touchpad|touchpad|/usr/local/apps/touchpad-usb/touchpad`.
- PW4 only (`boards pw4`): it needs the i.MX6 SLL USB controller in device mode.
- Runs as root. While it is open, `usb-hid` saves the USB networking setup (`g_ether` parameters and MAC, `usb0`'s address, `udhcpd`) as data lines, unloads `g_ether`, and makes a HID gadget through configfs and FunctionFS. On Back, SIGTERM, SIGINT or SIGHUP it removes the gadget and puts the saved setup back. `stop` keeps the saved setup when FunctionFS stays mounted or a gadget folder stays, so another stop can finish. `src/test/usbhid.sh` checks this (11 checks).
- No network use.

## Tests

Kindle Paperwhite 4, firmware 5.18.1, Inkwell PW4 image built from #40 at 6c49baf with the #52 and #53 installer.

Done on the Kindle:

- Install from Settings → Apps (version 1), launch from its home icon, and remove from Settings → Apps. Home showed the icon after the install with no restart.
- With the cable in a Mac: pointer moves, left and right clicks, two-finger scroll, typing and the Keys page's Mac shortcuts reached the Mac.
- The `usb-hid` at b543c15 (the same file as here): opening Touchpad unloaded `g_ether` and mounted FunctionFS; Back and SIGTERM each put back `g_ether` with the same MAC, `usb0`'s address and `udhcpd`.

On a computer: the merged `inkwell-apps` read this manifest with `show`, and `install touchpad-usb --expect` into a scratch root downloaded both files, checked their hashes and wrote them and the home line.

Version 3 on the Kindle: `install touchpad-usb` of version 2, then `update` to this entry, which wrote both files with the hashes above and kept one home line. Touchpad started from that home icon and unloaded `g_ether`; Back exited it and put back `g_ether`, `usb0`'s address and `udhcpd`. `remove` took out both files and the home line. A home screen that already has a Touchpad icon (the one #40's image builds in) refuses the install, so that line was moved aside for the test and restored after it.

Not tested: the PW3, where `boards pw4` keeps it from installing.
