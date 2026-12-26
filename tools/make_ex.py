# Draws the EX of the title menu (our own lettering, in the logo's colours) and prints it as src/ex_logo.h has it.
import sys
import numpy as np
from PIL import Image, ImageDraw
W,H,S=88,56,8
def poly(d,pts): d.polygon([(x*S,y*S) for x,y in pts],fill=255)
def draw():
    m=Image.new('L',(W*S,H*S)); d=ImageDraw.Draw(m)
    # E: a spine and three strokes with torn ends
    poly(d,[(13,11),(24,8),(17,44),(18,49),(14,47),(12,52),(9,48),(5,50)])
    poly(d,[(5,17),(9,11),(20,6.5),(40,3),(47,.5),(43,4.5),(46,5),(38,10),(22,14),(11,16)])
    poly(d,[(12,28),(22,24),(35,20.5),(40,19.5),(36,23),(38,24),(31,28),(19,31),(12,32)])
    poly(d,[(3,49),(9,42),(20,41),(34,36.5),(42,32.5),(38,37.5),(42,37.5),(33,44),(20,48.5),(10,50),(5,53)])
    # X: a heavy stroke down, a long one up that leaves the box
    poly(d,[(44,9),(52,6),(56,7),(61,20),(68,35),(75,45),(83,51),(74,50.5),(70,53),(66,49),(61,50),(55,36),(49,20),(46,13),(42,14)])
    poly(d,[(85,.5),(80,6),(83,6.5),(70,17),(60,29),(50,42),(43,53),(43.5,48),(38,54.5),(36,54),(41,45),(50,31),(61,17),(72,7)])
    return np.array(m.resize((W,H),Image.BOX))>127
A=draw(); out=np.zeros((H+3,W+3),int)
for dy,dx in((1,1),(2,2),(3,3),(2,3)): 
    sub=out[dy:dy+H,dx:dx+W]; sub[A[:H,:W]]=13
grad=[1,2,3,4,5,6,7,8,9,10,11]; B=np.array([[0,8,2,10],[12,4,14,6],[3,11,1,9],[15,7,13,5]])/16
for y in range(H):
    for x in range(W):
        if A[y,x]: v=(y+x*-.08+5)/(H-4)*10.4; out[y,x]=grad[int(np.clip(v+B[y%4,x%4]*.9-.2,0,10))]
f = out.flatten(); r = []; i = 0
while i < len(f):
    j = i
    while j < len(f) and f[j] == f[i] and j - i < 255: j += 1
    r += [j - i, int(f[i])]; i = j
print('/* %d x %d */' % (out.shape[1], out.shape[0]))
for k in range(0, len(r), 40): print('    ' + ','.join(map(str, r[k:k + 40])) + ',')
