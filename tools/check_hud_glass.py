#!/usr/bin/env python3
"""Compare the original fixed-cockpit HUD glass filter over all palette indices."""
import argparse
from pathlib import Path
import subprocess
from native_reference import NativeReference
from native_vga import VgaCapture

p=argparse.ArgumentParser(description=__doc__)
p.add_argument('--research',type=Path,default=Path('../tfx-reverse'))
p.add_argument('--build',type=Path,default=Path('build'))
p.add_argument('--save-fixture',type=Path)
a=p.parse_args()
rows=[(x,y) for x in (0,-8,-4,-1,1,4,8) for y in (0,-100,-1,1,14,28,50,97,150,198)]
output=subprocess.check_output([str((a.build/'hud_glass_probe').resolve())],input=('\n'.join(f'{x} {y}' for x,y in rows)+'\n').encode())
stride=128000;assert len(output)==len(rows)*stride
im=NativeReference(a.research/'installs/cd_1994_09/TFX/TFX.DAT',data_base=0x100000)
video=VgaCapture(im,aperture=0xa0000)
im.call(0xb9238,stack=(0,319,0,199));im.call(0xc0634,stack=(199,0,319,0))
background=bytes(index%256 for index in range(64000))
fixtures=[]
for index,(x,y) in enumerate(rows):
    video.reset()
    for plane in range(4):video.planes[plane][:]=background[plane::4]
    im.write(0x10be8,'<h',x);im.write(0x10be6,'<h',y)
    im.call(0x825b4,limit=4000000)
    expected=bytes(video.pixels())+bytes(video.coverage());actual=output[index*stride:(index+1)*stride]
    assert actual==expected,((x,y),[(i%64000%320,i%64000//320,a,b)for i,(a,b)in enumerate(zip(actual,expected))if a!=b][:20])
    digest=14695981039346656037
    for byte in expected:digest=((digest^byte)*1099511628211)&0xffffffffffffffff
    fixtures.append(f'{x} {y} {digest}')
if a.save_fixture:a.save_fixture.write_text('\n'.join(fixtures)+'\n')
print(f'{len(rows)} complete native HUD glass pixel/coverage frames agree across offsets, clipping and all 256 input palette indices')
