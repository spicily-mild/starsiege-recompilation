"""pp.py FILE [clang args...]: run the port's clang flags on src/FILE with the extra args (e.g. -E), output to stdout."""
import sys, os, subprocess
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import build, shutil
cxx = shutil.which(build.DEF_CXX) or build.DEF_CXX
f = sys.argv[1]; src = os.path.join(build.SRC, f)
mode = 'objs' if '-S' in sys.argv or '-c' in sys.argv else 'check'
cmd = [cxx] + build.flags(cxx, build.DEF_OUT, mode, False) + sys.argv[2:] + [src]
sys.exit(subprocess.run(cmd, cwd=os.path.dirname(src)).returncode)
