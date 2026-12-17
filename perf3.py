#!/usr/bin/env python3
# perf3.py ROMDIR GAME... : speed in CPU time (user+system, less sensitive to the load of the machine than the
# wall clock), frames 1500-4500 of attract mode (run of 4500 frames minus run of 1500, so without loading),
# for each core build in SOS (name=path,...) and for MAME 0.264 (-video none -sound none, seconds 25-76).
# Prints the % of real time, best of REPS interleaved runs.
import os, subprocess, sys, resource
romdir = sys.argv[1]; games = sys.argv[2:]
sos = [x.split('=') for x in os.environ.get('SOS', 'core=/home/claude/mame2003-plus-libretro/mame2003_plus_libretro.so').split(',')]
reps = int(os.environ.get('REPS', '3'))
OPT = "mame2003-plus_sample_rate=48000;mame2003-plus_skip_disclaimer=enabled;mame2003-plus_skip_warnings=enabled"
def cpu(cmd, cwd=None):
    r0 = resource.getrusage(resource.RUSAGE_CHILDREN)
    subprocess.run(cmd, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL, cwd=cwd)
    r1 = resource.getrusage(resource.RUSAGE_CHILDREN)
    return (r1.ru_utime + r1.ru_stime) - (r0.ru_utime + r0.ru_stime)
def core(so, g, n):
    os.makedirs('/tmp/perf/' + g, exist_ok=True)
    return cpu(['/home/claude/work/tools/run2', so, '%s/%s.zip' % (romdir, g), '/tmp/csys/' + g, str(n), '/tmp/perf/' + g, OPT, '', ''])
def mame(g, secs):
    return cpu(['/usr/games/mame', g, '-rompath', romdir, '-nvram_directory', '/tmp/mnv/perf', '-cfg_directory', '/tmp/mnv/perf/cfg',
                '-video', 'none', '-sound', 'none', '-nothrottle', '-str', str(secs), '-skip_gameinfo'], cwd='/home/claude/work/mame')
for g in games:
    best = {}
    fps = 59.08
    for i in range(reps):
        for name, so in sos:
            d = core(so, g, 4500) - core(so, g, 1500)
            best[name] = max(best.get(name, 0), 3000 / fps / d * 100)
        if not os.environ.get('NOMAME'):
            d = mame(g, 76) - mame(g, 25)
            best['mame'] = max(best.get('mame', 0), 51 / d * 100)
    print(g, ' '.join('%s %d%%' % (k, v) for k, v in best.items()), flush=True)
