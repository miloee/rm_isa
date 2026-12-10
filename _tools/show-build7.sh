#!/bin/bash
tail -5 /mnt/d/dsh_workspace/_tmp/llc-debug-build7.log 2>/dev/null; echo ---; grep -c "error:" /mnt/d/dsh_workspace/_tmp/llc-debug-build7.log 2>/dev/null
