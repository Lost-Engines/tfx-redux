#!/usr/bin/env python3
"""Compare original cannon lead geometry and four-tick temporary trajectories.

The original target-plane calculation executes without substitutes. Its cannon
endpoint and screen projection are supplied only in the geometry comparison;
the second comparison executes the complete original temporary trajectory.
"""
import argparse
import math
from pathlib import Path
import random
import struct
import subprocess
from unicorn import x86_const as r
from native_reference import NativeReference

p = argparse.ArgumentParser(description=__doc__)
p.add_argument('--research', type=Path, default=Path('../tfx-reverse'))
p.add_argument('--build', type=Path, default=Path('build'))
p.add_argument('--save-fixture', type=Path)
p.add_argument('--continuous', action='store_true', help='supply Redux full-word trigonometry at the native movement boundary')
a = p.parse_args()
a.research = a.research.resolve()
a.build = a.build.resolve()
directory = a.research/'installs/cd_1994_09/TFX'
probe = str((a.build/'cannon_sight_probe').resolve())
word = lambda value: (value + 32768) % 65536 - 32768
def continuous_movement(image):
    """Change only the pre-existing Redux movement/trigonometry boundary."""
    if not a.continuous:return
    def move(image, fixed):
        destination=image.cpu.reg_read(r.UC_X86_REG_EAX)
        source=image.cpu.reg_read(r.UC_X86_REG_EDX)
        position=list(struct.unpack('<3i',image.cpu.mem_read(destination,12)))
        pitch,heading=struct.unpack('<2H',image.cpu.mem_read(source,4))
        distance=image.cpu.reg_read(r.UC_X86_REG_EBX)
        distance=(distance+2147483648)%4294967296-2147483648 if fixed else word(distance)
        radians=lambda units:word(units)*(2*math.pi/65536)
        sine=lambda units:int(math.sin(radians(units))*32767)
        cosine=lambda units:int(math.cos(radians(units))*32767)
        cp=cosine(-pitch)
        direction=[word(-((sine(-heading)*cp)>>15)),word(-sine(-pitch)),word((cosine(-heading)*cp)>>15)]
        wrap=lambda value:(value+2147483648)%4294967296-2147483648
        for axis in range(3):position[axis]=wrap(position[axis]+(wrap(direction[axis]*distance)>>15))
        minimum,maximum=image.read(0xac58,'<2i')
        if fixed:minimum*=256;maximum*=256
        position[1]=max(minimum,min(maximum,position[1]))
        image.cpu.mem_write(destination,struct.pack('<3i',*position));image.return_from()
    image.intercept(0xc03f4,'Supply Redux full-word integer-world movement; original target-plane, timing and sight code execute.',lambda image:move(image,False))
    image.intercept(0xc0560,'Supply Redux full-word Q8 movement; original temporary projectile construction and callbacks execute.',lambda image:move(image,True))
rng = random.Random(0xa7130)
im = NativeReference(directory/'TFX.DAT', data_base=0x100000)
continuous_movement(im)
im.cpu.mem_map(0x300000, 0x20000)
time = None
correction = None

def endpoint(image):
    global time
    time = word(image.cpu.reg_read(r.UC_X86_REG_EAX))
    destination = image.cpu.reg_read(r.UC_X86_REG_EDX)
    image.cpu.mem_write(destination, bytes(12))
    image.return_from()

def project(image):
    global correction
    stack = image.cpu.reg_read(r.UC_X86_REG_ESP)
    correction = list(reversed(struct.unpack('<3i', image.cpu.mem_read(stack+4, 12))))
    image.cpu.reg_write(r.UC_X86_REG_EAX, 0)
    image.return_from(16)

