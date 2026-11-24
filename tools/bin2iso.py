import sys
src,dst=sys.argv[1],sys.argv[2]
with open(src,'rb') as f, open(dst,'wb') as o:
    # detect mode from sector 16 header
    f.seek(16*2352+15); mode=f.read(1)[0]
    off=16 if mode==1 else 24
    f.seek(0)
    while True:
        s=f.read(2352)
        if len(s)<2352: break
        o.write(s[off:off+2048])
print(src,'mode',mode)
