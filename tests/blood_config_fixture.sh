#!/bin/sh
# Native test-only FFI links the real config adapter and shared Blood policy.
set -eu
root=$(CDPATH= cd -- "$(dirname -- "$0")/.." && pwd)
work=$(mktemp -d)
trap 'rm -rf -- "$work"' EXIT HUP INT TERM
mkdir "$work/src" "$work/native" "$work/cases"
export TMPDIR="$work/cases" XDG_CONFIG_HOME="$work/guard-config"
cp "$root/tests/blood-config-fixture/package.blood" "$work/"
cp "$root/tests/blood-config-fixture/src/"*.blood "$work/src/"
cp "$root/config-policy/src/config_policy.blood" "$root/config-policy/src/widget_instances.blood" "$work/src/"
cp "$root/tests/blood-config-fixture/fixture.c" "$root/native/config.c" "$root/native/config.h" "$root/native/config_policy_abi.h" "$root/native/widget_instance_config.inc" "$work/native/"
cd "$work"
unset BLOOD_DB
BLOOD_TEST_COHORT=0 blood test --engine native --show-output
