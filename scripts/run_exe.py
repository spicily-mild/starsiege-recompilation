#!/usr/bin/env python3
"""Run one Starsiege image under wine and record what it does; compare runs.

    scripts/run_exe.py setup                         # once: the sandbox (a copy of the game, a wine prefix)
    scripts/run_exe.py images                        # ours.exe (the last `ssm link`) and nostamp.exe into it
    scripts/run_exe.py run LABEL EXE [--world] ..    # one run: out/LABEL/ (screenshots, console.txt, wine.log)
    scripts/run_exe.py compare LABEL_A LABEL_B       # console transcripts and screenshots, pixel by pixel

The sandbox is $SS_RUN_DIR (default /dev/shm/ssm-<uid>/run): game/ is a full copy of the directory
`ssm.json`'s `exe` sits in (the install is never run in or written to), prefix/ a win32 wine prefix of
its own with the game's registry key.  The game runs in a wine virtual desktop on an Xvfb of its own:
on a bare X root the ORIGINAL faults in SimCanvas::surfaceChanged (no mode switch, no surface), and with
`-s prefs.cs` it faults in SimWinConsolePlugin::endFrame under wine 8, so the scenario drives a client.
The game's telnet console needs the harness block in game/Scripts/autoexec.cs ($TelnetPort "4444",
$TelnetPassword "trace", Console::enable(true)).  The scenario (2026-12-09, from the old project's
serverBringUpRecipe): skip the intro, `exec("server.cs")` with the training1 mission, connect the client
to it (the waiting room), and with --world click JOIN GAME (the pointer slammed to the origin first:
the game's cursor is the pointer minus an offset) into the rendered world; then both object lists.
At the end this prefix's wineserver and the Xvfb started here are stopped; nothing is killed by name.
"""
import argparse, json, os, signal, socket, subprocess, sys, time

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
HERE = os.environ.get("SS_RUN_DIR", "/dev/shm/ssm-%d/run" % os.getuid())
GAME = os.path.join(HERE, "game")
PREFIX = os.path.join(HERE, "prefix")
DISP = ":181"


def env(debug="-all,+seh"):
    e = dict(os.environ)
    e.update({"WINEPREFIX": PREFIX, "WINEARCH": "win32", "WINEDEBUG": debug, "DISPLAY": DISP,
              "ALSA_CONFIG_PATH": os.path.join(HERE, "asound.conf")})
    return e


def game_procs(exe, session):
    """(pid, state, cpu ticks, threads) of the processes of our session whose name is the image's."""
    out = []
    want = exe[:15].lower()
    for p in os.listdir("/proc"):
        if not p.isdigit():
            continue
        try:
            with open("/proc/%s/stat" % p) as f:
                st = f.read()
            comm = st[st.index("(") + 1:st.rindex(")")]
            f = st.rsplit(")", 1)[1].split()
            if comm.lower() != want or int(f[3]) != session:
                continue
            out.append((int(p), f[0], int(f[11]) + int(f[12]), len(os.listdir("/proc/%s/task" % p))))
        except (OSError, ValueError):
            pass
    return sorted(out)


def console(port, cmds, wait=3.0):
    s = socket.create_connection(("127.0.0.1", port), timeout=8)
    s.settimeout(wait)

    def rd():
        b = b""
        try:
            while True:
                part = s.recv(65536)
                if not part:
                    break
                b += part
        except Exception:
            pass
        return b.decode("latin1", "replace")
    got = [("(greeting)", rd())]
    s.sendall(b"trace\r\n")
    got.append(("(password)", rd()))
    for c in cmds:
        s.sendall(c.encode() + b"\r\n")
        got.append((c, rd()))
    s.close()
    return got


def shot(path):
    r = subprocess.run(["import", "-display", DISP, "-window", "root", path], env=env(),
                       capture_output=True, timeout=30)
    return r.returncode == 0


def keys(names):
    e = env()
    wid = subprocess.run(["xdotool", "search", "--name", "Wine desktop"], env=e, capture_output=True,
                         text=True).stdout.split()
    if wid:
        subprocess.run(["xdotool", "windowfocus", wid[0]], env=e, capture_output=True)
    for k in names:
        subprocess.run(["xdotool", "key", k], env=e, capture_output=True)
        time.sleep(1.0)
    return bool(wid)


