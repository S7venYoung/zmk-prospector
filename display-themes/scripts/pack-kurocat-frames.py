#!/usr/bin/env python3
"""Pack original-engine frames. Usage: pack-kurocat-frames.py [raw-PNG-directory]. Requires Pillow."""
from pathlib import Path
from PIL import Image,ImageDraw
import sys
root=Path(__file__).resolve().parents[1]
if len(sys.argv)>1:
 source=Path(sys.argv[1])
 files=[source/f'{state}-{i}.png' for state,n in [('idle',4),('thinking',8),('working',12),('done',8),('error',6)] for i in range(n)]
 imgs=[Image.open(p).convert('RGBA') for p in files]
 bounds=[im.getbbox() for im in imgs]
 box=(min(b[0] for b in bounds)-8,min(b[1] for b in bounds)-8,max(b[2] for b in bounds)+8,max(b[3] for b in bounds)+8)
 atlas=Image.new('RGB',(232,38*151),'#20252d')
 for k,im in enumerate(imgs):
  im=im.crop(box);im.thumbnail((232,151),Image.Resampling.LANCZOS)
  bg=Image.new('RGBA',(232,151),'#20252d');bg.alpha_composite(im,((232-im.width)//2,(151-im.height)//2));atlas.paste(bg.convert('RGB'),(0,k*151))
 quant=atlas.quantize(colors=128,method=Image.Quantize.MEDIANCUT,dither=Image.Dither.NONE)
 quant.save(root/'artwork/kurocat-frames.png')
else:
 quant=Image.open(root/'artwork/kurocat-frames.png')
files=range(38)
palette=quant.getpalette(); packed=[]; encoded=[]
for n in range(38):
 original=bytes(quant.crop((0,n*151,232,(n+1)*151)).getdata())
 base=bytes(quant.crop((0,0,232,151)).getdata())
 pixels=bytes(a^b for a,b in zip(original,base));data=[];pos=0;history={}
 while pos<len(pixels):
  flagpos=len(data);data.append(0);flags=0
  for bit in range(8):
   if pos>=len(pixels):break
   key=pixels[pos:pos+3];bestlen=0;bestdist=0
   for old in reversed(history.get(key,[])[-48:]):
    dist=pos-old
    if dist>4096:break
    length=0
    while length<273 and pos+length<len(pixels) and pixels[old+length]==pixels[pos+length]:length+=1
    if length>bestlen:bestlen=length;bestdist=dist
    if bestlen==273:break
   length=bestlen if bestlen>=3 else 1
   if bestlen>=3:
    flags|=1<<bit;code=((bestdist-1)<<4)|min(15,bestlen-3);data.extend((code&255,code>>8))
    if bestlen>=18:data.append(bestlen-18)
   else:data.append(pixels[pos])
   for j in range(length):
    key=pixels[pos+j:pos+j+3];bucket=history.setdefault(key,[]);bucket.append(pos+j)
    if len(bucket)>96:del bucket[:-48]
   pos+=length
  data[flagpos]=flags
 encoded.append(data)
 decoded=[];p=0
 while p<len(data):
  flags=data[p];p+=1
  for bit in range(8):
   if len(decoded)>=len(pixels):break
   if flags&(1<<bit):
    code=data[p]|data[p+1]<<8;p+=2;dist=(code>>4)+1
    length=(code&15)+3
    if (code&15)==15:length=18+data[p];p+=1
    for _ in range(length):decoded.append(decoded[-dist])
   else:decoded.append(data[p]);p+=1
 assert bytes(decoded)==pixels
 if n in [0,4,12,24,32]:packed.append(quant.crop((0,n*151,232,(n+1)*151)).convert('RGB'))
p=root/'src/kurocat_frames.c'
lines=['/* SPDX-License-Identifier: MIT',' * Rendered from qianyiai/KuroCat d4b771a067f90527e1e6e6819227a2b091cc6dbc.',' * Original artwork/engine: KuroCat Contributors; see artwork/KuroCat-LICENSE.',' * Generated 232x151 I8 palette with lossless LZSS encoding; 38 original-engine poses.',' */','#include "kurocat_frames.h"','const uint8_t kurocat_palette[1024] = {']
bgra=[]
for i in range(256):
 rgb=palette[i*3:i*3+3] if i<128 else [0,0,0];bgra.extend([rgb[2],rgb[1],rgb[0],255])
for i in range(0,1024,24):lines.append('    '+','.join(map(str,bgra[i:i+24]))+',')
lines.append('};')
lines.append('const uint8_t kurocat_base[KUROCAT_FRAME_WIDTH * KUROCAT_FRAME_HEIGHT] = {')
for i in range(0,len(base),32):lines.append('    '+','.join(map(str,base[i:i+32]))+',')
lines.append('};')
for n,data in enumerate(encoded):
 lines.append(f'static const uint8_t frame_{n}[] = {{')
 for i in range(0,len(data),32):lines.append('    '+','.join(map(str,data[i:i+32]))+',')
 lines.append('};')
lines.append('const struct kurocat_frame kurocat_frames[38] = {')
for n in range(38):lines.append(f'    {{frame_{n}, sizeof(frame_{n})}},')
lines.append('};\n');p.write_text('\n'.join(lines))
(root/'src/kurocat_frames.h').write_text('''/* SPDX-License-Identifier: MIT */
#pragma once
#include <stdint.h>
#include <stddef.h>
#define KUROCAT_FRAME_WIDTH 232
#define KUROCAT_FRAME_HEIGHT 151
#define KUROCAT_FRAME_COUNT 38
struct kurocat_frame { const uint8_t *runs; size_t size; };
extern const uint8_t kurocat_palette[1024];
extern const uint8_t kurocat_base[KUROCAT_FRAME_WIDTH * KUROCAT_FRAME_HEIGHT];
extern const struct kurocat_frame kurocat_frames[KUROCAT_FRAME_COUNT];
''')
print('LZSS plus base bytes',sum(map(len,encoded))+len(base),'frame RAM',232*151+1024)
