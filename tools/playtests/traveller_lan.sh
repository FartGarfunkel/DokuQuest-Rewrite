#!/bin/bash
# tools/playtests/traveller_lan.sh — travellers on LAN (traveller_host.json + traveller_guest.json): the host first, the guest
# once the host's world is open to LAN. Needs build/tmp/ud-thost and ud-tguest with settings.json (playerName Hosty / Guestie)
# and the guest's home made first by traveller_guest_home.json (--rule shipDesign=scout_c9). Logs: build/tmp/pt2.log, pt3.log.
cd "$(dirname "$0")/../.."
rm -rf build/tmp/ud-thost/saves
export SDL_HINT_EGL_DEVICE=1 DQ_AUDIO_OFFLINE=1 SDL_VIDEODRIVER=offscreen
timeout -k 20 480 ./build/dokuquest --userdir build/tmp/ud-thost --create FriendWorld --seed hello --rule _v=1 --rule smoothTerrain=true --rule commands=true --rule travellers=all --smoke-script tools/playtests/traveller_host.json > build/tmp/pt2.log 2>&1 &
HOST=$!
for i in $(seq 1 240); do grep -q "open to LAN on port 25631" build/tmp/pt2.log 2>/dev/null && break; sleep 1; done
timeout -k 20 420 ./build/dokuquest --userdir build/tmp/ud-tguest --connect 127.0.0.1:25631 --rule _v=1 --smoke-script tools/playtests/traveller_guest.json > build/tmp/pt3.log 2>&1
echo "guest exit $?" >> build/tmp/pt3.log
wait $HOST; echo "host exit $?" >> build/tmp/pt2.log
