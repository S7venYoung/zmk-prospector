#!/usr/bin/env python3
"""Compact Noto Sans SC subset. Pillow only; source and OFL notice are tracked."""
from pathlib import Path
from PIL import Image, ImageDraw, ImageFont
root=Path(__file__).resolve().parents[1]
source=root/'fonts/source/NotoSansSC-kurocat.ttf'
text='工作中思考出现错误等待确认任务完成空闲小时剩余天重置未连接更新晴阴雨雪雾雷°0123456789%:- •'
lines=['/* SPDX-License-Identifier: OFL-1.1',' * Noto Sans SC subset; see fonts/source/NotoSansSC-OFL.txt. */','#include <lvgl.h>']
for name,size,height,baseline,chars in [('kurocat_text_9',9,12,2,text),('kurocat_text_12',12,16,3,text),('kurocat_digits_20',20,24,4,'0123456789-')]:
 font=ImageFont.truetype(str(source),size*3);points=sorted(set(map(ord,chars)));bitmap=[];descs=[(0,0,0,0,0,0)]
 for point in points:
  ch=chr(point);l,t,r,b=font.getbbox(ch,anchor='ls');left=l//3;top=t//3;right=(r+2)//3;bottom=(b+2)//3
  w=right-left;h=bottom-top;offset=len(bitmap)
  if w and h:
   im=Image.new('L',(w*3,h*3));ImageDraw.Draw(im).text((-left*3,-top*3),ch,font=font,anchor='ls',fill=255)
   im=im.resize((w,h),Image.Resampling.LANCZOS);pixels=[round(v/17) for v in im.getdata()]
   if len(pixels)%2:pixels.append(0)
   bitmap.extend((pixels[i]<<4)|pixels[i+1] for i in range(0,len(pixels),2))
  descs.append((offset,round(font.getlength(ch)/3*16),w,h,left,-bottom))
 lines.append(f'static const uint8_t {name}_bitmap[] = {{')
 for i in range(0,len(bitmap),24):lines.append('    '+','.join(map(str,bitmap[i:i+24]))+',')
 lines+=['};',f'static const lv_font_fmt_txt_glyph_dsc_t {name}_glyphs[] = {{']
 for offset,advance,w,h,ox,oy in descs:lines.append(f'    {{.bitmap_index={offset},.adv_w={advance},.box_w={w},.box_h={h},.ofs_x={ox},.ofs_y={oy}}},')
 first=points[0];lines+=['};',f'static const uint16_t {name}_unicode[] = {{'+','.join(str(p-first) for p in points)+'};',f'static const lv_font_fmt_txt_cmap_t {name}_maps[] = {{{{.range_start={first},.range_length={points[-1]-first+1},.glyph_id_start=1,.unicode_list={name}_unicode,.list_length={len(points)},.type=LV_FONT_FMT_TXT_CMAP_SPARSE_TINY}}}};',f'static const lv_font_fmt_txt_dsc_t {name}_dsc = {{.glyph_bitmap={name}_bitmap,.glyph_dsc={name}_glyphs,.cmaps={name}_maps,.cmap_num=1,.bpp=4}};',f'const lv_font_t {name} = {{.get_glyph_dsc=lv_font_get_glyph_dsc_fmt_txt,.get_glyph_bitmap=lv_font_get_bitmap_fmt_txt,.line_height={height},.base_line={baseline},.dsc=&{name}_dsc}};']
 print(name,len(bitmap),'bytes')
(root/'src/kurocat_room_font.c').write_text('\n'.join(lines)+'\n')
