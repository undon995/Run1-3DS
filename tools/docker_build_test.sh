#!/bin/bash
# Like docker_build.sh, but makes the scripted test build. Leaves /src/tests/autotest.3dsx.
mkdir -p /b && cd /b && cp -ru /src/{Makefile,assets,source,include,tests} . && rm -f build/main.o && make -j8 CFLAGS_EXTRA=-DAUTOTEST 2>&1 | grep -v "compression" | tail -40
ok=${PIPESTATUS[0]}
[ "$ok" = 0 ] && cp Run1_2008_3DS.3dsx /src/tests/autotest.3dsx && ls -la /src/tests/autotest.3dsx
rm -f build/main.o Run1_2008_3DS.*        # so the next release build cannot pick up test code