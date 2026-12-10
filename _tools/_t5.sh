#!/bin/bash
cd /mnt/d/dsh_workspace
python3 _tools/rm-vs-rv-static.py 2>&1 | tail -4
