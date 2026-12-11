#!/bin/bash
cd /mnt/d/dsh_workspace
grep -B12 "defined at statemate.c" _tmp/malardalen-now.log | head -25