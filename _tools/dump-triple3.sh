#!/bin/bash
cd /home/milo/rvv-alt/llvm-project/llvm
echo "=== getDefaultFormat ==="; sed -n '/static Triple::ObjectFormatType getDefaultFormat/,/^}/p' lib/TargetParser/Triple.cpp | head -30
echo "=== getArchPointerBitWidth ==="; sed -n '/unsigned Triple::getArchPointerBitWidth/,/^}/p' lib/TargetParser/Triple.cpp | head -40
echo "=== get64BitArchVariant ==="; sed -n '/Triple Triple::get64BitArchVariant/,/^}/p' lib/TargetParser/Triple.cpp | head -45
echo "=== get32BitArchVariant ==="; sed -n '/Triple Triple::get32BitArchVariant/,/^}/p' lib/TargetParser/Triple.cpp | head -40
