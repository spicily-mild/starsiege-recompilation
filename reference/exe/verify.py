"""Check the reference executables, and a built one against them.

    python3 reference/exe/verify.py [--version 1003|1004] [--target ssp|dynamix] [BUILT.exe]

1. Every file in SHA256SUMS has its hash.
2. Each Starsiege Players (SSP) build differs from Dynamix's release of the same version only where
   Dynamix's import name `wglGetDefaultProcAddress` became `glGetTexLevelParameteriv`, and in nothing
   else (README.md here says why).
3. With BUILT: it is the target byte for byte, Starsiege_1003_ssp.exe (the default) or, with
   `--target dynamix`, Starsiege_1003_dynamix.exe (a build with -DSTARSIEGE_DYNAMIX); with
   `--version 1004` the 1.004 file of that target (`ssm --build 1004`). If not, it says which of
   the other targets it is, if any.

Exit status 0 when every check holds."""
import hashlib
import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
VERSIONS = ("1003", "1004")
TARGETS = ("ssp", "dynamix")


def target_file(version, target):
    return "Starsiege_%s_%s.exe" % (version, target)


DYNAMIX_NAME, SSP_NAME = b"wglGetDefaultProcAddress", b"glGetTexLevelParameteriv"
PAIRS = [("Starsiege_1003_dynamix.exe", "Starsiege_1003_ssp.exe"),
         ("Starsiege_1004_dynamix.exe", "Starsiege_1004_ssp.exe")]


def read(name):
    with open(name if os.path.isabs(name) else os.path.join(HERE, name), "rb") as f:
        return f.read()


def diff_runs(a, b):
    """The runs of differing bytes, as (start, end) offsets; None when the sizes differ."""
    if len(a) != len(b):
        return None
    runs, start = [], None
    for i in range(len(a)):
        if a[i] != b[i]:
            if start is None:
                start = i
        elif start is not None:
            runs.append((start, i))
            start = None
    if start is not None:
        runs.append((start, len(a)))
    return runs


def only_the_edit(dynamix, ssp):
    """True when every differing run lies inside a place where Dynamix's has DYNAMIX_NAME and SSP has
    SSP_NAME (both NUL-terminated, at the same offset), and there is at least one such run."""
    runs = diff_runs(dynamix, ssp)
    if not runs:
        return False, "sizes differ" if runs is None else "identical"
    n = len(DYNAMIX_NAME) + 1
    for s, e in runs:
        at = dynamix.rfind(DYNAMIX_NAME + b"\0", max(0, e - n), s + n)    # the name that holds [s, e)
        if at < 0 or at > s or e > at + n or ssp[at:at + n] != SSP_NAME + b"\0":
            return False, "difference at 0x%x..0x%x is not the import-name edit" % (s, e)
    return True, "%d differing bytes, the import-name edit only" % sum(e - s for s, e in runs)


def main():
    args = sys.argv[1:]
    version, target = "1003", "ssp"
    while args[:1] in (["--target"], ["--version"]):
        allowed = TARGETS if args[0] == "--target" else VERSIONS
        if len(args) < 2 or args[1] not in allowed:
            print("verify: %s takes one of %s" % (args[0], ", ".join(allowed)))
            return 2
        if args[0] == "--target":
            target = args[1]
        else:
            version = args[1]
        args = args[2:]
    ok = True
    for line in open(os.path.join(HERE, "SHA256SUMS")):
        want, name = line.split()
        got = hashlib.sha256(read(name)).hexdigest()
        good = got == want
        ok &= good
        print("%-28s %s" % (name, "sha256 ok" if good else "sha256 MISMATCH: %s" % got))
    for dynamix, ssp in PAIRS:
        good, why = only_the_edit(read(dynamix), read(ssp))
        ok &= good
        print("%s against %s: %s" % (ssp, dynamix, why))
    if args:
        want = target_file(version, target)
        built = read(os.path.abspath(args[0]))
        same = built == read(want)
        ok &= same
        print("built %s: %s" % (args[0], "identical to %s" % want if same else "DIFFERS from %s" % want))
        if not same:
            for v, other in ((v, o) for v in VERSIONS for o in TARGETS):
                name = target_file(v, other)
                if (v, other) != (version, target) and built == read(name):
                    print("  it is %s: another target (--version %s --target %s: %s, -DSTARSIEGE_DYNAMIX %s)"
                          % (name, v, other, "the default build" if v == VERSIONS[0] else "ssm --build %s" % v,
                             "set" if other == "dynamix" else "not set"))
                    break
            else:
                n = sum(1 for x, y in zip(built, read(want)) if x != y) + abs(len(built) - len(read(want)))
                print("  %d bytes differ (sizes %d, %d)" % (n, len(built), len(read(want))))
    print("verify:", "ok" if ok else "FAILED")
    return 0 if ok else 1


if __name__ == "__main__":
    sys.exit(main())