im.intercept(0xa2764, 'Supply a zero cannon endpoint while observing native lead time; the trajectory is checked separately below.', endpoint)
im.intercept(0xc5759, 'Observe the original signed-word aim-point correction before screen projection.', project)
cases = []
thresholds = [0, 1, 249, 250, 251, 499, 500, 501, 749, 750, 751, 999, 1000, 1001, 4999, 5000, 5001, 8579, 8580]
for index in range(4096):
    if index < len(thresholds)*6:
        distance = thresholds[index % len(thresholds)]
        player = [100000, -1000, 100000]
        forward = [[0,0,32767], [32767,0,0], [0,0,-32767], [0,32767,0], [0,0,0], [0,0,32767]][index//len(thresholds)]
        target = [player[0]*256, player[1]*256, (player[2]+distance)*256]
        angles = [0, [0,16384,32768,49152][index%4], 0]
        speed = [0, 200, 400, 1200][index%4]
        bounds = [-16384, 0]
    else:
        player = [rng.randrange(-1000000,1000000), rng.randrange(-4000,-100), rng.randrange(-1000000,1000000)]
        pitch, heading = rng.uniform(-math.pi,math.pi), rng.uniform(-math.pi,math.pi)
        forward = [int(math.cos(pitch)*math.sin(heading)*32767), int(math.sin(pitch)*32767), int(math.cos(pitch)*math.cos(heading)*32767)]
        target = [(player[axis]+rng.randrange(-9000,9001))*256+rng.randrange(256) for axis in range(3)]
        angles = [rng.randrange(65536) for _ in range(3)]
        speed = rng.randrange(0,2000)
        bounds = rng.choice([[-16384,0],[-8192,-32],[-4096,-100]])
    cases.append([*player,*forward,*target,*angles,speed,*bounds])
output = subprocess.check_output([probe], input=('\n'.join(' '.join(map(str,row)) for row in cases)+'\n').encode()).decode().splitlines()
assert len(output) == len(cases)
fixtures = []
for index,(row,line) in enumerate(zip(cases,output)):
    player, forward, target, angles, speed, bounds = row[:3],row[3:6],row[6:9],row[9:12],row[12],row[13:]
    for offset,value in zip((0x13424,0x13430,0x1343c),player): im.write(offset,'<i',value)
    im.write(0x1345e,'<9h',0,0,word(forward[0]),0,0,word(forward[1]),0,0,word(forward[2]))
    im.cpu.mem_write(0x310000,struct.pack('<3i3Hi',*target,*angles,300*65536))
    im.write(0x11108,'<I',0x310000)
    im.write(0x13444,'<i',speed)
    im.write(0xac58,'<i',bounds[0]); im.write(0xac5c,'<i',bounds[1])
    valid = bool(im.call(0xa6f64))
    if valid:
        relative = im.read(0x1722c,'<3h')
        distance = word(im.call(0xcbe94,eax=relative[0]&0xffffffff,edx=relative[1]&0xffffffff,ebx=relative[2]&0xffffffff))
        time = correction = None
        im.call(0xa7130)
        assert time is not None and correction is not None
        expected = [1,distance,time,*correction]
    else:
        expected = [0,0,0,0,0,0]
    actual = list(map(int,line.split()))
    assert actual == expected, (index,row,actual,expected)
    if index < 256: fixtures.append(' '.join(map(str,[*row,*expected])))
if a.save_fixture: a.save_fixture.write_text('\n'.join(fixtures)+'\n')
print(f'{len(cases)} native cannon lead solutions agree: target admission, degenerate/crossing/vertical motion planes, range, time and signed-word aim correction')

im = NativeReference(directory/'TFX.DAT')
continuous_movement(im)
im.cpu.mem_map(0x300000,0x2000)
im.write(0x809c+16,'<2H',10,11)
anchor = (0,0,0)
im.intercept(0xb52d4,'Exclude SSD visual events from the HUD-only temporary projectile.',lambda image:image.return_from())
im.intercept(0x8b984,'Supply a stable sight-mount descriptor; transformed mount geometry has its own original-code comparison.',lambda image:(image.cpu.reg_write(r.UC_X86_REG_EAX,0x301000),image.return_from()))
def mount(image):
    stack=image.cpu.reg_read(r.UC_X86_REG_ESP)
    destination=struct.unpack('<I',image.cpu.mem_read(stack+4,4))[0]
    image.cpu.mem_write(destination,struct.pack('<3i',*anchor)); image.return_from()
im.intercept(0xb81de,'Supply the independently checked Q8 sight anchor.',mount)
rows=[]
for index in range(512):
    rows.append([rng.randrange(-100000000,100000000),rng.choice([-1,-256,-10000,-1000000,0]),rng.randrange(-100000000,100000000),
        *[rng.randrange(65536) for _ in range(3)],rng.randrange(-200,2000),
        rng.choice([-32768,-4,-1,0,1,3,4,7,8,1024,32767]),-16384,0])
output=subprocess.check_output([probe,'trajectory',str(directory.resolve())],input=('\n'.join(' '.join(map(str,row)) for row in rows)+'\n').encode()).decode().splitlines()
assert len(output)==len(rows)
for index,(row,line) in enumerate(zip(rows,output)):
    anchor=tuple(row[:3]); angles=row[3:6]; speed,time,minimum,maximum=row[6:]
    im.write(0xac58,'<i',minimum); im.write(0xac5c,'<i',maximum)
    im.write(0x86c8,'<3H',*angles); im.write(0x13444,'<i',speed); im.write(0x13476,'<H',index%55)
    im.call(0xa2764,eax=time&0xffffffff,edx=0x300000,limit=2000000)
    expected=list(im.read(0x14ec8,'<3i'))
    actual=list(map(int,line.split()))
    assert actual==expected,(index,row,actual,expected)
    assert list(struct.unpack('<3i',im.cpu.mem_read(0x300000,12)))==[value>>8 for value in expected]
    assert im.read(0x13476,'<H')[0]==index%55 and im.read(0x16e92,'<H')[0]==0
print(f'{len(rows)} native four-tick cannon trajectories agree, including stopped/grounded shots, time boundaries and timer restoration')

# Full forward-HUD composition: retain the real cannon-sight calculation and
# trajectory, then supply the same projected point to both drawing consumers.
# The radar scan clears its selected contact only after the sight has used it.
import sys
from native_vga import VgaCapture
unpacker = a.research/'did-unpack'
if not unpacker.is_dir(): unpacker = a.research.parent/'did-unpack'
sys.path.insert(0,str(unpacker.resolve()))
from did_unpack import Archive
archive=Archive.read(directory/'DID.DAT'); entries={entry.identifier:entry for entry in archive.entries}
im=NativeReference(directory/'TFX.DAT',data_base=0x100000)
continuous_movement(im)
video=VgaCapture(im,aperture=0xa0000)
im.cpu.mem_map(0x300000,0x20000);im.cpu.mem_map(0x400000,0x30000)
for handle,(name,field) in enumerate((('spr/newhud2.spr',0x12c24),('spr/ladnums.spr',0x12c40),('dat/fwshdg.dat',0x12c3c)),1):
    raw=archive.unpack(entries[archive.hash_name(name)])
    im.cpu.mem_write(0x400000+(handle-1)*0x10000,raw);im.write(field,'<H',handle)
im.intercept(0xc8568,'Supply original HUD sprite banks at the resource boundary.',lambda image:(image.cpu.reg_write(r.UC_X86_REG_EAX,0x400000+(image.cpu.reg_read(r.UC_X86_REG_EAX)-1)*0x10000),image.return_from()))
im.intercept(0x836ac,'Supply an empty post-scan contact; the native cannon sight consumes the real pre-scan contact.',lambda image:(image.write(0x11108,'<I',0),image.return_from()))
im.intercept(0xb52d4,'Exclude scenery events from the temporary cannon; native trajectory and sight drawing execute.',lambda image:image.return_from())
path=[140,40,145,45,150,50,155,55,160,60]
im.intercept(0xa2878,'Supply separately checked ordinary cannon-path screen samples after the complete lead-sight pass.',lambda image:(image.cpu.mem_write(image.cpu.reg_read(r.UC_X86_REG_EDX),struct.pack('<10h',*path)),image.return_from()))
point=[160,56]; visible=True
def sight_projection(image):
    stack=image.cpu.reg_read(r.UC_X86_REG_ESP);destination=struct.unpack('<I',image.cpu.mem_read(stack+16,4))[0]
    image.cpu.mem_write(destination,struct.pack('<2h',*point));image.cpu.reg_write(r.UC_X86_REG_EAX,visible);image.return_from(16)
im.intercept(0xc5759,'Supply a visible/hidden screen point while original sight admission, clipping and all VGA drawing execute.',sight_projection)
im.call(0x809e4);im.call(0xde547)
for field,fmt,value in ((0x14858,'<d',10000),(0x7d73,'<B',2),(0x1347a,'<B',0),(0x13af4,'<I',0),(0x8f82,'<B',0),(0x12c1c,'<H',0),(0x11b22,'<H',0),(0x6c41,'<B',0),(0x7612,'<B',0)):
    im.write(field,fmt,value)
for field,fmt in ((0x13428,'<f'),(0x13444,'<i'),(0x14778,'<d'),(0x133f4,'<f'),(0x133f8,'<f'),(0x145a8,'<d'),(0x14964,'<H'),(0x8d14,'<H')): im.write(field,fmt,0)
im.write(0xac58,'<2i',-16384,0);im.write(0x809c+16,'<2H',10,11)
cases=[]; rows=[]
for index in range(768):
    mode=index%3;weapon=1 if index%13==0 else 0
    if weapon:mode=1
    distance=thresholds[index%len(thresholds)]
    dx,dy=[(0,0),(1,0),(3,0),(-4,0),(8,28),(0,50)][(index//3)%6]
    x,y=[(160,56),(89,2),(231,96),(80,10),(239,90),(-10,50),(330,70),(170,-10)][(index//7)%8]
    # The fixed cannon window is unchanged in an unlimited HUD; disable the
    # intentionally different Redux pitch ladder while retaining the complete sight.
    present=index%11!=0;valid=index%17!=0;limited=0 if a.continuous else index%2
    cases.append([mode,index%3,weapon,distance,dx,dy,x,y,present,valid,limited])
    rows.append([mode,index%3,weapon,1760,0,0,0,limited,0,0,0,0,0,56+int(dy/2),dx,dy,*path,int(present and valid and not weapon and distance<8580),distance,x,y])
output=subprocess.check_output([str((a.build/'weapon_display_probe').resolve()),str(directory.resolve()),'cannon-sight'],input=('\n'.join(' '.join(map(str,row)) for row in rows)+'\n').encode())
stride=128000;assert len(output)==len(cases)*stride
for index,row in enumerate(cases):
    mode,aircraft,weapon,distance,dx,dy,x,y,present,visible,limited=row;point[:]=[x,y]
    im.write(0x11b2a,'<H',aircraft);im.write(0x86c8,'<3H',0,0,0);im.write(0x16e9a,'<h',1760)
    slot=10 if weapon==0 else 0
    im.write(0x93b0,'<h',slot);im.write(0x13374+slot*2,'<2B',weapon,1)
    im.write(0x7140,'<B',mode!=0 and weapon!=0);im.write(0x7148,'<B',mode==0);im.write(0x809c+20,'<B',mode==2)
    im.write(0x8860,'<B',0);im.write(0x135d0,'<I',0);im.write(0x135c8,'<I',0);im.write(0x8840,'<I',0)
    im.write(0x13424,'<i',0);im.write(0x13430,'<i',-1000);im.write(0x1343c,'<i',0)
    im.write(0x1345e,'<9h',32767,0,0,0,32767,0,0,0,32767)
    im.cpu.mem_write(0x310000,struct.pack('<3i3Hi',0,-1000*256,distance*256,0,0,0,300*65536))
    im.write(0x11108,'<I',0x310000 if present else 0)
    im.write(0x10be8,'<h',dx);im.write(0x10be6,'<h',dy)
    cy=56+int(dy/2)
    im.call(0xb9238,stack=(0,319,0,199));im.call(0xb94da,stack=(159,cy,319,199));im.call(0xc84b1,stack=(0,319,0,199,cy));im.call(0xc82b9,stack=(0,0));im.call(0xc0634,stack=(199,0,319,0))
    video.reset(99)
    im.call(0x800f4,eax=limited,limit=4000000)
    expected=bytes(video.pixels())+bytes(video.coverage());actual=output[index*stride:(index+1)*stride]
    assert actual==expected,(index,row,[(i%64000%320,i%64000//320,x,y) for i,(x,y) in enumerate(zip(actual,expected)) if x!=y][:20])
print(f'{len(cases)} '+('complete unlimited-viewport forward-HUD pixel/coverage frames' if a.continuous else 'complete native forward-HUD pixel/coverage frames')+' agree with the cannon sight active: all five masks, exact range boundaries, offscreen/hidden points, offsets, NAV/AA/AG, missing targets and non-cannon selection')
