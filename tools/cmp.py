import sys
def pcm(p): d=open(p,'rb').read(); i=d.find(b'data'); return d[i+8:]
ref=sys.argv[1]
a=pcm(ref)
for other in sys.argv[2:]:
    b=pcm(other)
    probe=a[len(a)//2:len(a)//2+4096]
    j=b.find(probe)
    if j<0: print(f"  vs {other}: NOT found (different audio)"); continue
    shift=j-len(a)//2  # bytes; b = a shifted by `shift`
    s,e=max(0,-shift),min(len(a),len(b)-shift)
    same=a[s:e]==b[s+shift:e+shift]
    print(f"  vs {other}: offset {shift//4:+d} samples ({shift/176400:+.3f}s), overlap identical={same}")
