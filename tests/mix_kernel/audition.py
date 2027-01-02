"""Original synthetic listening fixture. Run via audition.sh on Linux."""
from array import array
from math import sin, tau
from random import Random
from subprocess import run
import sys
import wave

RATE = 48000
BEAT = RATE // 2
rng = Random(184)
stems = array('f', [0]) * (4 * 25 * BEAT)


def gesture(mark, t):
    # Semitone displacement through normalized note time.
    return {'shake': 0.55 * sin(tau * 6 * t),
            'fall': -9 * max(0, (t-.6)/.4)**2,
            'doit': 7 * max(0, (t-.7)/.3)**2,
            'scoop': -3 * max(0, 1-5*t)**2,
            'turn': (0, 2, 0, -1, 0)[min(4, int(5*t))]}.get(mark, 0)


def strike(part, beat, duration, pitch, level, mark=''):
    start = round(beat*BEAT) + rng.randrange(0, 112)
    count = round(duration*BEAT)
    phase = 0
    for i in range(count):
        t = i/count
        phase += tau*440*2**((pitch-69+gesture(mark,t))/12)/RATE
        sound = sin(phase) + .27*sin(2*phase) + .12*sin(3*phase)
        if part == 1:
            sound = rng.uniform(-1,1) * (1-t)**4
        env = min(1, i/340, (count-i)/950) * (1-.42*t)
        stems[4*(start+i)+part] += level*env*sound


for visit in range(3):
    base = 8*visit
    for i, key in enumerate([38,45,48,47,43,46,45,37]):
        strike(0, base+i, .83, key, .34)
        strike(1, base+i, .23, 0, .26 if i%2 else .12)
        strike(1, base+i+2/3, .15, 0, .13)
    if visit in (0,2):
        for pos, key, length, mark in [(0,69,.5,'scoop'),(2/3,72,.29,''),
                (1,74,1.25,'shake'),(2+2/3,76,.3,''),(3,77,.85,'fall'),
                (4,74,.94,'turn'),(5+2/3,70,.29,''),(6,69,1.65,'doit')]:
            strike(2, base+pos, length, key, .24+.04*visit, mark)
    if visit in (1,2):
        for pos,key in [(0,53),(1+2/3,57),(2,60),(3,61),(4,58),(5,55),(6+2/3,52),(7,49)]:
            strike(3, base+pos, .28 if pos%1 else .62, key, .26)
for part,key in [(0,38),(2,74),(3,53)]:
    strike(part,24,.88,key,.26)
raw = run([sys.argv[1]], input=stems.tobytes(), stdout=-1, check=True).stdout
audio = array('f')
audio.frombytes(raw)
assert len(audio)==50*BEAT and .1 < max(map(abs,audio)) < .892
# Harder left on the first pass and harder right on the second.
for visit in range(3):
    block=audio[visit*16*BEAT:(visit+1)*16*BEAT]
    left,right=[sum(x*x for x in block[i::2]) for i in range(2)]
    assert [left>right, right>left, min(left,right)>0][visit]
pcm = array('h',(round(x*32767) for x in audio))
if sys.byteorder=='big':
    pcm.byteswap()
with wave.open(sys.argv[2],'wb') as out:
    out.setparams((2,2,RATE,0,'NONE',''))
    out.writeframes(pcm.tobytes())
