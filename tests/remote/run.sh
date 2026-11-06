#!/bin/sh
# Claude Code over SSH: a python stands in for the ssh (MOSS_TEST_SSH_EXE) and runs a fake claude "there", whose config
# folder is one of the run's (FAKE_REMOTE_CFG); moss's link runs the real remote script with Git's sh in place of an
# ssh to the host (MOSS_TEST_SSH), MOSS_FAKE_FIND naming that claude in place of /proc.
cd "$(dirname "$0")" || exit 1
Work="${TEMP:-/tmp}/term-tests/remote"
W="$(cygpath -w "$Work" 2>/dev/null || echo "$Work")"
Sh="$(cygpath -w /usr/bin/sh.exe)"
MOSS_TEST_SSH_EXE=python.exe MOSS_TEST_SSH="\"$Sh\"" MOSS_FAKE_FIND="$W\find.txt" FAKE_REMOTE_CFG="$W\remotecfg" sh ../run_set.sh remote "$1"
