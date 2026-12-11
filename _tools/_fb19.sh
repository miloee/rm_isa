#!/bin/bash
cd /mnt/d/dsh_workspace
ls _tools/spike-rm/ 2>/dev/null | head
find . -name "rm-spike" -type f 2>/dev/null | head -3
echo "=== filterbank 的 bad addr 分析:"
echo "0x4488c0004484a000"
python3 -c "
v=0x4488c0004484a000
print('lo32=%08x hi32=%08x' % (v&0xffffffff, v>>32))
import struct
print('lo as f32:', struct.unpack('<f', struct.pack('<I', v&0xffffffff))[0])
print('hi as f32:', struct.unpack('<f', struct.pack('<I', v>>32))[0])
"