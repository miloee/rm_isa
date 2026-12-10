#!/bin/bash
D=/mnt/d/dsh_workspace/_tmp/embench-llc
for k in crc32 md5sum matmult-int nettle-sha256 nettle-aes edn huffbench statemate slre sglib-combined ud wikisort depthconv xgboost aha-mont64 nsichneu; do
  f=$D/$k.spike.txt
  if [ -f "$f" ]; then printf "%-16s %s\n" "$k" "$(tr "\n" " " < "$f")"; else printf "%-16s (none)\n" "$k"; fi
done
