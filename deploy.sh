#!/bin/sh
# Installs the vnimed stack. Run as root (detached: restarting APPLaunch ends
# zeroterm and anything in it). Log: /var/log/vnimed-deploy.log
LOG=/var/log/vnimed-deploy.log
exec >>"$LOG" 2>&1
set -e
export HOME=/root APPLAUNCH_USER=pi
echo "== $(date) deploy"
dpkg -i /home/pi/zeroterm/zeroterm_0.1.9_arm64.deb /home/pi/zerobrowser/zerobrowser_0.1.8_arm64.deb \
        /home/pi/vnime/vnimed_0.2.0_arm64.deb
/home/pi/cardputerzero-launcher/scripts/device_launcher.sh install
echo "== $(date) done"
