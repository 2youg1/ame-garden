#!/usr/bin/env python3
"""Render stereo weather, independently of the privately supplied score.

For the pavilion take, sound sources are the contact events of the visual
simulation, at their actual times, locations and kinetic energies. Elsewhere
the score of weather is a stochastic sound design, with selected sync points
from the physical clocks. No recorded rain, samples or music are embedded.
"""
from __future__ import annotations

from argparse import ArgumentParser
from pathlib import Path
import math
import struct
import subprocess as sp
import sys

import numpy as np
from scipy import signal

from timeline import CUTS, FPS, TAKES

RATE = 44100
F32 = np.float32
SEC = np.array(CUTS, dtype=float) / FPS
AIR = 343.0
HEAD = .174
EVENT = np.dtype([
    ("time", "<f4"), ("source", "<f4", 3), ("listener", "<f4", 3), ("right", "<f4", 3),
    ("radius", "<f4"), ("speed", "<f4"), ("ml", "<f4"),
    ("id", "<u4"), ("kind", "<u4"), ("path", "<u4"), ("surface", "<u4")])
SOIL, LEAF, ROOF, STONE, WOOD, POND = range(6)
MATERIALS = ("soil", "leaf", "copper", "tile", "wood", "pond")
# Mean energy of the rain and wind, in dBFS. The stillness between the
# last summer drops and winter is audible even in the isolated effects.
WET = (-39, -44, -46, -39, -35.7, -38, -34, -33, -36, -39, -40, -28.6,
       -31.6, -34.4, -33, -38, -41, -43, -45, -48, -43, -112, -112, -52)
WIND = (-49, -51, -54, -50, -44, -46, -44, -43, -44, -49, -48, -40, -41,
        -45, -43, -48, -43, -46, -49, -51, -43, -49, -47, -52)
SCENE = ((LEAF, POND), (LEAF,), (POND,), (SOIL, STONE, POND), (LEAF, SOIL, POND),
         (LEAF, POND), (STONE, ROOF, SOIL), (), (LEAF, POND), (POND,), (POND,),
         (ROOF, LEAF, POND), (ROOF, WOOD, POND), (LEAF, POND), (STONE, POND),
         (POND,), (LEAF,), (LEAF, POND), (WOOD, ROOF), (LEAF, POND),
         (LEAF, ROOF, POND), (), (), (LEAF, POND))
# Only foreground accents are time-stretched with the on-screen action.
# Seconds are local to a take. Offset/pan/relative peak are editorial.
CONTACTS = (
    (2, 52 / FPS, POND, .035, -28.6, 2.22),
    (3, 27 / FPS, POND, -.24, -26.1, 1.35),
    (5, .827, LEAF, -.33, -31.5, 1.71),
    (5, 3.77, LEAF, .17, -31.7, 1.86),
    (10, 3.82, POND, -.018, -26.4, 1.72),
)


def frames(seconds):
    return round(seconds * RATE)


def db(amplitude):
    return float(20 * np.log10(max(1e-12, float(amplitude))))


def power(level):
    return 10 ** (level / 20)


def rms(x):
    return np.sqrt(np.mean(np.square(x), dtype=np.float64))


def normalise(x, goal=1.):
    return (x * (goal / max(1.e-10, rms(x)))).astype(F32)


