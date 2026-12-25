#!/usr/bin/env python3
"""Ikon PlaEqualizer dibuat sendiri: kolom-kolom hijau di latar
gelap, ditulis sebagai PNG dengan pustaka standar saja."""
import struct, zlib, sys
W=H=192
px=bytearray()
tinggi=[50,90,140,110,160,80,120]
for y in range(H):
    px.append(0)
    for x in range(W):
        r,g,b=16,22,38
        for i,h in enumerate(tinggi):
            x0=18+i*24
            if x0<=x<x0+14 and H-18-h<=y<H-18:
                r,g,b=(40,220,120) if h<130 else (245,190,60)
        px+=bytes((r,g,b,255))
def chunk(t,data):
    c=struct.pack(">I",len(data))+t+data
    return c+struct.pack(">I",zlib.crc32(t+data)&0xffffffff)
png=b"\x89PNG\r\n\x1a\n"
png+=chunk(b"IHDR",struct.pack(">IIBBBBB",W,H,8,6,0,0,0))
png+=chunk(b"IDAT",zlib.compress(bytes(px),9))
png+=chunk(b"IEND",b"")
open(sys.argv[1] if len(sys.argv)>1 else "aplikasi/ikon.png","wb").write(png)
print("ikon ditulis",len(png),"byte")
