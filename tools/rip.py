# usage: rip.py <cue> <outdir>  -> pipes each AUDIO track's raw PCM into ffmpeg as WAV
import re,sys,os,subprocess
cue,out=sys.argv[1],sys.argv[2]; base=os.path.dirname(cue); os.makedirs(out,exist_ok=True)
tracks=[];fname=None
for l in open(cue,errors='replace'):
    m=re.match(r'\s*FILE "(.+)"',l)
    if m: fname=m.group(1); continue
    m=re.match(r'\s*TRACK (\d+) (\S+)',l)
    if m: tracks.append(dict(n=int(m.group(1)),type=m.group(2),file=fname)); continue
    m=re.match(r'\s*INDEX 01 (\d+):(\d+):(\d+)',l)
    if m: a,b,c=map(int,m.groups()); tracks[-1]['start']=((a*60+b)*75+c)*2352
for i,t in enumerate(tracks):
    if t['type']!='AUDIO': continue
    p=os.path.join(base,t['file'])
    nxt=tracks[i+1] if i+1<len(tracks) else None
    end=nxt['start'] if nxt and nxt['file']==t['file'] else os.path.getsize(p)
    o=os.path.join(out,f"Track {t['n']:02d}.wav")
    with open(p,'rb') as f:
        f.seek(t['start']); data=f.read(end-t['start'])
    subprocess.run(['ffmpeg','-v','error','-y','-f','s16le','-ar','44100','-ac','2','-i','-',o],input=data,check=True)
    print(o, round(len(data)/176400,1),'s')
