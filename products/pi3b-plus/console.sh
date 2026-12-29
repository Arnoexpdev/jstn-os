#!/bin/sh
# Only show the unit and machine statistics. No command prompt or user records.
while :; do
    printf '\033[2J\033[HAtlas OS   Ctrl+Alt+F1 returns to Home\n'
    tr -d '\000' </proc/device-tree/model
    printf '   '
    uname -m
    cut -d' ' -f1 /proc/uptime | awk '{print "Uptime (s)",$1}'
    systemctl show atlas.service -p ActiveState -p Result -p NRestarts -p MemoryCurrent -p ExecMainStartTimestampMonotonic
    ps -C atlas_desktop -o pid,rss,vsz,etime
    grep -E '^(MemAvailable|SwapFree):' /proc/meminfo
    df -h /
    journalctl --no-pager -q -b -n 5 -u atlas.service
    sleep 5
done
