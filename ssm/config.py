"""Project configuration: one JSON file, found by walking up from the current directory."""
import hashlib
import json
import os

DEFAULT = "ssm.json"
# SSM_CONFIG names the config to read instead; SSM_BUILD which build of the game is the target (a key of
# ssm.json's `builds`; `ssm --build NAME` sets it): unset, the default build.


class Config:
    def __init__(self, path=None):
        path = path or os.environ.get("SSM_CONFIG") or self._find()
        self.path = os.path.abspath(path)
        self.root = os.path.dirname(self.path)
        with open(self.path) as f:
            c = json.load(f)
        # A build is another original measured from the same sources (`"builds": {"1004": {..}}`, chosen by
        # `ssm --build 1004` or SSM_BUILD): its keys replace the config's (`exe` is the build's own
        # original, under reference/exe), `flags+` is appended to `flags`
        # (-DSTARSIEGE_VERSION=1004), `order` names its link order.  Everything written per original is the
        # build's own: its state directory, its function starts, its link order, its scratch (below), and
        # its address markers in the sources, `//@1004 0xVA` (match.mark_for).  With no build chosen nothing
        # changes: the default build's markers are `//@ 0xVA`.
        self.build = os.environ.get("SSM_BUILD") or None
        if self.build:
            builds = c.get("builds", {})
            if self.build not in builds:
                raise SystemExit("ssm: no build %r in %s (builds: %s)" % (
                    self.build, os.path.basename(self.path), ", ".join(sorted(builds)) or "none"))
            b = dict(builds[self.build])
            more = b.pop("flags+", "")
            c.update(b)
            if more:
                c["flags"] = c["flags"] + " " + more
        self.raw = c
        x = lambda p: os.path.normpath(os.path.join(self.root, os.path.expanduser(p)))
        self.exe = x(c["exe"])
        self.src = x(c["src"])
        self.include = [x(os.path.join(c["src"], d)) for d in c["include"]]
        self.flags = c["flags"].split()
        # "file_flags": {FILE: "FLAGS"} (paths under src): flags for those files only, after `flags`.  A
        # build variant that one file tells apart (-DSTARSIEGE_DYNAMIX) then shares every other object.
        self.file_flags = {x(os.path.join(c["src"], k)): v.split() for k, v in c.get("file_flags", {}).items()}
        from . import match
        match.DEFINES = dict((f[2:].split("=", 1) + ["1"])[:2] for f in self.flags if f.startswith("-D"))   # which `#if` branch a `#line` pin sits in
        self.bc = x(c["bc"])
        from . import pe
        pe.IMPORT_LIB = os.path.join(self.bc, "LIB", "import32.lib")     # the names import thunks are called by
        self.wine_template = x(c["wine_template"])
        self.libs = [x(p) for p in c.get("libs", [])]
        self.exclude = c.get("exclude", [])
        # "after": {FILE: PRED} (paths under src): FILE is compiled in one bcc32 run after PRED (bcc.chain)
        self.after = {x(os.path.join(c["src"], k)): x(os.path.join(c["src"], v))
                      for k, v in c.get("after", {}).items()}
        self.state = x(c.get("state", "state"))
        self.functions = x(c["functions"]) if c.get("functions") else None     # original function starts, one per line
        self.kuna = x(c["kuna"]) if c.get("kuna") else None   # `kuna signatures`, for --flow only
        self.order = x(c.get("order", "link.order"))           # the original's module order, for `ssm link`
        from . import match
        match.mark_for(self.build)
        # scratch is per checkout: two worktrees of this repository must not share objects or wine prefixes
        suffix = "-" + self.build if self.build else ""        # a build's objects, prefixes and link are its own
        tag = hashlib.sha1(self.root.encode()).hexdigest()[:8] + suffix
        # a `work` the config gives names the default build's; another build's is `<work>-<build>`
        self.work = os.path.expanduser(
            c["work"].rstrip("/") + suffix if c.get("work") else "/dev/shm/ssm-%d/%s" % (os.getuid(), tag))
        self.obj = os.path.join(self.work, "obj")
        self.donor = None                         # (root, scratch) of the main checkout, when this is a worktree of it
        if not c.get("work"):
            main = self._main_checkout()
            if main and main != self.root:
                self.donor = (main, "/dev/shm/ssm-%d/%s" % (os.getuid(), hashlib.sha1(main.encode()).hexdigest()[:8] + suffix))

    def _main_checkout(self):
        """The checkout whose .git directory this worktree hangs off, or None."""
        g = os.path.join(self.root, ".git")
        if not os.path.isfile(g):
            return None
        try:
            with open(g) as f:
                d = f.read().split("gitdir:", 1)[1].strip()          # <main>/.git/worktrees/<name>
        except (OSError, IndexError):
            return None
        d = os.path.normpath(os.path.join(self.root, d))
        k = d.find(os.sep + ".git" + os.sep)
        return d[:k] if k > 0 else None

    @staticmethod
    def _find():
        d = os.getcwd()
        while True:
            p = os.path.join(d, DEFAULT)
            if os.path.exists(p):
                return p
            if d == "/":
                raise SystemExit("ssm: no %s found here or above (or set SSM_CONFIG)" % DEFAULT)
            d = os.path.dirname(d)

    def libdir(self, source):
        """Directory bcc32 runs in for a source: its library directory, so __FILE__ is `code\\x.cpp`
        exactly as in the shipped image."""
        rel = os.path.relpath(source, self.src).split(os.sep)
        for k in range(len(rel) - 1, 0, -1):
            if rel[k - 1].lower() == "code":
                return os.path.join(self.src, *rel[:k - 1])
        return os.path.dirname(source)

    def sources(self):
        out = []
        for root, dirs, names in os.walk(self.src):
            dirs.sort()
            for n in sorted(names):
                if n.lower().endswith(".cpp"):
                    p = os.path.join(root, n)
                    rel = os.path.relpath(p, self.src)
                    if not any(e in rel for e in self.exclude):
                        out.append(p)
        return out

    def flags_for(self, source):
        """The compiler flags for one source: `flags`, then its `file_flags`."""
        return self.flags + self.file_flags.get(os.path.normpath(os.path.abspath(source)), [])

    def obj_for(self, source):
        rel = os.path.relpath(os.path.abspath(source), self.src)
        return os.path.join(self.obj, os.path.splitext(rel)[0] + ".obj")
