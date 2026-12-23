# syntax=docker/dockerfile:1
#
# Build, link and check the image (README.md, "Build, link and check the image") in a container,
# the steps of .github/workflows/build.yml:
#
#     docker build --output out .                               # Starsiege Players' 1.003 (the target)
#     docker build --output out --build-arg VARIANT=dynamix .    # Dynamix's own 1.003 (-DSTARSIEGE_DYNAMIX)
#     docker build --output out --build-arg VERSION=1004 .       # Starsiege Players' 1.004
#     docker build --output out --build-arg VERSION=1004 --build-arg VARIANT=dynamix .   # Dynamix's own 1.004
#
# The build fails unless the linked executable is its original in reference/exe byte for byte; then
# out/ holds xrBStarsiege.exe, Starsiege.map, ilink32.log and the link's records.
#
# The environment alone, for the other `ssm` commands on a checkout mounted at /src:
#
#     docker build --target tools -t ssm-tools .
#     docker run --rm -it -v "$PWD":/src ssm-tools              # there: ssm-config, then bin/ssm ...
#                                                               # (bin/ssm --build 1004 ...: the 1.004 build)
#
# Borland C++ 5.02 and Turbo Assembler 5.2 come from github.com/leechristensen/tribes-build-image at
# a fixed commit; their hashes are checked against README.md's ("The build tools' hashes"). The
# base is Debian 12 for README.md's versions: wine 8.0, binutils 2.40, Python 3.12.

ARG TOOLS_REPO=https://github.com/leechristensen/tribes-build-image.git
ARG TOOLS_REF=ac1b3e664d3461c836f0073d769b9a21376c2c1a


FROM scratch AS borland
ARG TOOLS_REPO
ARG TOOLS_REF
ADD ${TOOLS_REPO}#${TOOLS_REF} /


FROM python:3.12-slim-bookworm AS tools

RUN dpkg --add-architecture i386 \
 && apt-get update -q \
 && apt-get install -y -q --no-install-recommends wine wine32:i386 binutils \
 && rm -rf /var/lib/apt/lists/*

# TASM beside BC5: where ssm looks for it when the config has no `tasm`
COPY --from=borland /BC5/BIN /opt/borland/BC5/BIN
COPY --from=borland /BC5/LIB /opt/borland/BC5/LIB
COPY --from=borland /BC5/INCLUDE /opt/borland/BC5/INCLUDE
COPY --from=borland /TASM/BIN /opt/borland/TASM/BIN

RUN <<'EOF'
set -eu
cd /opt/borland/BC5
sha256sum -c --quiet - <<'SUMS'
69c0ac63d34cdf9c73566d81e92189c68ca17923bd890197c8a80bdd7b6f197f  BIN/bcc32.exe
bc21abbfcba3a2e40986eded1d838a399faa34341c9db2ec59d118f27c2a67fb  BIN/cpp32.exe
9b0556fc500618edb3cf8c5d5358211195556b5d0219d3579df9548631d42216  BIN/BCC32.CFG
d4e397072feca8db7cd90fd4179452b01925f7c224f97ffdbb889cda1e20511f  BIN/ilink32.exe
71647c96fd462206239267a843f714cb3053dae3133ec3c8ca99c9c7565c7680  BIN/rlink32.dll
f6fadbb160018e07c2e1d8a42b2f9976dc37e775cbe16ed29d81cb64ec8fc940  BIN/brcc32.exe
0314cede0e92ff87461f6212a975f344750846252900788ed729a0aeec71feae  BIN/rw32core.dll
bbd45df30531b0ca0d43f6123dbe2f44b6e1f84e8b6295eb9717da9a76a48304  BIN/cw3220mt.dll
92db24c843f09bc02dd9b5dce2be7798393088ba2cb16ee4a40fdf648c3681fc  LIB/c0w32.obj
52e8e79adb7076d5a740225b2fc1ac947102556705c56ab94104248527404a8b  LIB/cw32mt.lib
4450063685ac8df621cb913cecc9ebed1f12fc33d68a490ba3c92cfdadaa61ff  LIB/import32.lib
SUMS
inc=$(find INCLUDE -type f | LC_ALL=C sort | xargs -d '\n' sha256sum | sha256sum | cut -d' ' -f1)
[ "$inc" = 548a67d6a574da59ace8af9a12f5c9096cc03b0cd75f5e2de7c26f10b628ff06 ] \
  || { echo "INCLUDE/ digest is $inc" >&2; exit 1; }
cd ../TASM
echo "efcd055cddf59043de396f6be7880713bd68077c9782ca8acd732f9731959f99  BIN/TASM32.EXE" | sha256sum -c --quiet -
EOF

# no Mono/Gecko install prompts in wineboot
ENV WINEDEBUG=-all \
    WINEDLLOVERRIDES=mscoree,mshtml=

# the prefix ssm copies its registry files from (`wine_template`)
RUN export WINEPREFIX=/opt/wine-template WINEARCH=win32 \
 && wineboot -i \
 && wineserver -w

# ssm.json ships with /path/to/... placeholders: ssm-config runs the checkout's scripts/ssm_config.py
# with the container's paths, which writes ssm.docker.json beside ssm.json (ssm takes the repository's
# root from the config's directory), and SSM_CONFIG points at it. `work` is not ssm's default under
# /dev/shm, which is 64 MB in a container. The one config serves every release: 1.003 by default,
# `bin/ssm --build 1004` (or SSM_BUILD=1004) for 1.004, whose scratch is /var/tmp/ssm/work-1004.
COPY --chmod=755 <<'EOF' /usr/local/bin/ssm-config
#!/bin/sh
# ssm-config [VARIANT]: ssp (the default, or $VARIANT) or dynamix
exec python3 scripts/ssm_config.py "${1:-${VARIANT:-ssp}}" --bc /opt/borland/BC5 \
    --wine-template /opt/wine-template --work /var/tmp/ssm/work --out ssm.docker.json
EOF

WORKDIR /src
ENV SSM_CONFIG=/src/ssm.docker.json
CMD ["bash"]


FROM tools AS build
ARG VARIANT=ssp
# the release: 1003 (ssm.json's own build) or a key of its `builds` (1004)
ARG VERSION=1003
COPY . .
# The scratch (wine prefixes, objects) stays in RAM and out of the layer. The scan is checked
# against the build's state in the build context (state/, builds/1004/state/): .git is not in it
# (.dockerignore).
RUN --mount=type=tmpfs,target=/var/tmp/ssm <<'EOF'
set -eu
ssm-config "$VARIANT"
[ "$VERSION" = 1003 ] || export SSM_BUILD="$VERSION"
bin/ssm scan --check
bin/ssm link --out /out
bin/ssm image /out/xrBStarsiege.exe
python3 reference/exe/verify.py --version "$VERSION" --target "$VARIANT" /out/xrBStarsiege.exe
bin/ssm stop
EOF


FROM scratch AS artifact
COPY --from=build /out/ /
