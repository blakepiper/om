#!/usr/bin/env python3
"""Measure om process CPU and ANSI bytes through a drained pseudo-terminal.
Does not measure the terminal emulator's rendering work."""
import argparse
import errno
import fcntl
import os
import pty
import resource
import select
import struct
import subprocess
import termios
import time

def run(binary, mode, fps, seconds, width, height, stats=False):
    master, slave = pty.openpty()
    fcntl.ioctl(slave, termios.TIOCSWINSZ, struct.pack("HHHH",height,width,0,0))
    args=[binary,"--mode",mode,"--palette","jade","--seed","42",
          "--fps",str(fps),"--duration",str(seconds),"--no-mantra"]
    if stats:
        args.append("--stats")
    before=resource.getrusage(resource.RUSAGE_CHILDREN)
    start=time.monotonic()
    count=frames=0
    tail=b""
    child=None
    try:
        child=subprocess.Popen(args,stdin=slave,stdout=slave,stderr=slave,
                               env={**os.environ,"TERM":"xterm-256color","COLORTERM":"truecolor"})
        os.close(slave)
        slave=None
        while time.monotonic()-start<seconds+10:
            if not select.select([master],[],[],.1)[0]:
                if child.poll() is not None:
                    break
                continue
            try:
                data=os.read(master,65536)
            except OSError as e:
                if e.errno==errno.EIO:
                    break
                raise
            if not data:
                break
            count+=len(data)
            marker=b"\x1b[?2026l"
            combined=tail+data
            frames+=combined.count(marker)
            # Only retain a possible incomplete marker, not a completed one.
            tail=b""
            for n in range(1,len(marker)):
                if combined.endswith(marker[:n]):
                    tail=marker[:n]
            if b"\x1b]11;?\x1b\\" in data:
                os.write(master,b"\x1b]11;rgb:0000/0000/0000\x1b\\")
        if child.wait(timeout=2)!=0:
            raise RuntimeError("om exited unsuccessfully")
    finally:
        if child is not None and child.poll() is None:
            child.kill()
            child.wait()
        os.close(master)
        if slave is not None:
            os.close(slave)
    wall=time.monotonic()-start
    after=resource.getrusage(resource.RUSAGE_CHILDREN)
    cpu=after.ru_utime+after.ru_stime-before.ru_utime-before.ru_stime
    return 100*cpu/wall,count/wall,max(0,frames-1)/wall

def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument("binary",nargs="+",help="precompiled binaries, e.g. old and new")
    p.add_argument("--seconds",type=float,default=8)
    p.add_argument("--width",type=int,default=120)
    p.add_argument("--height",type=int,default=40)
    p.add_argument("--fps",type=int,nargs="+",default=[15,30,60])
    p.add_argument("--mode",nargs="+",default=["rain","river","lotus","galaxy","cycle"])
    p.add_argument("--stats",action="store_true",help="only for binaries supporting --stats")
    a=p.parse_args()
    print(f"{'binary':24} {'mode':10} {'target':>6} {'CPU %':>8} {'KiB/s':>9} {'frames/s':>9}",flush=True)
    for binary in a.binary:
        for mode in a.mode:
            for fps in a.fps:
                cpu,rate,frames=run(binary,mode,fps,a.seconds,a.width,a.height,a.stats)
                print(f"{binary:24} {mode:10} {fps:6} {cpu:8.2f} {rate/1024:9.1f} {frames:9.1f}",flush=True)

if __name__=="__main__":
    main()
