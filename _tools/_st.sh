#!/bin/bash
cd /mnt/d/dsh_workspace
ls _tools/_*.sh 2>/dev/null | wc -l
git log --oneline -3
git status --short | head -8