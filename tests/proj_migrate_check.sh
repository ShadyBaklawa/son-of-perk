#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-only
# Son of Perk: projects saved before the bass (0.7 with BIT, 0.5 before it) still load (tests/fixtures/project_v07.bin,
# saved by the 0.7 build). The firmware loads each at the start and saves it again; the check compares the two.
set -e
cd "$(dirname "$0")/.."
mkdir -p build/host
cc -O2 -Wall -Wno-unused-function -Ifirmware/src -o build/host/proj_migrate_check tests/proj_migrate_check.c
printf '300 btn 9\n800 end\n' > build/host/migrate.txt
head -c 10400 tests/fixtures/project_v07.bin > build/host/project_v05.bin
fail=0
HOST_SLOT_IN=tests/fixtures/project_v07.bin HOST_SLOT_OUT=build/host/migrated_v07.bin sh tests/run_host.sh build/host/migrate.txt > /dev/null
build/host/proj_migrate_check tests/fixtures/project_v07.bin build/host/migrated_v07.bin || fail=1
HOST_SLOT_IN=build/host/project_v05.bin HOST_SLOT_OUT=build/host/migrated_v05.bin sh tests/run_host.sh build/host/migrate.txt > /dev/null
build/host/proj_migrate_check build/host/project_v05.bin build/host/migrated_v05.bin v05 || fail=1
exit "$fail"