def field(path):
    with path.open('rb') as src:
        header = src.read(32)
    ident, version, take, fps, length, count, step = struct.unpack('<8s6I', header)
    if ((ident, version, take, fps, length) != (b'AMEFIELD', 1, 7, FPS, CUTS[8]-CUTS[7])
            or step != EVENT.itemsize or not 0 < count < 12_000_000
            or path.stat().st_size != 32 + step * count):
        raise ValueError("Wrong edition of the pavilion contact field")
    rows = np.memmap(path, dtype=EVENT, offset=32, mode='r')
    if (not np.isfinite(rows.view('<f4').reshape(-1, step//4)[:, :13]).all() or
            np.any(rows['surface'] > POND) or rows['time'].min() < 0 or
            rows['time'].max() > length / fps or np.any(np.diff(rows['time']) < 0) or
            np.any(rows['radius'] <= 0) or np.any(rows['speed'] < 0)):
        raise ValueError("Invalid rain event")
    return rows


def band(x, low, high, order=2):
    sos = signal.butter(order, [low, high], 'bandpass', fs=RATE, output='sos').astype(F32)
    return signal.sosfilt(sos, x, axis=0)


def struck(material, radius, rng, accent=False):
    """A low-Q contact transient followed by damped structural modes.

    radius is the radius of the rain drop in millimetres. The cavity
    entrained in a liquid impact is much smaller than the incident drop.
    A ring of different size/frequency is selected per energy band.
    """
    t = np.arange(frames(.184 if accent else .053), dtype=float)/RATE
    r = min(2.94, max(.39, radius))
    # Separate the compact impact from longer resonance / leaf flexure.
    center = (1470, 2990, 2220, 3710, 1700, 2290)[material] * (1.31/r)**.33
    decay = (360, 472, 236, 380, 341, 318)[material] * (1.28/r)**.38
    attack = 1. - np.exp(-t*19400)
    noise = rng.standard_normal(t.size).astype(F32)
    noise = normalise(band(noise, center*.24, min(13600., center*2.38)))
    sample = (.63*noise + .46*np.sin(2*math.pi*center*t)) * np.exp(-t*decay)
    pitch = rng.uniform(.81, 1.26)
    modes = (
        ((415, 283, .78), (832, 317, .31)),
        ((704, 246, .43), (1715, 275, .43), (3364, 428, .18)),
        ((330, 85, .163), (761, 112, .159), (1323, 102, .213), (2364, 142, .177)),
        ((1486, 309, .44), (3237, 438, .217)),
        ((464, 116, .31), (987, 183, .31), (1725, 197, .29)),
        ((338, 133, .251), (672, 213, .44), (1183, 234, .24)),
    )
    for freq, damping, amp in modes[material]:
        omega = math.tau*freq*pitch*rng.uniform(.883, 1.141)
        sample += amp*np.exp(-t*damping)*np.sin(omega*t)
    if material == POND:
        # Minnaert resonance, air in fresh water. A very short chirp as
        # the bubble contracts. Skip most small or glancing collisions.
        if accent or (r > .74 and rng.random() < .46):
            a = min(.0028, max(.00025, .001*r*rng.uniform(.273, .516)))
            f = math.sqrt(3*1.4*101325/998.2)/(math.tau*a)
            if accent:
                f *= .61
            q = np.maximum(0, t - rng.uniform(.0026,.0087))
            phase = math.tau*f*q*(1+.113*(1-np.exp(-q*108)))
            sample += (.71 if accent else .269)*np.sin(phase)*np.exp(-q*(71+.031*f))*(1-np.exp(-q*3900))
    if accent:
        # More scale for the few slow-motion transients. Keep the noise
        # short. Let the resonance open after the initial displacement.
        body = 218 if material == LEAF else 176
        sample += .189*np.exp(-t*35)*np.sin(math.tau*body*t*(1+.37*np.exp(-t*168)))
    sample *= attack
    sample[-84:] *= np.linspace(1, 0, 84)
    return np.asarray(sample/(np.linalg.norm(sample)+1.e-9), dtype=F32)


def packets(times, position, radius, speed, material, size, rng, real=False):
    """Propagate with interaural delay, inverse distance and head shadow."""
    distance, pan = position
    spread = np.clip(pan, -.997, .997)
    ms = np.maximum(radius, .13)
    kinetic = np.sqrt(np.minimum(36., (ms/1.41)**3 * (speed/5.566)**2))
    value = kinetic / np.sqrt(1.16+distance*distance)
    value *= rng.choice(np.array([-1., 1.],dtype=F32), size=ms.shape)
    arrivals = (times+distance/AIR)*RATE
    # Each bank gets a slightly different transfer function, even at equal
    # size. We only convolve nonempty trains, all impulses use sub-samples.
    amount = 12 if real else 6
    ix = np.clip(((ms-.374)/2.235+.091*rng.standard_normal(len(ms)))*amount,0,amount-1).astype(int)
    out = np.zeros((size,2), dtype=F32)
    for k in range(amount):
        mask = ix == k
        if not mask.any():
            continue
        pan = spread[mask]
        impulse = struck(material, np.median(ms[mask]), rng)
        for ch, ear in enumerate((-1, 1)):
            left = pan*ear
            u = arrivals[mask] - left*(RATE*.5*HEAD/AIR)
            v = value[mask]*np.sqrt(1+.571*left)*np.exp(-.117*np.maximum(0,-left))
            pos = np.floor(u).astype(int)
            valid = (pos >= 0) & (pos+1 < size)
            frac = (u[valid] - pos[valid]).astype(F32)
            tap = np.zeros(size, dtype=F32)
            np.add.at(tap, pos[valid], v[valid]*(1-frac))
            np.add.at(tap, pos[valid]+1, v[valid]*frac)
            out[:,ch] += signal.oaconvolve(tap, impulse)[:size]
    return out


def pavilion(events, size, rng):
    out = np.zeros((size,2), dtype=F32)
    # Efficiency factors represent the loss to soft tissue, ground and
    # damping of the cavity above the rafters. No normalization per event.
    efficiency = (.495, .197, 2.11, .96, .779, .81)
    for m in range(6):
        e = events[events['surface']==m]
        if not len(e):
            continue
        v = e['source']-e['listener']
        distance = np.maximum(.1,np.linalg.norm(v,axis=1))
        pan = np.sum(e['right']*v,axis=1)/distance
        out += packets(e['time'], (distance,pan), e['radius']*1000,
                       e['speed'], m, size, rng, True)*efficiency[m]
    return out


def shower(take, size, rng):
    out = np.zeros((size,2), dtype=F32)
    for m in SCENE[take]:
        # Shot-specific Poisson flux. Distant diffuse arrivals are in
        # airbed(). These are the resolved, individually audible drops.
        base = (1923, 2960, 301, 923, 292, 1233)[m]
        density = np.clip(power(WET[take]+38), .16, 2.11)
        count = rng.poisson(base*density*size/RATE)
        times = rng.uniform(0,size/RATE,count)
        distance = .832+rng.random(count)**.71*10.72
        pan = np.sin(rng.uniform(-1.487,1.487,count))
        radii = .437+1.91*rng.random(count)**2.23
        speed = 9.65-10.3*np.exp(-1.2*radii)
        part = packets(times,(distance,pan),radii,speed,m,size,rng)
        out += normalise(part, (.77,.86,.52,.84,.48,.87)[m])
    return out


def airbed(size, seed, wind):
    rng = np.random.default_rng(seed)
    stereo = np.zeros((size,2),dtype=F32)
    if wind:
        bands = [(54,221,.41,.71),(142,558,.919,.44),(490,1217,.33,.36),(1193,2780,.104,.23)]
    else:
        bands = [(139,418,.381,.69),(372,1483,.831,.436),(1400,4110,.55,.223),(3980,8630,.241,.078)]
    for lo,hi,gain,common in bands:
        source = rng.standard_normal((size,2),dtype=F32)
        x = normalise(band(source,lo,hi))
        t = np.arange(0,size,max(1,round(RATE*rng.uniform(.19,1.89))))
        envelope = np.interp(np.arange(size),t,rng.normal(1,.118,len(t))).astype(F32)
        stereo += ((1-common)*x + common*x.mean(axis=1)[:,None])*gain*envelope[:,None]
    return normalise(stereo)


def room(x, rng):
    # Sparse returns from the pond and the eaves, and a short, diffuse
    # tail. Cross the late response between the two channels.
    size = frames(.261)
    time = np.arange(size)/RATE
    tail = rng.standard_normal((size,2)).astype(F32)*np.exp(-time[:,None]*24)
    mask = np.arange(size) < frames(.021)
    tail[mask] = 0
    tail = band(tail,140,4938)
    tail *= .223/max(1.e-9, np.linalg.norm(tail))
    for t,v in [(.0076,.13),(.0171,-.097),(.0473,.061)]:
        tail[frames(t),0] += v
        tail[frames(t+.00069),1] += v
    for j in range(2):
        x[:,j] += signal.oaconvolve(x[:,1-j],tail[:,j].astype(F32))[:len(x)]
    return x


def envelope(levels,size):
    # Half-cosine join, with the distant bed beginning a little before the
    # visual cut, like a sound bridge. The snow cut is much shorter.
    y = np.zeros(size,dtype=F32)
    for i in range(TAKES):
        start = frames(SEC[i])
        end = min(size,frames(SEC[i+1]))
        y[start:end] = power(levels[i])
        if i:
            width = frames(.243 if i==21 else .824)
            a = start-width
            b = start+int(width*.71)
            u = .5-.5*np.cos(np.linspace(0,math.pi,b-a))
            y[a:b] = power(levels[i-1])*(1-u)+power(levels[i])*u
    return y


def effects(events, seed=37):
    if TAKES != 24:
        raise ValueError('Weather score expects the 24-take assembly')
    size = frames(SEC[-1])
    result = np.zeros((size,2), dtype=F32)
    rng = np.random.default_rng(seed)
    for i in range(TAKES):
        if not SCENE[i] and i!=7:
            continue
        first = frames(SEC[i])
        last = frames(SEC[i+1])
        n = last-first
        if i==7:
            dry = pavilion(events,n,rng)
        else:
            dry = shower(i,n,rng)
        if not np.isfinite(dry).all() or rms(dry)<1.e-8:
            raise ValueError(f'No sound from shot {i}')
        width = frames(.128 if i in (7,20) else .304)
        fade = np.sin(np.linspace(0,math.pi*.5,width)).astype(F32)
        dry[:width] *= fade[:,None]
        dry[-width:] *= fade[::-1,None]
        result[first:last] = normalise(dry,.79)
    result = room(result, rng)
    result += airbed(size,seed+183,False)*.648
    result *= envelope(WET,size)[:,None]
    result += airbed(size,seed+269,True)*envelope(WIND,size)[:,None]
    for i,t,m,pan,level,r in CONTACTS:
        sound = struck(m,r,rng,True)
        k = frames(SEC[i]+t)
        sound *= power(level)/np.max(np.abs(sound))
        result[k:k+len(sound)] += sound[:,None]*np.sqrt([1-pan,1+pan])
    # A little headroom for the transients of the original music. Do not
    # clamp, normalise or compress individual notes of the supplied cue.
    result = band(result,62,10300)
    lead = frames(.64)
    tail = frames(4.21)
    result[:lead] *= (.5-.5*np.cos(np.linspace(0,math.pi,lead)))[:,None]
    result[-tail:] *= (.5+.5*np.cos(np.linspace(0,math.pi,tail)))[:,None]
    return result


def read(path):
    raw = sp.check_output(['ffmpeg','-v','error','-nostdin','-i',str(path),
                           '-map','0:a:0','-ar',str(RATE),'-ac','2','-f','f32le','-'])
    x = np.frombuffer(raw, dtype='<f4').reshape(-1,2)
    if abs(len(x)-frames(SEC[-1])) > RATE//FPS:
        raise ValueError('Track must be synchronized to the whole edit')
    return x


def write(path, x):
    path.parent.mkdir(parents=True, exist_ok=True)
    peak = float(np.max(np.abs(x)))
    if not np.isfinite(peak) or peak>=1:
        raise ValueError("PCM overrange or nonfinite")
    sp.run(['ffmpeg','-v','error','-nostdin','-y','-f','f32le','-ac','2','-ar',str(RATE),
            '-i','-','-c:a','pcm_s24le','-map_metadata','-1','-f','wav',str(path)],
           input=x.astype('<f4',copy=False).tobytes(),check=True)
    print(f"{path.name}  {len(x)} samples, RMS {db(rms(x)):.2f}, peak {db(peak):.2f} dBFS")


def main():
    p = ArgumentParser(description=__doc__)
    p.add_argument('--events',type=Path,required=True)
    p.add_argument('--stem',type=Path,required=True)
    p.add_argument('--music',type=Path)
    p.add_argument('--mix',type=Path)
    p.add_argument('--level',type=float,default=0)
    p.add_argument('--seed',type=int,default=37)
    a = p.parse_args()
    if bool(a.mix)!=bool(a.music):
        p.error('Use --music and --mix together')
    if not -25<=a.level<=12:
        p.error('Level must be within -25 to +12 dB')
    targets = [path.resolve() for path in (a.events,a.stem,a.music,a.mix) if path]
    if len(targets)!=len(set(targets)):
        p.error("Choose distinct input and output files")
    events = field(a.events)
    print(f"Source contacts {len(events)}, groups", dict(zip(MATERIALS, np.bincount(events['surface']).tolist())),flush=True)
    stem = effects(events, a.seed)
    write(a.stem, stem)
    if a.music:
        music = read(a.music)
        mix = music.copy()
        n = min(len(mix),len(stem))
        mix[:n] += stem[:n]*power(a.level)
        peak = max(np.max(np.abs(mix)),1.e-8)
        gain = min(1.,power(-1.63)/peak)
        print(f"Constant gain for music and effects {db(gain):.3f} dB")
        write(a.mix,mix*gain)


if __name__ == '__main__':
    main()
