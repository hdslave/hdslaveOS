#!/bin/sh
# Inside the build image: the self-test's hash and the bench's four, side by side. hashes.sh [BINARY]
# The unmodified engine's (Melodee v0.8.3 to v1.1.0): 0249be4b45e024f1, play a78d2df5f6e4283a, stop d232e1298a12cb83,
# rest0 and rest1 1df685609db7861e.
cd /work; mkdir -p /tmp/h; B=${1:-build/melodee}
b() { n=$1; shift; HOME=/tmp/h $B --melodee-dsp-bench "$@" > /tmp/h/$n 2>&1; }
( HOME=/tmp/h $B --self-test /tmp/h/self.wav > /tmp/h/self 2>&1 ) &
b play seconds=10 threads=0 pace=0 guard=0 &
b stop play=0 seconds=10 threads=0 pace=0 guard=0 &
b rest0 seconds=200 stop=3 again=190 threads=0 pace=0 guard=0 rest=0 &
b rest1 seconds=200 stop=3 again=190 threads=0 pace=0 guard=0 rest=1 &
wait
sha256sum /tmp/h/self.wav | cut -c1-16
for n in play stop rest0 rest1; do echo "$n $(grep -o 'heard=[0-9a-f]*' /tmp/h/$n | tail -1)"; done
