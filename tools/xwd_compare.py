# Compares a screenshot of a virtual X screen with what the Vulkan presenter test says its last frame must look like.
#
#   python3 tools/xwd_compare.py SHOT.xwd EXPECTED.raw WINDOW_X WINDOW_Y
#
# SHOT.xwd is made by "xwd -root -display :99 -out SHOT.xwd" while the test holds its last frame up; EXPECTED.raw is the test's
# --expected file (the frame's size, then its pixels worked out on the CPU); WINDOW_X and WINDOW_Y are where the test says the
# window is. Exit 0 when no byte is more than 2 off and the average is under 0.1 (the tolerances of the offscreen cases).
# (docs/vulkan.md, step V4)
import struct,sys
shot,expected,x0,y0=sys.argv[1],sys.argv[2],int(sys.argv[3]),int(sys.argv[4])
d=open(shot,'rb').read()
h=struct.unpack('>25I',d[:100])
width,height,order,bpp,bpl=h[4],h[5],h[7],h[11],h[12]
off=len(d)-bpl*height
step=bpp//8
print('screen %dx%d, %d bits a pixel, %d bytes a row, byte order %d'%(width,height,bpp,bpl,order))
e=open(expected,'rb')
w,hh=map(int,e.readline().split())
exp=e.read()
worst=0;over=0;total=0;sumd=0
for y in range(hh):
    for x in range(w):
        o=off+(y0+y)*bpl+(x0+x)*step
        b,g,r=d[o],d[o+1],d[o+2]
        p=(y*w+x)*4
        for a,c in ((r,exp[p]),(g,exp[p+1]),(b,exp[p+2])):
            dd=abs(a-c);worst=max(worst,dd);sumd+=dd;total+=1
            if dd>2:over+=1
print('window pixels %dx%d at %d,%d: largest difference %d, mean %.4f, bytes over 2: %d'%(w,hh,x0,y0,worst,sumd/total,over))
sys.exit(0 if over==0 and sumd/total<0.1 else 1)