def cmd_run(argv):
    ap = argparse.ArgumentParser(prog="run_exe.py run")
    ap.add_argument("label")
    ap.add_argument("exe")
    ap.add_argument("--server", help="run as a dedicated server with this prefs script")
    ap.add_argument("--seconds", type=int, default=45)
    ap.add_argument("--cmd", action="append", default=[], help="console command, sent at --cmd-at")
    ap.add_argument("--cmd-at", type=int, default=25)
    ap.add_argument("--late-cmd", action="append", default=[], help="console command, sent at the end")
    ap.add_argument("--keys", default="Escape", help="comma list sent at t=12 (client only)")
    ap.add_argument("--shots", default="8,20,40")
    ap.add_argument("--port", type=int, default=4444)
    ap.add_argument("--click", action="append", default=[], help="T:X,Y  a left click at that second")
    ap.add_argument("--scenario", action="store_true", help="menu, local server with training1, join (the waiting room)")
    ap.add_argument("--world", action="store_true", help="--scenario, then JOIN GAME into the rendered world")
    a = ap.parse_args(argv)
    if a.scenario or a.world:
        a.keys, a.cmd_at = "Escape,Escape", 28
        a.cmd = SCENARIO
        if a.world:
            a.seconds, a.shots, a.click = 150, "70,95,120,145", ["75:397,448"]
            a.late_cmd = ['echo(getSimTime() > 0);', 'focusServer();', 'listObjects();', 'focusClient();', 'listObjects();']
        else:
            a.seconds, a.shots = 110, "9,24,70,100"
            a.late_cmd = ['echo(getSimTime() > 0);', 'focusServer();', 'echo(isObject(MissionGroup));', 'listObjects();']

    out = os.path.join(HERE, "out", a.label)
    os.makedirs(out, exist_ok=True)
    res = {"label": a.label, "exe": a.exe, "server": a.server, "events": []}
    t0 = time.time()

    def ev(what, **kw):
        kw.update(t=round(time.time() - t0, 1), what=what)
        res["events"].append(kw)
        print("%6.1f  %s  %s" % (kw["t"], what, {k: v for k, v in kw.items() if k not in ("t", "what")}))
        sys.stdout.flush()

    try:
        os.remove("/tmp/.X%s-lock" % DISP.lstrip(":"))
    except OSError:
        pass
    xvfb = subprocess.Popen(["Xvfb", DISP, "-screen", "0", "1024x768x24", "-ac"],
                            stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
    time.sleep(2)
    t0 = time.time()
    argv = ["wine", "explorer", "/desktop=ss%d,1024x768" % a.port, "./" + a.exe]
    if a.server:
        argv += ["-s", a.server]
    log = open(os.path.join(out, "wine.log"), "wb")
    game = subprocess.Popen(argv, cwd=GAME, env=env(), stdout=log, stderr=log, start_new_session=True)
    ev("launched", argv=argv)

    up = None
    keyed = sent = False
    shots = sorted(int(x) for x in a.shots.split(",") if x)
    transcript = []
    seen = False
    clicks = sorted((int(c.split(":")[0]), c.split(":")[1]) for c in a.click)
    try:
        while time.time() - t0 < a.seconds:
            time.sleep(1)
            t = time.time() - t0
            procs = game_procs(a.exe, game.pid)
            seen = seen or bool(procs)
            if up is None:
                try:
                    socket.create_connection(("127.0.0.1", a.port), timeout=1).close()
                    up = round(t, 1)
                    ev("console port open", procs=procs)
                except OSError:
                    pass
            if not a.server and not keyed and t >= 12:
                keyed = True
                ev("keys sent", keys=a.keys, desktop_found=keys([k for k in a.keys.split(",") if k]))
            if up is not None and a.cmd and not sent and t >= a.cmd_at:
                sent = True
                try:
                    got = console(a.port, a.cmd)
                    transcript += got
                    for c, o in got:
                        ev("console", cmd=c, bytes=len(o), lines=o.count("\n"))
                except Exception as e:
                    ev("console failed", error=str(e))
            if clicks and t >= clicks[0][0]:
                _, xy = clicks.pop(0)
                x, y = xy.split(",")
                e = env()
                for _ in range(4):                     # the game's cursor clamps at the origin: zero the offset
                    subprocess.run(["xdotool", "mousemove", "0", "0"], env=e, capture_output=True)
                    time.sleep(0.4)
                subprocess.run(["xdotool", "mousemove", x, y], env=e, capture_output=True)
                time.sleep(0.8)
                subprocess.run(["xdotool", "mousedown", "1"], env=e, capture_output=True)
                time.sleep(0.2)
                subprocess.run(["xdotool", "mouseup", "1"], env=e, capture_output=True)
                ev("click", at=xy)
            if shots and t >= shots[0]:
                n = shots.pop(0)
                p = os.path.join(out, "shot-%03d.png" % n)
                ev("screenshot", ok=shot(p), file=os.path.basename(p), procs=procs)
            if (seen and not procs) or (t > 30 and not seen):
                ev("THE GAME PROCESS IS GONE" if seen else "THE GAME PROCESS NEVER APPEARED")
                break
        procs = game_procs(a.exe, game.pid)
        ev("at end", procs=procs)
        res["alive_at_end"] = bool(procs) and all(p[1] != "Z" for p in procs)
        res["console_up_at"] = up
        if up is not None and a.late_cmd and procs:
            try:
                got = console(a.port, a.late_cmd)
                transcript += got
                for c, o in got:
                    ev("console", cmd=c, bytes=len(o), lines=o.count("\n"))
            except Exception as e:
                ev("console failed", error=str(e))
        shot(os.path.join(out, "shot-final.png"))
    finally:
        with open(os.path.join(out, "console.txt"), "w") as f:
            for c, o in transcript:
                f.write("> %s\n%s\n" % (c, o))
        subprocess.run(["wineserver", "-k"], env=env(), capture_output=True, timeout=60)
        time.sleep(1)
        for p in (game, xvfb):
            try:
                p.send_signal(signal.SIGTERM)
            except OSError:
                pass
        try:
            xvfb.wait(timeout=10)
        except Exception:
            xvfb.kill()
        log.close()
        faults = []
        with open(os.path.join(out, "wine.log"), errors="replace") as f:
            for line in f:
                if "code=c0000005" in line or "code=c00000fd" in line:
                    faults.append(line.strip()[:160])
        res["faults"] = faults
        print("faults in wine.log: %d" % len(faults))
        for x in faults[:6]:
            print("   ", x)
        json.dump(res, open(os.path.join(out, "result.json"), "w"), indent=1)
        print("wrote", out)


SCENARIO = ['echo("alive");', 'exec("repath.cs");',
            '$ConsoleWorld::DefaultSearchPath = $ConsoleWorld::DefaultSearchPath @ ";;training";',
            '$server::Mission = "training1";', '$server::UDPPortNumber = 29001;', 'exec("server.cs");',
            'focusClient();', 'connect("IP:127.0.0.1:29001");']


def cmd_setup(argv):
    import shutil
    sys.path.insert(0, ROOT)
    from ssm.config import Config
    install = os.path.dirname(Config().exe)
    os.makedirs(HERE, exist_ok=True)
    if not os.path.isdir(GAME):
        shutil.copytree(install, GAME, symlinks=False, copy_function=shutil.copyfile)
    with open(os.path.join(HERE, "asound.conf"), "w") as f:
        f.write("pcm.!default {\n  type null\n}\nctl.!default {\n  type empty\n}\n")
    e = env("-all")
    e.pop("DISPLAY")
    if not os.path.exists(os.path.join(PREFIX, "system.reg")):
        subprocess.run(["xvfb-run", "-a", "wineboot", "-i"], env=e, check=True, capture_output=True)
    reg = os.path.join(HERE, "ss.reg")
    with open(reg, "w", newline="") as f:
        f.write('REGEDIT4\r\n\r\n[HKEY_LOCAL_MACHINE\\SOFTWARE\\Dynamix\\Starsiege]\r\n"Path"="."\r\n'
                '"Version"="1.0"\r\n"InstallType"="Full"\r\n')
    subprocess.run(["xvfb-run", "-a", "wine", "regedit", reg], env=e, check=True, capture_output=True)
    subprocess.run(["wineserver", "-w"], env=e)
    auto = open(os.path.join(GAME, "Scripts", "autoexec.cs"), errors="replace").read()
    print("sandbox:", HERE)
    print("telnet console block in Scripts/autoexec.cs:", "present" if "$TelnetPort" in auto else "MISSING (see the docstring)")


def cmd_images(argv):
    import hashlib, shutil
    sys.path.insert(0, ROOT)
    from ssm.config import Config
    linked = os.path.join(Config().work, "link", "xrBStarsiege.exe")
    if not os.path.exists(linked):
        sys.exit("no linked image: run `bin/ssm link` first (looked at %s)" % linked)
    shutil.copyfile(linked, os.path.join(GAME, "ours.exe"))
    tmp = os.path.join(HERE, "nostamp")
    subprocess.run([os.path.join(ROOT, "bin", "ssm"), "link", "--no-stamp", "--out", tmp], check=True,
                   capture_output=True)
    shutil.copyfile(os.path.join(tmp, "xrBStarsiege.exe"), os.path.join(GAME, "nostamp.exe"))
    for n in ("Starsiege.exe", "ours.exe", "nostamp.exe"):
        print(hashlib.sha256(open(os.path.join(GAME, n), "rb").read()).hexdigest()[:16], n)


def cmd_compare(argv):
    a, b = (os.path.join(HERE, "out", x) for x in argv[:2])
    ta, tb = (open(os.path.join(d, "console.txt"), errors="replace").read() for d in (a, b))
    same = ta == tb and len(ta) > 0
    print("console transcript: %s (%d lines)" % ("identical" if same else "DIFFERENT", ta.count("\n")))
    bad = 0 if same else 1
    for n in sorted(x for x in os.listdir(a) if x.endswith(".png")):
        r = subprocess.run(["compare", "-metric", "AE", os.path.join(a, n), os.path.join(b, n), "null:"],
                           capture_output=True, text=True)
        px = (r.stderr or r.stdout).strip().split()[0] if (r.stderr or r.stdout).strip() else "?"
        print("%-16s differing pixels: %s" % (n, px))
        bad += px != "0"
    for d in (a, b):
        r = json.load(open(os.path.join(d, "result.json")))
        print("%s: alive at end %s, faults %d" % (os.path.basename(d), r.get("alive_at_end"), len(r.get("faults", []))))
        bad += (not r.get("alive_at_end")) or bool(r.get("faults"))
    sys.exit(1 if bad else 0)


def main():
    cmds = {"setup": cmd_setup, "images": cmd_images, "run": cmd_run, "compare": cmd_compare}
    if len(sys.argv) < 2 or sys.argv[1] not in cmds:
        sys.exit(__doc__)
    cmds[sys.argv[1]](sys.argv[2:])


if __name__ == "__main__":
    main()
