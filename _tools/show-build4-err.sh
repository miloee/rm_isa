#!/bin/bash
grep -n -B2 -A2 "error:" /mnt/d/dsh_workspace/_tmp/llc-debug-build4.log | head -20
