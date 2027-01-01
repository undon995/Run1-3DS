#!/bin/bash
# Runs inside the devkitpro/devkitarm container; /src is this folder, /b a cached build folder.
[ -d /src/assets/gfx ] || python3 -m zipfile -e /src/assets/gfx.zip /src/assets/gfx      # the pictures are packed in the repository
mkdir -p /b && cd /b && cp -ru /src/{Makefile,assets,source,include} . && make -j8 2>&1 | grep -v "compression" | tail -40
[ "${PIPESTATUS[0]}" = 0 ] && cp Run1_2008_3DS.3dsx Run1_2008_3DS.elf Run1_2008_3DS.smdh /src/ && ls -la /src/Run1_2008_3DS.*