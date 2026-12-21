"""sdump.py SRC OUT.log [extra flags]: compile SRC (-S, the project's flags) under the debugger and log every window the
Pentium scheduler (0x4259e4) sees: the decoded records (reads, writes, flags, latencies, bytes), the original's and
the new schedule's cost, whether it changed, and the chosen order."""
import os, sys, copy
sys.path.insert(0, os.getcwd())
from ssm import config, alloc

G = r"""
set $proc = 0
break *0x40618e
commands
silent
set $proc = $proc + 1
printf "P %d\n", $proc
if WANT > 0
  if $proc == WANT
    enable 2 3 4
  else
    disable 2 3 4
  end
end
continue
end
break *0x4259e4
commands
silent
printf "W %x %x dd0=%d dcc=%d\n", $eax, $edx, *(int*)0x4a0dd0, *(int*)0x4a0dcc
continue
end
break *0x425a3f
commands
silent
set $n = $ebx
printf "D %d %d %08x\n", $n, *(int*)($esp+8), *(unsigned int*)(0x4a0dd4 + $n*0x164 + 4)
set $k = 0
while $k < $n
  set $e = 0x4a0dd4 + $k*0x164
  printf "I %d %04x %04x %08x %d %d %d %08x %08x %08x %08x\n", $k, *(unsigned short*)$e, *(unsigned short*)($e+2), *(unsigned int*)($e+4), *(signed char*)($e+8), *(signed char*)($e+9), *(unsigned char*)($e+0x1a), *(unsigned int*)($e+0xa), *(unsigned int*)($e+0xe), *(unsigned int*)($e+0x12), *(unsigned int*)($e+0x16)
  set $k = $k + 1
end
continue
end
break *0x425bf1
commands
silent
set $n = *(int*)0x4b71d4
printf "S %d %d %d %d :", *(int*)($esp+0x2c), *(int*)($esp+0x44), **(int**)($esp+4), *(int*)($esp+0x28)
set $k = 0
while $k < $n
  printf " %d", *(unsigned char*)(0x4b71dc + $k)
  set $k = $k + 1
end
printf "\n"
set $k = 0
while $k < $n
  set $e = 0x4a0dd4 + $k*0x164
  printf "H %d %d\n", $k, *(int*)($e+0x160)
  set $k = $k + 1
end
continue
end
continue
"""

cfg = config.Config()
src, out = sys.argv[1], os.path.abspath(sys.argv[2])
c2 = copy.copy(cfg)
c2.flags = list(cfg.flags) + sys.argv[3:]
want = int(os.environ.get("WANT", "0"))
lines, prod, log = alloc.run(c2, src, alloc._prefix(cfg, 3), "-S", os.path.join(os.path.dirname(out), "sdumpdir"), G.replace("WANT", str(want)),
                             timeout=3000)
with open(out, "w") as f:
    f.write("\n".join(lines) + "\n")
print(len(lines), prod)
