#!/usr/bin/env python3
"""稀疏拉取 embecosm/mibench 的 small 子集（raw 直拉，不走 Contents API）。

只保留 small 变体源码与 small 数据；large 输入/源码不拉。
媒体解码目录（jpeg/lame/mad/tiff/gsm/FFT/pgp/ghostscript/ispell/rsynth/sphinx）不取。
adpcm 为嵌套目录（src/ data/），待 API 限额恢复后补。
"""
import os
import time
import urllib.request

REPO = "embecosm/mibench"
BRANCH = "master"
ROOT = "/mnt/d/dsh_workspace"
DEST = os.path.join(ROOT, "benchmarks", "mibench", "upstream")

RAW = "https://raw.githubusercontent.com/%s/%s/%s"

MANIFEST = {
    "automotive/basicmath": [
        "basicmath_small.c", "cubic.c", "isqrt.c", "pi.h",
        "rad2deg.c", "round.h", "snipmath.h", "sniptype.h",
        "runme_small.sh", "Makefile", "COMPILE", "LICENSE",
    ],
    "automotive/bitcount": [
        "bitarray.c", "bitcnt_1.c", "bitcnt_2.c", "bitcnt_3.c", "bitcnt_4.c",
        "bitcnts.c", "bitfiles.c", "bitops.h", "bitstrng.c", "bstr_i.c",
        "conio.h", "extkword.h", "sniptype.h",
        "runme_small.sh", "Makefile", "COMPILE", "LICENSE",
    ],
    "automotive/qsort": [
        "qsort_small.c", "input_small.dat",
        "runme_small.sh", "Makefile", "COMPILE", "LICENSE",
    ],
    "automotive/susan": [
        "susan.c", "input_small.pgm",
        "runme_small.sh", "Makefile", "COMPILE", "LICENSE",
    ],
    "network/dijkstra": [
        "dijkstra_small.c", "input.dat",
        "runme_small.sh", "Makefile", "COMPILE", "LICENSE",
    ],
    "network/patricia": [
        "patricia.c", "patricia.h", "patricia_test.c", "small.udp",
        "runme_small.sh", "Makefile", "COMPILE", "LICENSE",
    ],
    "security/blowfish": [
        "bf.c", "bf_cbc.c", "bf_cfb64.c", "bf_ecb.c", "bf_enc.c", "bf_encrypt.c",
        "bf_locl.h", "bf_ofb64.c", "bf_pi.h", "bf_skey.c", "bfspeed.c",
        "bftest.c", "bftest.apha", "blowfish.h",
        "input_small.asc",
        "runme_small.sh", "Makefile", "COPYRIGHT", "LICENSE",
    ],
    "security/rijndael": [
        "aes.c", "aes.h", "aestab.h", "aesxam.c",
        "input_small.asc",
        "runme_small.sh", "Makefile", "COMPILE", "LICENSE",
    ],
    "security/sha": [
        "sha.c", "sha.h", "sha_driver.c", "input_small.asc",
        "runme_small.sh", "Makefile", "COMPILE", "LICENSE",
    ],
    "telecomm/CRC32": [
        "crc.h", "crc_32.c", "sniptype.h",
        "runme_small.sh", "Makefile", "COMPILE", "LICENSE",
    ],
    "office/stringsearch": [
        "bmhasrch.c", "bmhisrch.c", "bmhsrch.c", "pbmsrch_small.c",
        "search.h",
        "runme_small.sh", "Makefile", "COMPILE", "LICENSE",
    ],
}


def http_get(url, retries=4):
    last = None
    for attempt in range(1, retries + 1):
        try:
            req = urllib.request.Request(url, headers={"User-Agent": "rm-bench-fetch"})
            with urllib.request.urlopen(req, timeout=20) as r:
                return r.read()
        except Exception as e:  # noqa: BLE001
            last = e
            time.sleep(2 * attempt)
    raise RuntimeError(f"GET {url} failed: {last}")


def main():
    os.makedirs(DEST, exist_ok=True)
    n = 0
    skip = 0
    for sub, files in MANIFEST.items():
        for name in files:
            rel = f"{sub}/{name}"
            out = os.path.join(DEST, rel)
            if os.path.exists(out) and os.path.getsize(out) > 0:
                skip += 1
                continue
            os.makedirs(os.path.dirname(out), exist_ok=True)
            data = http_get(RAW % (REPO, BRANCH, rel))
            with open(out, "wb") as f:
                f.write(data)
            n += 1
            print(f"  {rel} ({len(data)} B)")
    print(f"downloaded: {n}  skipped-existing: {skip}")
    print("RESULT: OK mibench small subset fetched")


if __name__ == "__main__":
    main()
