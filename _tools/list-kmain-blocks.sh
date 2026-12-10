#!/bin/bash
awk "/^define .*@kmain/{p=1} p{print NR": "$0} p&&/^}/{exit}" /mnt/d/dsh_workspace/_tmp/malardalen-llc/lms-lms.ll | grep -E "^[0-9]+: [0-9]+:|branch|phi" | head -60
