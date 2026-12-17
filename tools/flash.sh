#!/bin/sh
# Puts each team on its own board. Asks every board which chip it is first.
#   flash.sh          everything, erasing what the chips have learned
#   flash.sh update   only the program, keeping what they have learned
cd "$(dirname "$0")/.." || exit 1
esptool=$(ls "$HOME"/.arduino15/packages/esp32/tools/esptool_py/*/esptool | tail -1)
if fuser /dev/ttyUSB* /dev/ttyACM* >/dev/null 2>&1; then
  echo "Something is using the boards. Close \"make live\" (Ctrl+C) and try again."
  exit 1
fi
done_c3= done_c6=
for port in /dev/ttyUSB* /dev/ttyACM*; do
  [ -e "$port" ] || continue
  case $("$esptool" --port "$port" flash-id 2>&1) in
    *"Connected to ESP32-C3"*) chip=c3 ;;
    *"Connected to ESP32-C6"*) chip=c6 ;;
    *) echo "$port: not one of our chips, skipped"; continue ;;
  esac
  echo "$port is the $chip: flashing"
  if [ "$1" = update ]; then set -- update 0x8000 "build/$chip/team.ino.partitions.bin" 0x10000 "build/$chip/team.ino.bin"; else set -- all 0 "build/$chip/team.ino.merged.bin"; fi
  mode=$1; shift
  "$esptool" --chip "esp32$chip" --port "$port" --baud 230400 write-flash "$@" \
    > "build/flash-$chip.log" 2>&1 || { tail -5 "build/flash-$chip.log"; exit 1; }
  set -- "$mode"
  eval "done_$chip=1"
done
[ "$done_c3" ] && [ "$done_c6" ] || { echo "Did not find both boards"; exit 1; }
echo "Both boards are ready"
