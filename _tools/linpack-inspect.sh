#!/bin/bash
P=/mnt/d/dsh_workspace/benchmarks/linpack/port_rm
grep -nE 'printf|sqrt|fabs|malloc|exit|main' "$P/linpack_rm.c" | head -20
