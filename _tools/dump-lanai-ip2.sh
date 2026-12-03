#!/bin/bash
cd /home/milo/rvv-alt/llvm-project/llvm/lib/Target/Lanai/MCTargetDesc
sed -n '/void LanaiInstPrinter::printInst(/,/^}/p' LanaiInstPrinter.cpp
echo '=== getMnemonic ==='
sed -n '/LanaiInstPrinter::getMnemonic/,/^}/p' LanaiInstPrinter.cpp
echo '=== printInstruction / printOperand / getRegisterName ==='
sed -n '/void LanaiInstPrinter::printInstruction/,/^}/p' LanaiInstPrinter.cpp
sed -n '/void LanaiInstPrinter::printOperand/,/^}/p' LanaiInstPrinter.cpp
sed -n '/const char \*LanaiInstPrinter::getRegisterName/,/^}/p' LanaiInstPrinter.cpp
