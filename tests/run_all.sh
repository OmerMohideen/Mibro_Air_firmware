#!/bin/sh
# Checks a new build in a simulated watch before it goes near the real one.
# Needs: pip install -r requirements.txt. Build firmware, bootloader and installer first.
# The tests run side by side; each writes its output to build/test-logs. Exit code 0 = all passed.
cd "$(dirname "$0")" || exit 1
LOGS=../build/test-logs
mkdir -p "$LOGS"
rm -f "$LOGS"/*.txt

start() { # name, script, arguments...
  name=$1; shift
  { python3 "$@" > "$LOGS/$name.txt" 2>&1 && echo "passed  $name" || { echo "FAILED  $name"; echo "$name" >> "$LOGS/failed.txt"; }; } &
}

for t in self_start button button_and_restart damaged_copy store_power_cut power_menu saving installer installer_upgrade heart_rate bluetooth notices pair_code quick_panel charging low_battery restart motion direct_start; do
  start "$t" "test_$t.py"
done
start installer_cut_random test_installer_cut.py random
start installer_cut_edges test_installer_cut.py edges
start saving_key test_saving.py key
start preview preview.py 0
wait

if [ -f "$LOGS/failed.txt" ]; then
  while read -r name; do echo "== $name"; tail -n 20 "$LOGS/$name.txt"; done < "$LOGS/failed.txt"
  exit 1
fi
echo "All tests passed."
