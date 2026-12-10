#!/bin/bash
F=/mnt/d/dsh_workspace/_tmp/malardalen-llc/lms-select.log
echo ===HEAD===
head -5 $F
echo ===TAIL===
tail -15 $F
echo ===WC===
wc -l $F
