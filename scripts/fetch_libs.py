#!/usr/bin/env python3
"""Download the six prebuilt Darkstar engine libraries the link needs into .tools/darkstar/.

    python3 scripts/fetch_libs.py

They are compiled from TribesRebirth's darkstar/ source with Borland C++ 5.02 and published as a
release there (URL below); `ssm.json`'s `libs` names them under .tools/darkstar/.  Each file is checked
against the hash below; a file already there with the right hash is not downloaded again.  The link
checks every member it takes from them against the original, byte for byte.
scripts/ssm_config.py runs this, so CI, the container and the Quick start need nothing else.
"""
import hashlib
import os
import sys
import urllib.request

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
DEST = os.path.join(ROOT, ".tools", "darkstar")
URL = "https://github.com/leechristensen/TribesRebirth/releases/download/darkstar-libs-v1/"
LIBS = {
    "rbgfx.lib": "681a157980335be5198c5d923501795ea3850f4ad7f0ffb5eaf51a0b832f86a4",
    "rbgfxio.lib": "e42c737d19d2ef49e2798d67b297e0128b5120e7432fe70811199e1bfc5b3b2b",
    "rbml.lib": "51e1fa7412713cc95f312f5e6bad69efbb4e940f2e8f4789f367170b0f6bf5d9",
    "rbterr.lib": "dd4c9b726243f8c30ad03e8fb833609386a35017a50b6664d4b5701bf7cf8407",
    "rbts3.lib": "06882cafda8b32c85b367b11be8a6fbf580cf37e937ce7ec17d5fc40e8647d75",
    "rbCommon.lib": "be6e686b4d13a6a008208056e404a1f5cf1ffea0ddfca236388b6f99cded4171",
}


def sha256(path):
    h = hashlib.sha256()
    with open(path, "rb") as f:
        for chunk in iter(lambda: f.read(1 << 20), b""):
            h.update(chunk)
    return h.hexdigest()


def fetch():
    """Every library in DEST with its hash; exits with a message when one cannot be had."""
    os.makedirs(DEST, exist_ok=True)
    for name, want in LIBS.items():
        path = os.path.join(DEST, name)
        if os.path.exists(path) and sha256(path) == want:
            continue
        tmp = path + ".part"
        try:
            with urllib.request.urlopen(URL + name, timeout=120) as r, open(tmp, "wb") as f:
                f.write(r.read())
        except OSError as e:
            sys.exit("fetch_libs: cannot download %s%s: %s" % (URL, name, e))
        got = sha256(tmp)
        if got != want:
            os.unlink(tmp)
            sys.exit("fetch_libs: %s has sha256 %s, not %s" % (name, got, want))
        os.replace(tmp, path)
        print("fetch_libs: %s" % path)
    return DEST


if __name__ == "__main__":
    print("fetch_libs: %d libraries in %s" % (len(LIBS), fetch()))
