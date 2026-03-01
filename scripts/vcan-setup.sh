#!/usr/bin/env bash
# Sets up vcan0 inside the container.
# Requires: container started with --cap-add=NET_ADMIN
# Requires: host has vcan kernel module loaded (sudo modprobe vcan on host)
set -euo pipefail

if ip link show vcan0 &>/dev/null; then
    echo "vcan0 already up"
    exit 0
fi

ip link add vcan0 type vcan
ip link set vcan0 up
echo "vcan0 created and up"
