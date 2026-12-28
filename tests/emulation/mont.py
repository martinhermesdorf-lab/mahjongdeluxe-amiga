import sys
from PIL import Image
fs=sys.argv[2:];W=640;H=480;a=Image.new('RGB',(W*3,H*((len(fs)+2)//3)),(90,0,90))
for i,f in enumerate(fs):
    im=Image.open(f);im.thumbnail((W-6,H-6));a.paste(im,(i%3*W,i//3*H))
a.save(sys.argv[1])
