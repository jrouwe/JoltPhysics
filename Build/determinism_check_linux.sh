#!/bin/sh

# Builds the performance test in cross platform deterministic mode, in both single and double precision, and validates
# the resulting hashes against the ones in .github/workflows/determinism_check.yml.
# Every scene is recorded to <build folder>/<scene>.jor, which can be played back with JoltViewer.
# Usage: ./determinism_check_linux.sh [COMPILER]
# Returns 0 if all hashes match, non-zero if a hash differs or the build fails.

set -e

COMPILER=${1:-clang++}
WORKFLOW=../.github/workflows/determinism_check.yml
SUMMARY=""
FAILED=0

cd "$(dirname "$0")"

# Get the value of a hash from the workflow file (which may have CRLF line endings)
# $1 = name of the hash
get_hash()
{
	HASH=$(tr -d '\r' < "$WORKFLOW" | sed -n "s/^  $1: '\(0x[0-9a-f]*\)'\$/\1/p")
	if [ -z "$HASH" ]; then
		echo "ERROR: $1 not found in $WORKFLOW" >&2
		exit 1
	fi
	echo "$HASH"
}

# Run a single scene, record it and validate its hash
# $1 = build folder, $2 = scene, $3 = motion quality, $4 = name of the hash
run_scene()
{
	EXPECTED=$(get_hash "$4")
	echo ""
	echo "=== $1: $2 (expected hash: $EXPECTED) ==="
	if (cd "$1" && ./PerformanceTest -q="$3" -t=max -s="$2" -r="$2.jor" -validate_hash="$EXPECTED"); then
		RESULT="PASS"
	else
		RESULT="FAIL"
		FAILED=1
	fi
	SUMMARY="$SUMMARY$RESULT: $1 $2\n"
}

# Configure, build and run all scenes
# $1 = build folder, $2 = postfix for the hash names, remaining arguments = extra arguments for cmake_linux_clang_gcc.sh
check()
{
	DIR=$1
	POSTFIX=$2
	shift 2

	# The last -B wins, so this overrides the default Linux_Release folder. This way we don't modify the settings of an
	# existing Linux_Release build and both precisions can be built incrementally.
	./cmake_linux_clang_gcc.sh Release "$COMPILER" --deterministic "$@" \
		-B "$DIR" \
		-DTARGET_PERFORMANCE_TEST=ON \
		-DTARGET_UNIT_TESTS=OFF \
		-DTARGET_HELLO_WORLD=OFF \
		-DTARGET_SAMPLES=OFF \
		-DTARGET_VIEWER=OFF
	cmake --build "$DIR" --target PerformanceTest -- -j"$(nproc)"

	run_scene "$DIR" ConvexVsMesh LinearCast CONVEX_VS_MESH_HASH$POSTFIX
	run_scene "$DIR" HighSpeed LinearCast HIGH_SPEED_HASH$POSTFIX
	run_scene "$DIR" Ragdoll LinearCast RAGDOLL_HASH$POSTFIX
	run_scene "$DIR" Pyramid LinearCast PYRAMID_HASH$POSTFIX
	run_scene "$DIR" CharacterVirtual Discrete CHARACTER_VIRTUAL_HASH$POSTFIX
}

check Linux_Release_Deterministic ""
check Linux_Release_Deterministic_Double _DOUBLE --double

echo ""
echo "=== Summary ==="
printf "$SUMMARY"
exit $FAILED
